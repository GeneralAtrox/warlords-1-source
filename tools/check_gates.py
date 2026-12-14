"""Original basic-block coverage and case-local junk for check_function.py."""
import bisect
import csv
import ctypes as ct
import functools
import random
import re

from unicorn import UC_HOOK_BLOCK

from check_dos import DS, FAR_END, NEAR, STACK_LO, x87_patch
from check_values import EDITION, FUNCTIONS, GUARD, SpecError, ghidra


def linear(entry):
    return 16 * entry[0] + entry[1]


@functools.cache
def entries():
    """Function starts that bound a body; export artifacts (entries inside another function) are not."""
    with (FUNCTIONS.parent / "export-artifacts.tsv").open(encoding="utf-8") as stream:
        artifacts = {r["entry"] for r in csv.DictReader(stream, delimiter="\t") if r["edition"] == EDITION}
    with FUNCTIONS.open(encoding="utf-8") as stream:
        return sorted(linear(ghidra(r["entry"])) for r in csv.DictReader(stream, delimiter="\t")
                      if r["edition"] == EDITION and r["entry"] not in artifacts)


def static_blocks(image, entry):
    """Walk reachable instructions by CS offset. Calls split blocks but only their returns are followed."""
    import capstone as cs
    from capstone import x86

    seg, start = entry
    base = 16 * seg
    end = next((p for p in entries() if p > base + start), len(image))
    stop = min(0x10000, end - base, len(image) - base)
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
            code = image[base + ip:base + min(stop, ip + 15)]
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
    def __init__(self, checker, seed):
        self.checker, self.seed = checker, seed
        self.seg = checker.entry[0]
        self.heads = static_blocks(checker.dos.image, checker.entry)
        self.waived = set()
        for token in re.findall(r"\bwaive=(\S+)", checker.spec.get("notes") or ""):
            if not re.fullmatch(r"[\da-fA-F]{4}:[\da-fA-F]{4}", token) or linear(ghidra(token)) not in self.heads:
                raise SpecError(f"waive={token} is not a basic block of this function")
            self.waived.add(linear(ghidra(token)))
        self.missing = set(self.heads) - self.waived
        try:
            self.prime = checker.lib.w1c_prime_stack
        except AttributeError:
            raise SpecError("rebuild the compare DLL with tools/build_compare_dll.py for stack fill")
        self.prime.argtypes, self.prime.restype = [ct.c_char_p], None
        cpu = checker.dos.cpu
        if checker.gates:
            cpu.hook_del(checker.gates.hook)
        self.hook = cpu.hook_add(UC_HOOK_BLOCK, self.hit, begin=self.heads[0], end=self.heads[-1])
        if checker.base is not None or checker.gates:
            cpu.ctl_remove_cache(self.heads[0], self.heads[-1] + 1)

    def hit(self, cpu, address, size, data):
        if not self.missing or self.checker.phase != "original":
            return
        # Unicorn may execute straight through a static join without starting a new translation block.
        i = bisect.bisect_left(self.heads, address)
        while i < len(self.heads) and self.heads[i] < address + size:
            self.missing.discard(self.heads[i])
            i += 1

    def verdict(self, cases):
        total, missed = len(self.heads), len(self.missing)
        stats = f"{cases} cases, blocks {total - missed}/{total}"
        if missed * 10 <= total or (total >= 3 and missed == 1):
            return f"matches ({stats})"
        unhit = ",".join(f"{self.seg + 0x1000:04x}:{p - 16 * self.seg:04x}" for p in sorted(self.missing))
        return f"matched_low_coverage ({stats}, unhit={unhit})"

    def junk(self, n):
        return (self.pattern * ((n + 65535) // 65536))[:n]

    def fill(self, case, arena, far_start, buffers):
        """Leave input RNG, initialized image, environment and declared data intact."""
        ck = self.checker
        rng = random.Random(f"{self.seed}/{case}")
        self.pattern = rng.randbytes(65536).replace(b"\0", b"\xff")

        def paint(start, end):
            if start < end:
                ck.dos.cpu.mem_write(start, self.junk(end - start))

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
        for block in buffers:
            # Both sides get the same red zones. Leave explicit zero bytes alone.
            pad = rng.randbytes(2 * GUARD).replace(b"\0", b"\xff")
            block.c[:GUARD], block.c[-GUARD:] = pad[:GUARD], pad[GUARD:]
