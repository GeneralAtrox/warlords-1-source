"""Run one original retail 2.10 function and its rebuilt C function on the same generated inputs.

Usage:
  .work/checker/venv/Scripts/python -I tools/check_function.py NAME [--cases N] [--seed S] [--c-symbol SYMBOL]
      [--research DIR] [--library DLL] [--install DIR]

Prints `NAME matches (N cases)`, `NAME differs: case K ...` or `NAME cannot be checked: why`.
Exit code 0 matches, 1 differs, 2 cannot be checked. --research is the folder with WARLORDS.mz.exe and calls.tsv
(default .work/checker/research, else the research root's decompilation/retail-2.10); --library the compare DLL
tools/build_compare_dll.py makes (default .work/checker/dll/warlords1_compare.dll).

A function becomes checkable by one row in research/check-specs.tsv (tab-separated):

  name       the C symbol (NAME on the command line may omit the w1_ prefix)
  prototype  the C prototype; it gives the C argument and return types (int is the DOS 16-bit int)
  inputs     `;`-separated generated values:  x=int(LO..HI)  x=pick(A,B,..)
             buffers: b=bytes(N[,LO..HI])  b=words(N[,LO..HI])  b=fixed(HEXBYTES)  b=file(PATH,OFF,N)
             overlays seed part of a buffer apart: bytes(24) +0x2:words(1,0..155)
  globals    `;`-separated original memory blocks, seeded like buffers and compared after the call:
             g@LOCATION=GENERATOR. LOCATION is ds:0xOFF (DGROUP), abs:SSSS:0xOFF (Ghidra segment),
             ref:FUNC+0xN (the DGROUP word operand at that code byte) or segref:FUNC+0xN:0xOFF.
             g@LOCATION=farptr(GENERATOR): the global is a far pointer (offset, segment) to a guarded buffer
             the checker makes; C takes ptr(g+N) for the buffer or cell(g) for the pointer variable.
             g@LOCATION=segptr(GENERATOR): the global is a segment word; the buffer starts at offset 0 of it.
             g@LOCATION=code(PLACE): a far code pointer (offset, segment) to an original function, for an
             indirect call; an `originals` callee `PROTO @ *g` runs whatever g holds when the C calls it.
             code(PLACE) is also an overlay in any buffer or global (`bytes(8) +0x2:code(P)`), for a far call
             through a table or struct (call far [bx+2]); the callee then says `@ *g+2`.
             LOCATION video:0xOFF is video memory at A000:OFF (the far arena then starts at B000:0).
  dos_args   comma-separated words pushed for the original (cdecl, first argument lowest). The game is
             medium model: a data pointer is near, one word. near(b+N) pushes the offset, far(b+N) offset then
             segment, long(v) two words. Blank: inputs in order (integers as words, buffers as near(b)).
  c_args     comma-separated C arguments: values, ptr(b+N) for a pointer, cell(g). Blank: inputs in order
             (buffers as pointers). Globals reach C only through ptr(g).
  setup      optional, space-separated: limit=N (instructions per call), ignore=ds:0xOFF+N[,..] (bytes the
             original writes that are run-time scratch, not compared; RUNTIME_SCRATCH below is always ignored);
             port:0xPORT=.. and int:NN.AH=.. declare port reads and interrupt services (tools/check_io.py);
             dosmem[=PARAS] and dosblocks=A+B.. model DOS memory and the run-time heap (tools/check_memory.py)
  entry      optional: SSSS:OOOO (Ghidra) when research/functions.tsv has no unique compiled_name row yet
  notes      free text
  originals  optional: `;`-separated callees that run as the ORIGINAL code, `PROTOTYPE @ PLACE` (PLACE a label
             or SSSS:OOOO, or *g for the far pointer global g). The C calls them with W1C_CALL
             (src/modern/warlords1/blocks/block_hooks.h). Port I/O and interrupts: blocks/block_io.h.

Each buffer and global is compared byte for byte after the call (buffers with guard bytes on both sides), and
so is the return value (AL, AX or DX:AX by the C return type). A write by the original outside the stack, the
arenas and the declared blocks is a difference: the spec must list that global. x87 code runs (check_dos.py).
"""
import argparse
import csv
import ctypes as ct
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_hooks as hooks  # noqa: E402
import check_memory  # noqa: E402
from check_io import IoModel  # noqa: E402
import re
import struct

from check_dos import DS, FAR, NEAR_END, Original
from check_values import (ROOT, Arena, Block, FarPointer, GUARD, Ref, SegPointer, SpecError, generate, norm,
                          parse_prototype, split)
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.x86_const import UC_X86_REG_AH, UC_X86_REG_AX, UC_X86_REG_DX, UC_X86_REG_SP

SPECS, FUNCTIONS = ROOT / "research/check-specs.tsv", ROOT / "research/functions.tsv"
NAME_MAP = ROOT / "src/modern/warlords1/name-map.tsv"
RESEARCH = Path(r"C:\Projects\Warlords 3 Darklords Rising Source\ResearchFiles\Warlords 1\decompilation\retail-2.10")
EDITION = "retail-2.10"
# Run-time library scratch the original may write and C never has: the x87 square root's flag byte and its
# double temporary (39e5:3e65..3e92). Never compared, never a stray write.
RUNTIME_SCRATCH = [(0x924C, 1), (0x8C3F, 8)]


def ghidra(text):
    seg, off = (int(v, 16) for v in text.split(":"))
    return seg - 0x1000, off


def retail_names():
    """name -> [entries] from functions.tsv labels and compiled names, and name-map.tsv."""
    names = {}
    with FUNCTIONS.open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row["edition"] == EDITION:
                for label in {row["listing_label"], row["evidence_label"], row["compiled_name"]} - {""}:
                    names.setdefault(label, set()).add(row["entry"])
    with NAME_MAP.open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row["edition"] == EDITION:
                names.setdefault(row["name"], set()).add(row["address"])
    return names


class Checker:
    def __init__(self, spec, research, library, install=None, c_symbol=None):
        self.spec, self.install = spec, install
        self.symbol, self.result, self.params = parse_prototype(spec["prototype"])
        self.symbol = c_symbol or self.symbol
        self.setup = dict((s.split("=", 1) + [""])[:2] for s in split(spec.get("setup"), " "))
        self.limit = int(self.setup.get("limit", 2000000))
        self.dos = Original(research / "WARLORDS.mz.exe")
        self.dos.other_interrupt = self.interrupt
        self.names = retail_names()
        self.ignored = [(16 * DS + off, 16 * DS + off + n) for off, n in RUNTIME_SCRATCH]
        for item in split(self.setup.get("ignore"), ","):
            place, _, n = item.rpartition("+")
            seg, off = self.location(place)
            self.ignored.append((16 * seg + off, 16 * seg + off + int(n, 0)))
        self.entry = self.entry_of(spec.get("entry") or spec["name"])
        self.lib = ct.CDLL(str(Path(library).resolve()))
        try:
            self.function = getattr(self.lib, self.symbol)
        except AttributeError:
            raise SpecError(f"{self.symbol} is not exported by {Path(library).name}")
        self.function.argtypes, self.function.restype = self.params, self.result[0]
        self.foreign_int, self.globals, self.stray, self.blocks, self.far = None, [], [], [], []
        self.bridging, self.callee_sp, self.bridge_problem, self.clock = False, None, None, 0
        self.entered_hooks, self.foreign_ah = [], 0
        self.io = IoModel(self, [t for t in split(spec.get("setup"), " ") if t.startswith(("port:", "int:"))],
                          check_memory.parse(self.setup))
        self.callees = [hooks.Callee(self, text) for text in split(spec.get("originals"), ";")]
        for callee in self.callees:
            linear = 16 * callee.entry[0] + callee.entry[1]
            self.dos.cpu.hook_add(UC_HOOK_CODE, lambda cpu, *_, c=callee: c.entered(cpu), begin=linear, end=linear)
        self.dos.cpu.hook_add(UC_HOOK_MEM_WRITE, self.memory_write)

    def entry_of(self, text):
        if ":" in text:
            return ghidra(text)
        found = self.names.get(text) or self.names.get("w1_" + text) or set()
        if len(found) != 1:
            raise SpecError(f"'{text}' names {len(found)} retail entries; give the spec's entry column")
        return ghidra(next(iter(found)))

    def all_blocks(self):
        return self.blocks

    def sync_to_dos(self):
        problem = next(filter(None, (far.sync(self.resolve) for far in self.far)), None)
        for block in self.blocks:
            block.write(self.dos.cpu)
        return problem

    def sync_from_dos(self):
        for block in self.blocks:
            ct.memmove(block.c, bytes(self.dos.cpu.mem_read(block.start, len(block.c))), len(block.c))
        return next(filter(None, (far.back(self.lookup) for far in self.far)), None)

    def resolve(self, address):
        return hooks.resolve(self.blocks, address)

    def lookup(self, seg, off):
        return hooks.lookup(self.blocks, seg, off)

    def location(self, text):
        kind, _, rest = text.strip().partition(":")
        def code(expr):
            name, _, n = expr.partition("+")
            seg, off = self.entry_of(name)
            return 16 * seg + off + (int(n, 0) if n else 0)
        if kind == "ds":
            return DS, int(rest, 0)
        if kind == "video":
            return 0xA000, int(rest, 0)
        if kind == "abs":
            seg, off = rest.split(":")
            return int(seg, 16) - 0x1000, int(off, 0)
        if kind == "ref":
            return DS, self.dos.word(code(rest))
        if kind == "segref":
            expr, off = rest.rsplit(":", 1)
            return self.dos.word(code(expr)), int(off, 0)
        raise SpecError(f"unknown location '{text}'")

    def pinned(self, pointer):
        """The PLACE of code(PLACE) at byte N of global or input `name`, for an `originals` callee `@ *name+N`."""
        name, _, n = pointer.partition("+")
        for item in split(self.spec.get("globals"), ";") + split(self.spec.get("inputs"), ";"):
            head, _, gen = item.partition("=")
            if head.partition("@")[0].strip() == name.strip():
                for at, place in re.findall(r"(?:^|\+((?:0x)?[0-9a-fA-F]+):)code\(([^)]*)\)", gen.strip()):
                    if int(at or "0", 0) == int(n or "0", 0):
                        return place.strip()
        raise SpecError(f"'*{pointer}': no code(PLACE) at that byte of a global or input {name}")

    def codes(self, gen):
        """code(PLACE), alone or as an overlay, becomes the far code pointer's 4 bytes."""
        def far(m):
            seg, off = self.entry_of(m.group(1).strip())
            return f"fixed({struct.pack('<HH', off, seg).hex()})"
        return re.sub(r"code\(([^)]*)\)", far, gen)

    def interrupt(self, cpu, number):
        if self.io.original_interrupt(cpu, number):
            if self.io.problem:
                cpu.emu_stop()
        elif not hooks.clock_read(self, cpu, number):
            self.foreign_int, self.foreign_ah = number, cpu.reg_read(UC_X86_REG_AH)
            cpu.emu_stop()

    def memory_write(self, cpu, access, address, size, value, data):
        if self.bridging or any(lo <= address < hi for lo, hi in hooks.SKIP + self.ignored):
            return
        if self.callee_sp is not None:  # An original callee's writes are compared with the rebuilt side's.
            if cpu.reg_read(UC_X86_REG_SP) <= self.callee_sp:
                return
            self.callee_sp = None
        if not any(b.start <= address < b.start + len(b.c) for b in self.globals):
            self.stray.append(address)

    def make_case(self, rng, edge):
        values, blocks, self.globals, self.stray, self.far, self.global_names = {}, [], [], [], [], set()
        video = any(item.partition("@")[2].strip().startswith("video:")
                    for item in split(self.spec.get("globals"), ";"))
        memory = self.io.memory
        arena = Arena(FAR + 0x10000 if video else FAR, check_memory.HEAP_LO if memory else NEAR_END)
        for item in split(self.spec.get("inputs"), ";"):
            name, _, gen = item.partition("=")
            value = generate(self.codes(gen), rng, edge, self.install)
            if isinstance(value, bytes):
                value = arena.buffer(name.strip(), value)
                blocks.append(value)
            values[name.strip()] = value
        for item in split(self.spec.get("globals"), ";"):
            head, _, gen = item.partition("=")
            name, _, place = head.partition("@")
            name, gen = name.strip(), gen.strip()
            self.global_names.add(name)
            if gen.startswith(("farptr(", "segptr(")) and gen.endswith(")"):
                kind = FarPointer if gen[0] == "f" else SegPointer
                far = kind(name, self.location(place), generate(gen[7:-1], rng, None, self.install), arena)
                self.far.append(far)
                self.globals.append(far.slot)
                blocks.append(far.target)
                values[name] = far.target
                continue
            data = generate(self.codes(gen), rng, None, self.install)
            block = Block(name, *self.location(place), data, False)
            self.globals.append(block)
            values[name] = block
        self.globals += memory.new_blocks(self.dos.image) if memory else []
        self.io.new_case(rng)
        return values, blocks + self.globals

    def arguments(self, values):
        def near(ref):
            if ref.block.seg != DS:
                raise SpecError(f"near({ref.block.name}): the buffer is in the far arena (too big); use far()")
            return [ref.block.off + ref.offset]
        def far(ref):
            return [ref.block.off + ref.offset, ref.block.seg]
        def long(v):
            return [v & 0xFFFF, (v >> 16) & 0xFFFF]
        def ptr(ref):
            lead = GUARD if ref.block.guard else 0
            return ct.c_void_p(ct.addressof(ref.block.c) + lead + ref.offset)
        def cell(ref):
            if ref.block.far is None:
                raise SpecError(f"cell({ref.block.name}): not a farptr global")
            return ct.c_void_p(ct.addressof(ref.block.far.cell))
        env = {"__builtins__": {}, "near": near, "far": far, "long": long, "ptr": ptr, "cell": cell, **values}
        inputs = [v for k, v in values.items() if k not in self.global_names]
        if self.spec.get("dos_args", "").strip():
            raw = eval("(" + self.spec["dos_args"] + ",)", env)
        else:
            raw = [near(v) if isinstance(v, Ref) else v for v in inputs]
        words = []
        for item in raw:
            words.extend(item if isinstance(item, list) else [item & 0xFFFF])
        if self.spec.get("c_args", "").strip():
            c_args = list(eval("(" + self.spec["c_args"] + ",)", env))
        else:
            c_args = [ptr(v) if isinstance(v, Ref) else v for v in inputs]
        if len(c_args) != len(self.params):
            raise SpecError(f"{len(c_args)} C arguments for {len(self.params)} parameters")
        return words, c_args

    def run_case(self, rng, edge):
        values, blocks = self.make_case(rng, edge)
        words, c_args = self.arguments(values)
        shown = " ".join(f"{k}={v}" if not isinstance(v, Block) else f"{k}={bytes(v.c)[GUARD:GUARD + 12].hex()}"
                         for k, v in values.items() if k not in self.global_names)
        cpu, self.blocks = self.dos.cpu, blocks
        for block in blocks:
            block.write(cpu)
        before = hooks.snapshot(cpu) if self.callees else None
        self.foreign_int = self.callee_sp = self.bridge_problem = None
        self.clock = 0
        self.io.reset()
        if not self.dos.run(self.entry, *words, instruction_limit=self.limit):
            return shown, self.io.problem or (
                f"original used INT {self.foreign_int:02x}h AH={self.foreign_ah:02x}h, not declared (setup "
                f"int:{self.foreign_int:02x}.{self.foreign_ah:02x}=..)" if self.foreign_int is not None
                else "original did not return (instruction limit or stack)")
        if self.io.problem:
            return shown, self.io.problem
        original_io = self.io.log
        ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        if self.stray:
            at = self.stray[0] - 16 * DS
            where = f"ds:0x{at:04x}" if 0 <= at < 0x10000 else f"linear 0x{self.stray[0]:05x}"
            return shown, f"original wrote undeclared memory at {where}; list it in globals"
        after = hooks.snapshot(cpu) if before else None
        if before:  # The rebuilt side's original callees start from the same memory.
            cpu.mem_write(0, before)
        self.clock = 0
        self.io.reset()
        try:
            result = self.function(*c_args)
        except OSError as error:
            return shown, f"rebuilt C crashed: {error}"
        problem = self.bridge_problem or self.io.problem or self.io.difference(original_io)
        rebuilt = hooks.snapshot(cpu) if before else None
        if before:
            cpu.mem_write(0, after)
        for far in self.far:
            problem = problem or far.sync(self.resolve)
        if problem:
            return shown, problem
        if self.result[0] is not None:
            original = norm(ax | (dx << 16), self.result)
            rebuilt_result = norm(int(getattr(result, "value", result)), self.result)
            if original != rebuilt_result:
                return shown, f"original returns {original} rebuilt returns {rebuilt_result}"
        for block in self.blocks:
            difference = block.first_difference(cpu)
            if difference:
                return shown, difference
        if not before:
            return shown, None
        after, rebuilt = self.dos.patched(after), self.dos.patched(rebuilt)
        return shown, hooks.memory_difference(after, rebuilt, self.blocks, self.ignored)

    def check(self, cases, seed):
        rng = random.Random(seed)
        for k in range(cases):
            shown, problem = self.run_case(rng, k if k < 2 else None)
            if problem:
                return f"differs: case {k} input {shown or '(globals only)'}: {problem}"
        return f"matches ({cases} cases)"


def load_spec(name):
    with SPECS.open(encoding="utf-8") as stream:
        rows = [r for r in csv.DictReader(stream, delimiter="\t") if not r["name"].startswith("#")]
    for row in rows:
        if row["name"] in (name, "w1_" + name):
            return row
    raise SpecError(f"{name} has no row in research/check-specs.tsv")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="+")
    parser.add_argument("--cases", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--c-symbol", help="call this C function instead of the spec's (for a negative check)")
    local = ROOT / ".work/checker/research"
    parser.add_argument("--research", type=Path, default=local if local.exists() else RESEARCH)
    parser.add_argument("--library", type=Path, default=ROOT / ".work/checker/dll/warlords1_compare.dll")
    parser.add_argument("--install", type=Path)
    args = parser.parse_args()
    status = 0
    for name in args.names:
        try:
            checker = Checker(load_spec(name), args.research, args.library, args.install, args.c_symbol)
            verdict = checker.check(args.cases, args.seed)
        except SpecError as error:
            print(f"{name} cannot be checked: {error}")
            status = max(status, 2)
            continue
        print(f"{name} {verdict}")
        status = max(status, int(verdict.startswith("differs")))
    return status


if __name__ == "__main__":
    sys.exit(main())
