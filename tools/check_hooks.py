"""Original callees for tools/check_function.py. The C side is src/modern/warlords1/blocks/block_hooks.h.

Callee runs one original function for the rebuilt C through the hook W1C_CALLEE_HOOK defines (`SYMBOL_hook`).
  On each call the C blocks are written to the original's memory, the original callee runs in Unicorn with the
  C arguments (integers as words, a pointer into a block as its near offset, or its far address when the
  prototype's parameter says `far`; any other pointer is copied through a scratch area by its pointee type, or by
  the byte count `[N]` after the parameter name, e.g. `uint8_t *rect[8]`), and
  the blocks are read back into C. Memory outside the blocks starts from the same state on both sides (a 1 MB
  snapshot taken before the original run); the original's writes made inside an original callee need not be
  listed in globals, but every byte outside the stack, the arenas and the blocks must end the same on both
  sides. Inside an original callee (on either side) the BIOS clock read (INT 1Ah, AH=0) answers 0, 1, 2, ...
  ticks, counted from the start of each side's run; other interrupts need a declared service (check_io.py).
Callee `PROTOTYPE @ *g` is an indirect call through the far code pointer global g (seeded code(PLACE)): each call
  runs the original function at the address g's rebuilt copy holds at that moment. `@ *g+N` reads the far pointer
  at byte N of global or input g (a table or struct seeded with a code(PLACE) overlay there).
"""
import ctypes as ct
import re
import struct

from unicorn.x86_const import UC_X86_REG_AH, UC_X86_REG_AX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_SP

from check_dos import DS, FAR, FAR_END, MEMORY, NEAR, NEAR_SCRATCH, STACK_LO, STACK_TOP
from check_values import GUARD, TYPES, SpecError, c_type, norm, parse_prototype

SKIP = [(16 * DS + STACK_LO, 16 * DS + 0x10000), (FAR, FAR_END)]  # Stack, near arena and scratch, far arena.


def resolve(blocks, address):
    """The original's (seg, off) for a C address inside a block, or None."""
    for b in blocks:
        base, lead = ct.addressof(b.c), GUARD if b.guard else 0
        if base <= address <= base + len(b.c):
            return b.seg, b.off + address - base - lead
    return None


def lookup(blocks, seg, off):
    linear = 16 * seg + off
    for b in blocks:
        if b.start <= linear <= b.start + len(b.c):
            return ct.addressof(b.c) + linear - b.start
    return None


def snapshot(cpu):
    return bytes(cpu.mem_read(0, MEMORY))


def memory_difference(original, rebuilt, blocks, ignored):
    """First byte outside the stack, the arenas, ignored ranges and the blocks where the two runs differ."""
    skip = sorted(SKIP + list(ignored) + [(b.start, b.start + len(b.c)) for b in blocks])
    at = 0
    for lo, hi in skip + [(MEMORY, MEMORY)]:
        if at < lo and original[at:lo] != rebuilt[at:lo]:
            i = next(i for i in range(at, lo) if original[i] != rebuilt[i])
            return (f"memory outside the blocks differs at linear 0x{i:05x}: original 0x{original[i]:02x} "
                    f"rebuilt side 0x{rebuilt[i]:02x}")
        at = max(at, hi)
    return None


def clock_read(checker, cpu, number):
    """Answer INT 1Ah AH=0 inside an original callee; True when answered."""
    inside = checker.callee_sp is not None and cpu.reg_read(UC_X86_REG_SP) <= checker.callee_sp
    if number != 0x1A or cpu.reg_read(UC_X86_REG_AH) != 0 or not (checker.bridging or inside):
        return False
    cpu.reg_write(UC_X86_REG_CX, checker.clock >> 16)
    cpu.reg_write(UC_X86_REG_DX, checker.clock & 0xFFFF)
    cpu.reg_write(UC_X86_REG_AX, 0)
    checker.clock += 1
    return True


class Callee:
    """One original callee the rebuilt C reaches through W1C_CALL: `PROTOTYPE @ PLACE` in the originals column."""

    def __init__(self, checker, text):
        proto, _, place = text.partition("@")
        self.checker = checker
        self.symbol, self.result, params = parse_prototype(proto)
        decls = [p.strip() for p in re.search(r"\((.*)\)", proto).group(1).split(",") if p.strip() not in ("", "void")]
        self.far = [bool(re.search(r"\bfar\b", d)) for d in decls]
        counts = [re.search(r"\[\s*((?:0x)?[0-9a-fA-F]+)\s*\]\s*$", d) for d in decls]
        decls = [re.sub(r"\[[^]]*\]\s*$", "", d).strip() for d in decls]
        self.sizes = [None if "*" not in d else int(n.group(1), 0) if n else
                      TYPES.get(re.sub(r"\b(const|far)\b|\*|\b\w+$", "", d).strip(), (0, 8))[1] // 8
                      for d, n in zip(decls, counts)]
        self.wide = [size is None and c_type(d.rsplit(None, 1)[0])[1] == 32 for d, size in zip(decls, self.sizes)]
        place = place.strip()
        self.pointer = place[1:].strip() if place.startswith("*") else None
        self.entry = checker.entry_of(checker.pinned(self.pointer) if self.pointer else place)
        self.function = ct.CFUNCTYPE(self.result[0], *params)(self.call)
        try:
            setter = getattr(checker.lib, self.symbol + "_hook")
        except AttributeError:
            raise SpecError(f"{self.symbol}_hook is not in the library (declare it with W1C_CALLEE_HOOK)")
        setter.argtypes, setter.restype = [type(self.function)], None
        setter(self.function)
        checker.entered_hooks.append(self)

    def entered(self, cpu):
        """The original function reached this callee: its writes are compared after both runs."""
        ck = self.checker
        if not ck.bridging:
            sp = cpu.reg_read(UC_X86_REG_SP)
            ck.callee_sp = sp if ck.callee_sp is None else max(ck.callee_sp, sp)

    def call(self, *args):
        ck, cpu = self.checker, self.checker.dos.cpu
        if ck.bridge_problem:
            return None if self.result[0] is None else 0
        words, scratch, at = [], [], NEAR_SCRATCH
        for value, size, wide, far in zip(args, self.sizes, self.wide, self.far):
            if size is None:
                words += [value & 0xFFFF, (value >> 16) & 0xFFFF] if wide else [value & 0xFFFF]
                continue
            place = resolve(ck.all_blocks(), value) if value else (0, 0)
            if place is None:
                if not size:
                    ck.bridge_problem = f"{self.symbol}: a pointer outside the blocks needs a sized pointee type"
                    return None if self.result[0] is None else 0
                if at + size > 0xFFF0:  # The near scratch ends below the top of DGROUP.
                    ck.bridge_problem = f"{self.symbol}: pointer arguments outside the blocks exceed the near scratch"
                    return None if self.result[0] is None else 0
                cpu.mem_write(16 * DS + at, ct.string_at(value, size))
                scratch.append((value, at, size))
                place, at = (DS, at), at + max(16, (size + 15) & ~15)
            if not far and place[0] not in (DS, 0):
                ck.bridge_problem = f"{self.symbol}: a near pointer into {place[0]:04x}:, outside DGROUP (say far)"
                return None if self.result[0] is None else 0
            words += [place[1] & 0xFFFF, place[0]] if far else [place[1] & 0xFFFF]
        problem, entry = ck.sync_to_dos(), self.entry
        if self.pointer:
            name, _, n = self.pointer.partition("+")
            slot = next(b for b in ck.blocks if b.name == name.strip())
            at = (GUARD if slot.guard else 0) + int(n or "0", 0)
            off, seg = struct.unpack("<HH", bytes(slot.c)[at:at + 4])
            entry = (seg, off)
            if entry == (0, 0):
                ck.bridge_problem = f"{self.symbol}: the rebuilt side called through a null {self.pointer}"
                return None if self.result[0] is None else 0
        ck.bridging, ck.foreign_int = True, None
        try:
            if not ck.dos.run(entry, *words, instruction_limit=ck.limit):
                problem = problem or (f"original {self.symbol} used INT {ck.foreign_int:02x}h" if ck.foreign_int
                                      is not None else f"original {self.symbol} did not return (limit or stack)")
        finally:
            ck.bridging = False
        ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        problem = problem or ck.sync_from_dos()
        for value, at, size in scratch:
            ct.memmove(value, bytes(cpu.mem_read(16 * DS + at, size)), size)
        ck.bridge_problem = problem
        return None if self.result[0] is None else norm(ax | dx << 16, self.result)
