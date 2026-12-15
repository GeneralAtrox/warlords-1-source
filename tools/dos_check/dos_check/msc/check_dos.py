"""The original MSC executable in Unicorn, for dos_check.

Loads the edition’s unpacked MZ module at linear 0, so a Ghidra address SSSS:OOOO is load
segment SSSS-1000h. The game is Microsoft C, medium model: far code, near data, SS = DS (DGROUP from startup).

Memory used by the checker, outside the image:
  DGROUP DS:d1d0-e000  stack (the original's own stack area, grown into the unused near heap); SP starts at dff0
  DGROUP DS:e000-fc00  near arena: buffers passed as near pointers live here, with guard bytes
  DGROUP DS:fc00-fff0  near scratch: what an original callee's pointer outside every block is copied through
  9000:0000            STOP: the far return address pushed for each call
  a000:0 - f000:0      far arena: buffers too big for the near arena, and far-pointer globals' buffers

x87: the code is compiled for the floating-point emulator (INT 34h-3Dh). Each such interrupt is fixed up the
way the Microsoft run-time does when a coprocessor is present (CD 34+k becomes 9B D8+k, CD 3C seg-coded
becomes 9B with a segment prefix, CD 3D becomes 90 9B) and then runs as a real x87 instruction in Unicorn.
"""
import hashlib
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BP, UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_FPCW,
                               UC_X86_REG_FPTAG, UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_SS)

from ..config import EDITION, RESEARCH, release, local
from ..native import Registers, checked, UCLIB

# As in verify_maps.original_calls, verify the unpacked module independently
# of the original (packed) edition hash in editions.tsv.
MODULES = {
    "retail-2.10": "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771",
    "demo-1.02": "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02",
}


def load():
    original = local(release["original"])
    if hashlib.sha256(original.read_bytes()).hexdigest() != release["sha256"]:
        raise ValueError(f"{EDITION} original hash mismatch")
    raw = (RESEARCH / (original.stem + ".mz.exe")).read_bytes()
    h = struct.unpack_from("<14H", raw)
    image = raw[h[4] * 16:]
    if raw[:2] != b"MZ" or hashlib.sha256(image).hexdigest() != MODULES[EDITION]:
        raise ValueError(f"{EDITION} unpacked module hash mismatch")
    image = image[:(h[2] - 1) * 512 + (h[1] or 512) - h[4] * 16]
    start = h[11] * 16 + h[10]
    if image[start + 10] != 0xbf:
        raise ValueError("start-up code does not load DGROUP")
    return image, struct.unpack_from("<H", image, start + 11)[0]


IMAGE, DS = load()
HLT_RESUMES = 1 << 10  # An HLT ends emu_start once per site (it is then patched to a NOP); at most this many sites.
STACK_LO, STACK_TOP, NEAR, NEAR_END, NEAR_SCRATCH = 0xD1D0, 0xDFF0, 0xE000, 0xFC00, 0xFC00
STOP, FAR, FAR_END = 0x9000, 0xA0000, 0xF0000
MEMORY = 1 << 20


def x87_patch(number, esc):
    """Replacement at the INT site, also used when decoding original basic blocks."""
    if number <= 0x3B:
        return bytes((0x9B, 0xD8 + number - 0x34))
    if number == 0x3C:
        return bytes((0x9B, 0x26 + 8 * (esc >> 6), esc | 0xC0))
    return b"\x90\x9b"


class Original:
    def __init__(self):
        self.image = IMAGE
        self.ds = DS
        self.cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        self.entry_regs = Registers(self.cpu, (UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_DS,
                                               UC_X86_REG_ES, UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_BP))
        self.cpu.mem_map(0, MEMORY)
        self.cpu.mem_write(0, self.image)
        self.cpu.mem_write(STOP * 16, b"\xf4")
        self.cpu.reg_write(UC_X86_REG_FPCW, 0x037F)
        self.cpu.reg_write(UC_X86_REG_FPTAG, 0xFFFF)
        self.patches = {}  # linear -> bytes: the fixed-up emulator calls, kept across runs.
        self.other_interrupt = None  # check_function.py: called for every interrupt that is not the x87's.
        self.cpu.hook_add(UC_HOOK_INTR, self.interrupt)

    def interrupt(self, cpu, number, data):
        if 0x34 <= number <= 0x3D and self.fixup(cpu, number):
            return
        if self.other_interrupt:
            self.other_interrupt(cpu, number)
        else:
            cpu.emu_stop()

    def fixup(self, cpu, number):
        """Rewrite the emulator call just executed into the x87 instruction and run it again."""
        ip = (cpu.reg_read(UC_X86_REG_IP) - 2) & 0xFFFF
        at = 16 * cpu.reg_read(UC_X86_REG_CS) + ip
        if bytes(cpu.mem_read(at, 2)) != bytes((0xCD, number)):
            return False
        code = x87_patch(number, cpu.mem_read(at + 2, 1)[0])
        cpu.mem_write(at, code)
        self.patches[at] = code
        cpu.ctl_remove_cache(at, at + 4)
        cpu.reg_write(UC_X86_REG_IP, ip)
        return True

    def patched(self, memory):
        """A memory snapshot with every emulator fixup made so far, so code patches never count as writes."""
        memory = bytearray(memory)
        for at, code in self.patches.items():
            memory[at:at + len(code)] = code
        return bytes(memory)

    def run(self, entry, *words, instruction_limit=2000000, prepare=None, pops=False, frame=b"", sp=None, near=None,
            timeout=0):
        """Far-call entry (load seg, off) with the stack words (first word lowest); True when it returned to STOP
        with the stack balanced. prepare(cpu) sets entry registers after the standard ones (DS = ES = SS =
        DGROUP); pops: the callee removes its own words (stdcall, pascal); frame: a caller's frame below the
        return address (its locals, lowest first) with BP pointing just above it at a saved BP of 0, for a code
        fragment that ends with the caller's `mov sp,bp; pop bp; retf`; sp: the entry SP (at the far return address)
        instead of just below STACK_TOP; near: a near call from offset near-3 of the same segment (a fragment ending
        in a near `ret`): the near return word goes below the frame and the saved BP, the run ends back at CS:near,
        and BP points at the saved BP, so the words are the caller's arguments at BP+6; timeout: seconds of wall
        clock (0: none)."""
        cpu, (cs, ip) = self.cpu, entry
        caller = bool(frame) or near is not None
        stack = (b"" if near is None else struct.pack("<H", near)) + bytes(frame) + struct.pack("<H", 0) * caller
        stack += struct.pack(f"<{2 + len(words)}H", 0, STOP, *(w & 0xFFFF for w in words))
        sp = STACK_TOP - len(stack) if sp is None or sp + len(stack) > STACK_TOP else sp
        ret_at = sp + len(stack) - 4 - 2 * len(words)
        checked(UCLIB.uc_mem_write(cpu._uch, 16 * DS + sp, stack, len(stack)))
        self.entry_regs.write((cs, ip, DS, DS, DS, sp, ret_at - 2 * caller))
        if prepare:
            prepare(cpu)
        until = 16 * STOP if near is None else 16 * cs + near
        start = 16 * cs + ip
        for _ in range(HLT_RESUMES):
            cpu.emu_start(start, until, timeout=int(timeout * 1e6), count=instruction_limit)
            start = 16 * cpu.reg_read(UC_X86_REG_CS) + cpu.reg_read(UC_X86_REG_IP)
            # HLT waits for the next timer tick; no timer runs here, so the tick comes at once: resume after it.
            # The HLT becomes a NOP (a code patch, never a write), so a sample loop runs in one emu_start instead
            # of restarting the emulator once per tick.
            if start == until or start - 1 == 16 * STOP or cpu.mem_read(start - 1, 1)[0] != 0xF4:
                break
            cpu.mem_write(start - 1, b"\x90")
            self.patches[start - 1] = b"\x90"
            cpu.ctl_remove_cache(start - 1, start)
        if near is not None:
            return (cpu.reg_read(UC_X86_REG_CS), cpu.reg_read(UC_X86_REG_IP), cpu.reg_read(UC_X86_REG_SP)) == (
                cs, near, sp + 2)
        return ((cpu.reg_read(UC_X86_REG_CS), cpu.reg_read(UC_X86_REG_IP)) == (STOP, 0)
                and cpu.reg_read(UC_X86_REG_SP) == ret_at + 4 + (2 * len(words) if pops else 0))

    def word(self, linear):
        return struct.unpack("<H", self.cpu.mem_read(linear, 2))[0]

    def result(self):
        return self.cpu.reg_read(UC_X86_REG_AX)
