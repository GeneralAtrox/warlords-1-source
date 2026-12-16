"""Original callees for dos_check. The C side is src/modern/warlords1/blocks/block_hooks.h.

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
Options after PLACE, space-separated: `stdcall` (the callee pops its words, retf N), `pascal` (first argument
  pushed first, callee pops), `regs=ax+ds+dx+di` (register convention: the parameters in order go in those
  registers, nothing is pushed), `ret=R` (the result is register or flag R, e.g. cf, instead of AX or DX:AX) and
  `log` (only log its calls: the C never calls it, so it needs no W1C_CALLEE_HOOK), `words=N` (a variadic
  callee, prototype ending `, ...` like a printf-style formatter: the C's extra arguments go on as N words, default
  8; the ones past what the C passed are junk the callee does not read; only the fixed parameters are logged).
Every call to a callee, by either side and at any depth, is logged with all its arguments (check_calls.py). The rebuilt
  side runs a call at the SP the original's call at the same log position had, so stack addresses a callee keeps
  (a stream's temporary buffer) or passes on (a pointer to its own local) are equal on both sides.
"""
import ctypes as ct
import re
import struct

from unicorn import UC_HOOK_MEM_WRITE, UcError
from unicorn.x86_const import UC_X86_REG_AH, UC_X86_REG_AX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_SP

from .check_dos import DS, FAR, FAR_END, MEMORY, NEAR, NEAR_SCRATCH, STACK_LO, STACK_TOP
from .check_values import GUARD, TYPES, SpecError, c_type, norm, parse_prototype

SKIP = [(16 * DS + STACK_LO, 16 * DS + 0x10000), (FAR, FAR_END)]  # Stack, near arena and scratch, far arena.


def resolve(blocks, address):
    """The original's (seg, off) for a C address inside a block, or None. A block that contains the address wins
    over one the address is just past the end of (C blocks may sit back to back in the C heap)."""
    for end in (False, True):
        for b in blocks:
            base, lead = ct.addressof(b.c), GUARD if b.guard else 0
            if base <= address < base + len(b.c) or (end and address == base + len(b.c)):
                return b.seg, b.off + address - base - lead
    return None


def lookup(blocks, seg, off):
    """The C address of seg:off inside a block (containment first, then one past a block's end), or None."""
    linear = 16 * seg + off
    for end in (False, True):
        for b in blocks:
            if b.start <= linear < b.start + len(b.c) or (end and linear == b.start + len(b.c)):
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


def watch_writes(checker):
    """Hook the original's memory writes only where a write is not allowed anyway: outside the stack, the arenas, the
    ignored ranges and the case's globals. Ordinary writes (pushes, buffers, globals) then cost no Python call; the
    hooks change only when the ranges do."""
    skip = sorted(SKIP + checker.ignored + [(b.start, b.start + len(b.c)) for b in checker.globals])
    ranges, at = [], 0
    for lo, hi in skip + [(MEMORY, MEMORY)]:
        if at < lo:
            ranges.append((at, lo - 1))
        at = max(at, hi)
    if ranges != checker.watched:
        cpu = checker.dos.cpu
        for handle in checker.write_hooks:
            cpu.hook_del(handle)
        checker.write_hooks = [cpu.hook_add(UC_HOOK_MEM_WRITE, lambda cpu, _, address, *rest: memory_write(
            checker, cpu, address), begin=lo, end=hi) for lo, hi in ranges]
        checker.watched = ranges


def memory_write(checker, cpu, address):
    """A watched write (watch_writes): a deep stack frame, an original callee's, or a stray write."""
    if 16 * DS + cpu.reg_read(UC_X86_REG_SP) - 64 <= address < 16 * DS + STACK_LO:  # A deep stack frame:
        checker.stack_low = min(checker.stack_low, address)  # scratch on both sides, never compared.
        return
    if checker.bridging:
        return
    if checker.callee_sp is not None:  # An original callee's writes are compared with the rebuilt side's.
        if cpu.reg_read(UC_X86_REG_SP) <= checker.callee_sp:
            return
        checker.callee_sp = None
    if not any(b.start <= address < b.start + len(b.c) for b in checker.globals):
        checker.stray.append(address)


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
    """One original callee the rebuilt C reaches through W1C_CALL: `PROTOTYPE @ PLACE [OPTIONS]` in originals."""

    def __init__(self, checker, text):
        proto, _, place = text.partition("@")
        self.checker, self.variadic = checker, bool(re.search(r",\s*\.\.\.\s*\)", proto))
        proto = re.sub(r",\s*\.\.\.\s*\)", ")", proto)
        self.symbol, self.result, params = parse_prototype(proto)
        decls = [p.strip() for p in re.search(r"\((.*)\)", proto).group(1).split(",") if p.strip() not in ("", "void")]
        self.far = [bool(re.search(r"\bfar\b", d)) for d in decls]
        counts = [re.search(r"\[\s*((?:0x)?[0-9a-fA-F]+)\s*\]\s*$", d) for d in decls]
        decls = [re.sub(r"\[[^]]*\]\s*$", "", d).strip() for d in decls]
        self.sizes = [None if "*" not in d else int(n.group(1), 0) if n else
                      TYPES.get(re.sub(r"\b(const|far)\b|\*|\b\w+$", "", d).strip(), (0, 8))[1] // 8
                      for d, n in zip(decls, counts)]
        self.wide = [size is None and c_type(d.rsplit(None, 1)[0])[1] == 32 for d, size in zip(decls, self.sizes)]
        self.unused = [bool(re.search(r"\bunused\w*$", d)) for d in decls]
        self.const = [bool(re.search(r"\bconst\b", d)) for d in decls]
        place, *options = place.split()
        opts = dict((o.split("=", 1) + [""])[:2] for o in options)
        unknown = set(opts) - {"stdcall", "pascal", "regs", "ret", "log", "words"}
        if unknown:
            raise SpecError(f"{self.symbol}: unknown callee option '{unknown.pop()}'")
        self.pascal, self.pops = "pascal" in opts, "pascal" in opts or "stdcall" in opts
        self.regs = [r for r in opts.get("regs", "").split("+") if r]
        self.ret = opts.get("ret") or None
        if self.regs and (len(self.regs) != len(decls) or any(self.sizes) or any(self.wide)):
            raise SpecError(f"{self.symbol}: regs= needs one 16-bit parameter per register")
        self.extra = int(opts.get("words") or 8) if self.variadic else 0
        if self.extra and (self.pops or self.regs):
            raise SpecError(f"{self.symbol}: a variadic callee is cdecl")
        params = list(params) + [ct.c_uint64] * self.extra  # Win64 passes each variadic int in its own slot.
        self.pointer = place[1:].strip() if place.startswith("*") else None
        self.entry = checker.entry_of(checker.pinned(self.pointer) if self.pointer else place)
        self.function = ct.CFUNCTYPE(self.result[0], *params)(self.call)
        try:
            setter = getattr(checker.lib, self.symbol + "_hook")
        except AttributeError:
            if "log" not in opts:
                raise SpecError(f"{self.symbol}_hook is not in the library (declare it with W1C_CALLEE_HOOK)")
            setter = None
        if setter is not None:
            setter.argtypes, setter.restype = [type(self.function)], None
            setter(self.function)
        checker.entered_hooks.append(self)

    def widths(self):
        """Words per parameter on the stack: a far pointer or a 32-bit value takes two."""
        return [2 if wide or (size is not None and far) else 1 for size, wide, far in zip(self.sizes, self.wide, self.far)]

    def stack_words(self, per_param):
        """The pushed words, lowest address first, from each parameter's words."""
        return [w for words in (per_param[::-1] if self.pascal else per_param) for w in words]

    def entered(self, cpu):
        """The original function reached this callee: its writes are compared after both runs."""
        ck = self.checker
        if not ck.bridging:
            sp = cpu.reg_read(UC_X86_REG_SP)
            ck.callee_sp = sp if ck.callee_sp is None else max(ck.callee_sp, sp)

    def fail(self, text):
        self.checker.bridge_problem = text
        return None if self.result[0] is None else 0

    def call(self, *args):
        from .check_io import Side
        ck, cpu = self.checker, self.checker.dos.cpu
        if ck.bridge_problem:
            return None if self.result[0] is None else 0
        per_param, scratch, at = [], [], NEAR_SCRATCH
        for value, size, wide, far in zip(args, self.sizes, self.wide, self.far):
            if size is None:
                per_param.append([value & 0xFFFF, (value >> 16) & 0xFFFF] if wide else [value & 0xFFFF])
                continue
            place = resolve(ck.all_blocks(), value) if value else (0, 0)
            if place is None:
                if not size:
                    return self.fail(f"{self.symbol}: a pointer outside the blocks needs a sized pointee type")
                if at + size > 0xFFF0:  # The near scratch ends below the top of DGROUP.
                    return self.fail(f"{self.symbol}: pointer arguments outside the blocks exceed the near scratch")
                cpu.mem_write(16 * DS + at, ct.string_at(value, size))
                scratch.append((value, at, size))
                place, at = (DS, at), at + max(16, (size + 15) & ~15)
            if not far and place[0] not in (DS, 0):
                return self.fail(f"{self.symbol}: a near pointer into {place[0]:04x}:, outside DGROUP (say far)")
            per_param.append([place[1] & 0xFFFF, place[0]] if far else [place[1] & 0xFFFF])
        per_param += [[value & 0xFFFF] for value in args[len(self.sizes):]]
        words = [] if self.regs else self.stack_words(per_param)
        def prepare(cpu):
            for reg, value in zip(self.regs, per_param):
                Side(cpu=cpu).set(reg, value[0])
        problem, entry = ck.sync_to_dos(), self.entry
        if self.pointer:
            name, _, n = self.pointer.partition("+")
            slot = next(b for b in ck.blocks if b.name == name.strip())
            at = (GUARD if slot.guard else 0) + int(n or "0", 0)
            off, seg = struct.unpack("<HH", bytes(slot.c)[at:at + 4])
            entry = (seg, off)
            if entry == (0, 0):
                return self.fail(f"{self.symbol}: the rebuilt side called through a null {self.pointer}")
        ck.bridging, ck.foreign_int = True, None
        try:
            sp = ck.call_sps.get(len(ck.io.log))
            if not ck.dos.run(entry, *words, instruction_limit=ck.limit, prepare=prepare, pops=self.pops, sp=sp) \
                    and not ck.io.exited:
                problem = problem or (f"original {self.symbol} used INT {ck.foreign_int:02x}h" if ck.foreign_int
                                      is not None else f"original {self.symbol} did not return (limit or stack)")
        except (UcError, OSError) as error:
            # ctypes suppresses exceptions escaping a callback. Propagate this
            # one after C returns so it cannot certify a match or a mutant kill.
            ck.bridge_error = error, len(ck.io.log)
            return self.fail(str(error))
        finally:
            ck.bridging = False
        ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        result = Side(cpu=cpu).get(self.ret) if self.ret else ax | dx << 16
        problem = problem or ck.sync_from_dos()
        for value, at, size in scratch:
            ct.memmove(value, bytes(cpu.mem_read(16 * DS + at, size)), size)
        ck.bridge_problem = problem
        return None if self.result[0] is None else norm(result, self.result)
