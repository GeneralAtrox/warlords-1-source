"""Original basic-block coverage and case-local junk for check_function.py."""
import bisect
import struct
import ctypes as ct
import functools
import random
import re

from unicorn import UC_HOOK_BLOCK

from .config import MSC, EDITION, ROOT, rows
from .values import GUARD, SpecError

if MSC:
    from .msc.check_dos import DS, FAR_END, NEAR, STACK_LO, x87_patch
    from .msc.check_values import ghidra
else:
    from .borland.check_values import LAYOUT
    from .borland.check_editions import address as ghidra

    def x87_patch(number, esc):
        if number == 0x3c:
            return bytes((0x90, 0x26 + 8 * (esc >> 6), 0xd8 | (esc & 7)))
        if number == 0x3d:
            return b"\x90\x9b"
        return bytes((0x9b, 0xd8 + number - 0x34))



def linear(entry):
    return 16 * entry[0] + entry[1]


@functools.cache
def entries():
    """Function starts that bound a body; export artifacts (entries inside another function) are not."""
    artifacts = ROOT / "research/export-artifacts.tsv"
    skip = {r["entry"].lower() for r in rows(artifacts)
            if r["edition"] == EDITION} if artifacts.exists() else set()
    return sorted(linear(ghidra(r["entry"])) for r in rows(ROOT / "research/functions.tsv")
                  if r["edition"] == EDITION and r["entry"].lower() not in skip)


def static_blocks(cpu, entry):
    """Walk reachable instructions by CS offset. Calls split blocks but only their returns are followed."""
    import capstone as cs
    from capstone import x86

    seg, start = entry
    base = 16 * seg
    end = next((p for p in entries() if p > base + start), 1 << 20)
    stop = min(0x10000, end - base)
    # Read only this body, after FBOV relocation. A full memory read can touch VGA.
    image = bytes(cpu.mem_read(base + start, stop - start))
    decoder = cs.Cs(cs.CS_ARCH_X86, cs.CS_MODE_16)
    decoder.detail = True
    pending, decoded, heads = [start], set(), set()
    while pending:
        ip = pending.pop()
        if not start <= ip < stop:
            continue
        heads.add(base + ip)  # A back edge may split a run already decoded.
        while ip < stop and ip not in decoded:
            decoded.add(ip)
            code = image[ip - start:ip - start + 15]
            # The emulator INT's following ModR/M and displacement belong to the x87 instruction.
            if len(code) >= 3 and code[0] == 0xCD and 0x34 <= code[1] <= 0x3D:
                patch = x87_patch(code[1], code[2])
                code = patch[1:] + code[len(patch):]  # skip the inserted WAIT or NOP
                ip += 1
            ins = next(decoder.disasm(code, ip, count=1), None)
            if ins is None:
                raise SpecError(f"cannot decode {seg + 0x1000:04x}:{ip:04x} for block coverage")
            ip += ins.size
            if ins.group(cs.CS_GRP_RET) or ins.group(cs.CS_GRP_IRET):
                break
            if ins.group(cs.CS_GRP_CALL):
                pending.append(ip)
                break
            if ins.group(cs.CS_GRP_JUMP) or ins.group(cs.CS_GRP_BRANCH_RELATIVE):
                args = ins.operands
                if len(args) == 1 and args[0].type == x86.X86_OP_IMM:
                    pending.append(args[0].imm & 0xFFFF)
                elif len(args) == 2 and ins.id == x86.X86_INS_LJMP:
                    pending.append(16 * args[0].imm + args[1].imm - base)
                if ins.id not in (x86.X86_INS_JMP, x86.X86_INS_LJMP):
                    pending.append(ip)
                break
    if not heads:
        raise SpecError("entry outside the load image")
    return sorted(heads)


class Gates:
    def __init__(self, checker, seed, coverage=True):
        self.checker, self.seed = checker, seed
        self.seg = checker.entry[0]
        self.prime = checker.lib.dos_prime_stack
        self.prime.argtypes, self.prime.restype = [ct.c_char_p], None
        cpu = checker.dos.cpu
        if not MSC:
            self.bss = borland_bss(checker)
            checker.memory.guard = self.guard
        if not coverage:
            return
        self.heads = static_blocks(cpu, checker.entry)
        self.waived = set()
        notes = checker.spec.get("notes") or ""
        for match in re.finditer(r"\bwaive=(\S+)", notes):
            token = match[1]
            if not re.sub(r"\bwaive=\S+", "", notes[match.end():].split(";")[0]).strip():
                raise SpecError(f"waive={token} needs a reason")
            if not re.fullmatch(r"[\da-fA-F]{4}:[\da-fA-F]{4}", token) or linear(ghidra(token)) not in self.heads:
                raise SpecError(f"waive={token} is not a basic block of this function")
            self.waived.add(linear(ghidra(token)))
        self.missing = set(self.heads)
        self.hook = cpu.hook_add(UC_HOOK_BLOCK, self.hit, begin=self.heads[0], end=self.heads[-1])
        cpu.ctl_remove_cache(self.heads[0], self.heads[-1] + 1)

    def hit(self, cpu, address, size, data):
        if not self.missing or self.checker.phase != "original":
            return
        # Unicorn may execute straight through a static join without starting a new translation block.
        i = bisect.bisect_left(self.heads, address)
        while i < len(self.heads) and self.heads[i] < address + size:
            self.missing.discard(self.heads[i])
            i += 1

    def junk(self, n):
        return (self.pattern * ((n + 65535) // 65536))[:n]

    def guard(self, block):
        if block.guard:
            pad = self.rng.randbytes(2 * GUARD).replace(b"\0", b"\xff")
            block.c[:GUARD], block.c[-GUARD:] = pad[:GUARD], pad[GUARD:]

    def fill(self, case, arena, far_start=None, buffers=()):
        """Leave input RNG, initialized image, environment and declared data intact."""
        ck = self.checker
        self.rng = rng = random.Random(f"{self.seed}/{case}")
        self.pattern = rng.randbytes(65536).replace(b"\0", b"\xff")

        def paint(start, end):
            if start < end:
                ck.dos.cpu.mem_write(start, self.junk(end - start))

        for block in buffers:
            self.guard(block)
        if not MSC:
            if not LAYOUT.arena <= arena <= LAYOUT.arena_end:
                raise SpecError("argument buffers do not fit in the arena")
            stack = 16 * LAYOUT.stack
            # SS:6 holds the hardware coprocessor flag installed by install_distance.
            paint(stack, stack + 6)
            paint(stack + (7 if "fpu" in ck.setup else 6), stack + 0x10000)
            paint(arena, LAYOUT.arena_end)
            for start, end in self.bss:
                paint(start, end)
            return

        ds = 16 * DS
        if ck.base is None:
            # Uninitialized DGROUP starts beyond the load image. Heap and DOS
            # arena are shared blocks, written over this fill by run_sides.
            paint(len(ck.dos.image), ds + 0x10000)
            paint(far_start, FAR_END)
        else:
            paint(ds + STACK_LO, ds + NEAR)
            paint(ds + NEAR, ds + arena.near)
            paint(far_start, arena.far)


def borland_bss(ck):
    """Read the actual startup zeroing loop. BSS lies INSIDE the resident MZ."""
    if ck.fixture_image is not None:
        return []
    cpu = ck.dos.cpu
    loop = bytes(cpu.mem_read(0xb3, 11))
    if loop[0] != 0xbf or loop[3] != 0xb9 or loop[6:] != bytes.fromhex("2bcffcf3aa"):
        raise SpecError("unknown Borland BSS initialization")
    lo, hi = (16 * ck.dos.ds + struct.unpack_from("<H", loop, i)[0] for i in (1, 4))
    if not lo < hi <= ck.dos.image_end:
        raise SpecError("invalid Borland BSS bounds")
    # The distance dispatcher and EMS model install pointers in DGROUP.
    reserved = getattr(ck.dos, "reserved", [])
    ranges = []
    for at, size in sorted(reserved):
        if at < hi and at + size > lo:
            ranges.append((lo, at))
            lo = max(lo, at + size)
    return ranges + [(lo, hi)]


def aggregate(results, entry):
    """All variants for ONE edition/entry must have the same denominator."""
    heads = set(results[0]["heads"])
    if any(set(r["heads"]) != heads for r in results):
        raise SpecError("variant block sets disagree")
    missed = heads.intersection(*(r["missing"] for r in results))
    waived = set().union(*(r["waived"] for r in results))
    count = len(heads)
    uncovered = missed - waived
    ok = len(uncovered) * 10 <= count or (count >= 3 and len(uncovered) == 1)
    def address(p):
        return f"{entry[0] + 0x1000:04x}:{p - 16 * entry[0]:04x}"
    return dict(blocks=count, hit=count - len(missed), waived=list(map(address, sorted(missed & waived))),
                missing=list(map(address, sorted(uncovered))), coverage_ok=ok)
