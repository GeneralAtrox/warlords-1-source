"""Interrupts, x87 emulator patches and overlays for dos_check.

X87 emulator. Borland's emulator answers INT 34h-3Dh and on first use rewrites the call site into the real FPU
instruction (CD 34..3B -> 9B D8..DF, CD 3C xx -> 90 seg D8|xx&7, CD 3D -> 90 9B) and runs it. With `setup fpu`
the checker routes these interrupts to the game's own handler (classic.py); without it they are not
checkable. Every byte the handler writes at the interrupted call site is kept as a persistent patch: it rewrites
code, it is not game state. Other writes the emulator makes (its own state) are not the function's and are not
compared, as before. A spec with original callees starts the rebuilt side from the memory snapshot taken before
the original run; the patches the original made in that run are applied to the snapshot first, and Unicorn's
translation cache is flushed after every snapshot restore, so both sides run the same code and end with the
same bytes. No spec needs to declare patched code bytes as globals.

Overlays (Borland VROOMM). Code in overlaid segments is reached through stub segments whose entries are 5-byte
`INT 3Fh` thunks. Before a check the checker loads the segments research/.../calls.tsv says are reached
(classic.load_overlay: whole segment, fixups applied, the stub's thunks made far jumps). Any other thunk that
executes INT 3Fh is resolved when it runs, as the game's overlay manager would: the stub's FBOV record in the
executable gives the overlay's code in the overlay area, it is loaded at its Ghidra segment (the segment of its
functions in decompilation/classic-EDITION/functions.tsv) with its fixups applied, the stub's thunks become far
jumps and the call restarts. The loaded code is a persistent patch like the emulator's. Not modelled: the
overlay manager's own buffer, its reuse of memory and reloads on return, which game logic does not read; an
overlay is resident from its first call to the end of the check.

Null far calls. Start-up code sets far pointers the game later calls (the graphics driver's entries, for one);
in the checker they hold 0, and a call through one would run the program's start at 1000:0000. Reaching linear
0 stops the case, naming the return address. A spec may point such a pointer at NOOP (9f00:0000, `xor ax,ax;
retf`; c4f0:0000 for Deluxe, the same in all six releases) with a global `drv@ds:0xOFF=noop()` (the layout's NOOP, so a
Classic row also runs on Deluxe; fixed(0000009f) is Classic's) when the call only draws or plays and its result is
unused.

Devices (check_devices.py), Classic and Deluxe: the sound driver (and Deluxe's network driver) answer "no driver",
port reads a safe value; a spec's VGA card, input script and clock answer their ports and interrupts.
Case stops and the start-up fixture: check_stops.py.

Registers. Each case starts with fixed general registers (fresh_registers), so no case depends on the one before.

DOS and BIOS services reached inside original callees: check_dos.py.
"""
import csv
import struct

from unicorn import UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_WRITE, UcError
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BP, UC_X86_REG_BX, UC_X86_REG_CS, UC_X86_REG_CX,
                               UC_X86_REG_DI, UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_EFLAGS, UC_X86_REG_ES,
                               UC_X86_REG_IP, UC_X86_REG_SI, UC_X86_REG_SP, UC_X86_REG_SS)

from .check_dos import DosModel, describe
from .check_values import LAYOUT
from ..native import Registers, UCLIB, checked
from .classic import load_overlay

MEMORY = 1 << 20
ENTRY = (UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_DS, UC_X86_REG_SS, UC_X86_REG_SP)
EXIT = (UC_X86_REG_CS, UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_AX, UC_X86_REG_DX)


def run_far(cpu, cs, ip, ds, ss, sp, stack, until, limit):
    """Run CS:IP with DS, SS:SP and `stack` (bytes) at SS:SP until linear `until`; (CS, IP, SP, AX, DX) after."""
    if not hasattr(cpu, "_batch"):
        cpu._batch = Registers(cpu, ENTRY), Registers(cpu, EXIT)
    entry, exit_ = cpu._batch
    checked(UCLIB.uc_mem_write(cpu._uch, 16 * ss + sp, stack, len(stack)))
    entry.write((cs, ip, ds, ss, sp))
    cpu.emu_start(16 * cs + ip, until, count=limit)
    return exit_.read()


class Machine:
    def __init__(self, checker):
        self.ck, self.cpu = checker, checker.dos.cpu
        self.patches, self.fpu_sp, self.site = {}, None, -1
        self.stubs = self.read_overlays()
        self.dos = DosModel(checker)
        self.cpu.hook_add(UC_HOOK_INTR, self.interrupt)
        self.write_hooks = []
        self.watch(True)
        self.cpu.mem_write(16 * LAYOUT.noop, bytes.fromhex("31c0cb"))
        self.cpu.hook_add(UC_HOOK_CODE, self.null_call, begin=0, end=0)

    def reset(self):
        self.dos.reset()
        self.ck.devices.reset()

    def fresh_registers(self):
        """Fixed registers at each case's entry: AX, BX, CX, DX, SI, DI and BP 0, ES the data segment, flags 0002h
        (interrupts off, direction up). An original that reads a register it never set (DX on some paths of
        applyBattleOutcome, 67cc:1aff) then sees the same value in every case, whatever ran before."""
        for reg in (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_SI, UC_X86_REG_DI,
                    UC_X86_REG_BP):
            self.cpu.reg_write(reg, 0)
        self.cpu.reg_write(UC_X86_REG_ES, self.ck.dos.ds)
        self.cpu.reg_write(UC_X86_REG_EFLAGS, 0x0002)

    def null_call(self, cpu, *_):
        sp = 16 * cpu.reg_read(UC_X86_REG_SS) + cpu.reg_read(UC_X86_REG_SP)
        ip, cs = struct.unpack("<HH", cpu.mem_read(sp, 4))
        self.ck.foreign_int = f"a far call through a null pointer, returning to {cs + 0x1000:04x}:{ip:04x}"
        cpu.emu_stop()

    def read_overlays(self):
        """Stub paragraph -> (load segment, code bytes, entry count) for each FBOV overlay."""
        binary = self.ck.binary
        mz = struct.unpack_from("<14H", binary)
        header, end = 16 * mz[4], (mz[2] - 1) * 512 + (mz[1] or 512)
        if binary[end:end + 4] != b"FBOV":
            return {}
        starts = {}
        with (self.ck.folder / "functions.tsv").open(encoding="utf-8") as stream:
            for row in csv.DictReader(stream, delimiter="\t"):
                if row.get("section") == "overlay":
                    seg, ip = (int(v, 16) for v in row["address"].split(":"))
                    starts.setdefault(int(row["original_file_offset"], 16) - ip, seg - 0x1000)
        _, table, count = struct.unpack_from("<3I", binary, end + 4)
        stubs = {}
        for i in range(count):
            stub, _, flags, _ = struct.unpack_from("<4H", binary, table + 8 * i)
            if flags == 3:
                offset, size, _, entries = struct.unpack_from("<I3H", binary, header + 16 * stub + 4)
                if end + 16 + offset in starts:
                    stubs[stub] = (starts[end + 16 + offset], size, entries)
        return stubs

    def keep(self, at, data):
        self.patches[at] = bytes(data)

    def carry(self, image):
        """The snapshot `image` with every persistent patch made so far."""
        image = bytearray(image)
        for at, data in self.patches.items():
            image[at:at + len(data)] = data
        return bytes(image)

    def restore(self, image):
        from .check_hooks import write_image  # check_hooks imports this module.
        write_image(self.cpu, image)
        flush = getattr(self.cpu, "ctl_flush_tb", None)
        flush() if flush else self.cpu.ctl_remove_cache(0, MEMORY)

    def overlay_call(self, cpu):
        """Load the overlay behind the INT 3Fh thunk that just ran; True when it was one."""
        cs, ip = cpu.reg_read(UC_X86_REG_CS), cpu.reg_read(UC_X86_REG_IP)
        found = self.stubs.get(cs)
        if found is None or ip < 34 or (ip - 34) % 5 or (ip - 34) // 5 >= found[2]:
            return False
        seg, size, entries = found
        name = f"@overlay {seg + 0x1000:04x}"
        self.ck.dos.entries[name] = (seg, 0)
        load_overlay(self.ck.dos, self.ck.binary, self.ck.folder, name, full_segment=True)
        self.keep(16 * seg, cpu.mem_read(16 * seg, size))
        self.keep(16 * cs + 32, cpu.mem_read(16 * cs + 32, 5 * entries))
        cpu.reg_write(UC_X86_REG_IP, ip - 2)  # Run the thunk again: it is a far jump now.
        return True

    def fault(self, error):
        """For a Unicorn error (a read of unmapped memory, say): what stopped where; None for an assertion."""
        if not isinstance(error, UcError):
            return None
        cs, ip = self.cpu.reg_read(UC_X86_REG_CS), self.cpu.reg_read(UC_X86_REG_IP)
        return f"a CPU fault ({error}) at {cs + 0x1000:04x}:{ip:04x}"

    def inside_callee(self, cpu):
        ck = self.ck
        return ck.bridging or (ck.callee_sp is not None and cpu.reg_read(UC_X86_REG_SP) <= ck.callee_sp)

    def interrupt(self, cpu, number, data):
        ck = self.ck
        if number == 0x3f and self.overlay_call(cpu):
            return
        if "fpu" in ck.setup and 0x34 <= number <= 0x3d:
            self.fpu_sp, self.site = self.interrupted(cpu, number)
            return
        if ck.devices.answer(cpu, number):
            return
        if self.inside_callee(cpu) and self.dos.answer(cpu, number):
            return
        ck.foreign_int = self.dos.problem or describe(cpu, number)
        cpu.emu_stop()

    def interrupted(self, cpu, number):
        """(SP before the interrupt, linear address of its CD nn) for an x87 emulator interrupt. classic.py's
        hook may already have entered the handler (pushed IP, CS, FLAGS and set CS:IP to it); then the
        interrupted CS:IP is that frame's, not the registers'."""
        sp = cpu.reg_read(UC_X86_REG_SP)
        site = 16 * cpu.reg_read(UC_X86_REG_CS) + cpu.reg_read(UC_X86_REG_IP) - 2
        if bytes(cpu.mem_read(site, 2)) == bytes((0xcd, number)):
            return sp, site
        ip, cs = struct.unpack("<HH", cpu.mem_read(16 * cpu.reg_read(UC_X86_REG_SS) + sp, 4))
        assert cpu.mem_read(16 * cs + ip - 2, 2) == bytes((0xcd, number)), "x87 interrupt site not found"
        return sp + 6, 16 * cs + ip - 2

    def watch(self, on):
        """The memory-write hooks on or off. Off while the rebuilt C runs: its callees' writes are compared after
        the run, not watched, and a Python call per guest write made those runs several times slower. The hooks
        leave out the stack segment and the argument arena, whose writes memory_write ignores anyway."""
        if on and not self.write_hooks:
            self.fpu_sp = None
            stack, arena, arena_end = 16 * LAYOUT.stack, LAYOUT.arena, LAYOUT.arena_end
            self.quiet = (stack, stack + 0x10000, arena, arena_end)  # Read once per watch, not per write.
            for begin, end in ((0, stack - 1), (stack + 0x10000, arena - 1), (arena_end, MEMORY - 1)):
                self.write_hooks.append(self.cpu.hook_add(UC_HOOK_MEM_WRITE, self.memory_write, begin=begin, end=end))
        elif not on:
            for hook in self.write_hooks:
                self.cpu.hook_del(hook)
            self.write_hooks = []

    def memory_write(self, cpu, access, address, size, value, data):
        ck = self.ck
        inside_fpu = self.fpu_sp is not None and cpu.reg_read(UC_X86_REG_SP) < self.fpu_sp
        if inside_fpu and self.site <= address < self.site + 4:  # The emulator rewriting the call site.
            self.keep(address, (value & ((1 << 8 * size) - 1)).to_bytes(size, "little"))
        stack, stack_end, arena, arena_end = self.quiet
        if ck.bridging or stack <= address < stack_end or arena <= address < arena_end:
            return
        if ck.devices.vga is not None and 0xA0000 <= address < 0xB0000:  # The device window (check_devices.py).
            return
        if ck.callee_sp is not None:  # An original callee's writes are compared with the rebuilt side's.
            if cpu.reg_read(UC_X86_REG_SP) <= ck.callee_sp:
                return
            ck.callee_sp = None
        if self.fpu_sp is not None:  # The emulator's own work (its state too) is not the function's.
            if inside_fpu:
                return
            self.fpu_sp = None
        if address >= LAYOUT.arena_end and ck.memory.mapped_at(address):  # A mapped EMS page is its block.
            return
        if not any(b.start <= address < b.start + len(b.c) for b in ck.globals):
            ck.stray.append(address)
