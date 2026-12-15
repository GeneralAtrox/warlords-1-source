"""Run one original retail 2.10 function and its rebuilt C function on the same generated inputs.

Usage:
  .work/checker/venv/Scripts/python -I tools/check_function.py --dos-check NAME.. [--json] [--refresh]
  .work/checker/venv/Scripts/python -I tools/check_function.py NAME.. | --all [--cases N] [--seed S] [--c-symbol S]
      [--research DIR] [--library DLL] [--install DIR] [--budget SECONDS] [--pidfile FILE] [--no-gates]

Exit codes: 0 matches (N cases, blocks H/T), 1 differs, 2 cannot be checked, 3 matched_low_coverage.
--all prints failures and a summary (check_limits.py). --research holds WARLORDS.mz.exe and calls.tsv.
Build the compare DLL with tools/build_compare_dll.py. --no-gates runs the old ungated comparison.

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
             dosmem[=PARAS] and dosblocks=A+B.. model DOS memory and the run-time heap (tools/check_memory.py);
             reg:R=EXPR, ret=R and frame=NAME seed entry registers, read the result from a register or flag, and
             give a fragment its caller's frame, near[=OFF] enters by a near call (tools/check_calls.py);
             seconds=S and polls=N bound a case, input=EVENTS scripts the keyboard and mouse (tools/check_input.py,
             tools/check_limits.py); env=NAME starts every case from an
             environment of original initialisation (tools/check_env.py; globals then take keep(N)); files
             file:NAME=GEN and flip:NAME=N model DOS files (tools/check_files.py)
  entry      optional: SSSS:OOOO (Ghidra) when research/functions.tsv has no unique compiled_name row yet
  notes      free text, including waive=SSSS:OOOO reason for an unreachable original block
  originals  optional: `;`-separated callees that run as the ORIGINAL code, `PROTOTYPE @ PLACE` (PLACE a label
             or SSSS:OOOO, or *g for the far pointer global g), then options: stdcall, pascal, regs=R+R.., ret=R,
             log (tools/check_hooks.py). The C calls them with W1C_CALL (blocks/block_hooks.h); every call is
             logged with its arguments and compared in order (tools/check_calls.py). I/O: blocks/block_io.h.

Each buffer and global is compared byte for byte after the call (buffers with guard bytes on both sides), and
so is the return value (AL, AX or DX:AX by the C return type). Stack frames that grow below the stack area
(DS:d1d0, deep original callees) are scratch on both sides. A write by the original outside the stack, the
arenas and the declared blocks is a difference: the spec must list that global. x87 code runs (check_dos.py).
"""
import argparse
import csv
import ctypes as ct
import os
import random
import sys
import time
from pathlib import Path

if __name__ == "__main__" and "--dos-check" in sys.argv[1:]:
    root = Path(__file__).resolve().parents[1]
    sys.path.insert(0, str(root / "tools/dos_check"))
    from dos_check.__main__ import main as dos_main
    sys.argv.remove("--dos-check")
    sys.argv.extend(["--repo", str(root)])
    sys.exit(dos_main())

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_calls as calls  # noqa: E402
import check_env  # noqa: E402
import check_files  # noqa: E402
import check_gates  # noqa: E402
import check_hooks as hooks  # noqa: E402
import check_limits  # noqa: E402
import check_memory  # noqa: E402
from check_input import POLLS  # noqa: E402
from check_io import IoModel, Side  # noqa: E402
from check_limits import Waits  # noqa: E402

from check_dos import DS, FAR, NEAR_END, STACK_LO, Original
from check_values import (ROOT, Arena, Block, FarPointer, GUARD, SegPointer, SpecError, generate, ghidra, norm,
                          parse_prototype, retail_names, split)
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_AH, UC_X86_REG_AX, UC_X86_REG_DX

SPECS = ROOT / "research/check-specs.tsv"
RESEARCH = Path(r"D:\Warlords 3 Darklords Rising Source\ResearchFiles\Warlords 1\decompilation\retail-2.10")
INSTALLS = (ROOT / ".work/retail", Path(r"C:\Games\GOG Galaxy\Games\Warlords"))  # The game folder: files, file()
# Run-time library scratch the original may write and C never has: the x87 square root's flag byte and its
# double temporary (39e5:3e65..3e92). Never compared, never a stray write.
RUNTIME_SCRATCH = [(0x924C, 1), (0x8C3F, 8)]


class Checker:
    def __init__(self, spec, research, library, install=None, c_symbol=None, gates=True):
        self.gated, self.gates = gates, None
        self.spec, self.install = spec, install
        self.symbol, self.result, self.params = parse_prototype(spec["prototype"])
        self.symbol = c_symbol or self.symbol
        own = split(spec.get("setup"), " ")
        tokens, env, steps, env_tokens = check_env.merge(own)
        self.setup, self.base = dict((s.split("=", 1) + [""])[:2] for s in tokens), None
        self.limit = int(self.setup.get("limit", 2000000))
        self.seconds = float(self.setup.get("seconds", check_limits.CASE_SECONDS))
        self.watchdog, self.phase, self.case_text = check_limits.watch(), "start", ""
        self.watched, self.write_hooks = None, []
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
        self.entered_hooks, self.foreign_ah, self.call_sps = [], 0, {}
        io_tokens = ("port:", "int:", "input=")
        self.io = IoModel(self, [t for t in tokens if t.startswith(io_tokens)], check_memory.parse(self.setup),
                          check_files.parse(self.setup, tokens, install), int(self.setup.get("polls", POLLS)),
                          [t for t in env_tokens if t.startswith(io_tokens)] if env else None,
                          [t for t in own if t.startswith("int:")])
        self.callees = [hooks.Callee(self, text) for text in split(spec.get("originals"), ";")]
        for callee in self.callees:
            linear = 16 * callee.entry[0] + callee.entry[1]
            self.dos.cpu.hook_add(UC_HOOK_CODE, lambda cpu, *_, c=callee: c.entered(cpu), begin=linear, end=linear)
        self.calls = calls.CallLog(self)
        self.near = calls.near_return(self, research) if "near" in self.setup else None
        if env:
            check_env.build(self, env, steps)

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
        return calls.pinned(self, pointer)

    def interrupt(self, cpu, number):
        if self.io.original_interrupt(cpu, number):
            if self.io.problem or self.io.exited:
                cpu.emu_stop()
        elif not hooks.clock_read(self, cpu, number):
            self.foreign_int, self.foreign_ah = number, cpu.reg_read(UC_X86_REG_AH)
            cpu.emu_stop()

    def make_case(self, rng, edge, k):
        values, blocks, self.globals, self.stray, self.far, self.global_names = {}, [], [], [], [], set()
        video = any(item.partition("@")[2].strip().startswith("video:")
                    for item in split(self.spec.get("globals"), ";"))
        memory = self.io.memory
        if self.base is not None:
            self.dos.cpu.mem_write(0, self.base)
        far_start = FAR + 0x10000 if video else FAR
        arena = Arena(far_start, check_memory.HEAP_LO if memory else NEAR_END)
        for item in split(self.spec.get("inputs"), ";"):
            name, _, gen = item.partition("=")
            value = generate(calls.codes(self, gen, name.strip()), rng, edge, self.install)
            if isinstance(value, bytes):
                value = arena.buffer(name.strip(), value)
                blocks.append(value)
            values[name.strip()] = value
        for item in split(self.spec.get("globals"), ";"):
            head, _, gen = item.partition("=")
            name, _, place = head.partition("@")
            name, gen = name.strip(), check_env.keep_bytes(self, gen.strip(), place)
            self.global_names.add(name)
            if gen.startswith(("farptr(", "segptr(")) and gen.endswith(")"):
                kind = FarPointer if gen[0] == "f" else SegPointer
                far = kind(name, self.location(place), generate(gen[7:-1], rng, None, self.install), arena)
                self.far.append(far)
                self.globals.append(far.slot)
                blocks.append(far.target)
                values[name] = far.target
                continue
            data = generate(calls.codes(self, gen, name), rng, None, self.install)
            block = Block(name, *self.location(place), data, False)
            self.globals.append(block)
            values[name] = block
        if self.gates:
            self.gates.fill(k, arena, far_start, blocks)
        if memory:
            self.globals += memory.new_blocks(self.dos.image, self.gates.junk if self.gates else bytes)
        self.io.new_case(rng)
        hooks.watch_writes(self)
        return values, blocks + self.globals

    def waiting(self, text):
        """The side running now waits for input (check_io.py): the rebuilt C cannot be stopped from inside."""
        if self.phase == "rebuilt":
            self.watchdog.finish(f"differs: {self.case_text}: the rebuilt side {text}; the original returned", 1)

    def overdue(self):
        """The watchdog's verdict when a case passes its time (check_limits.py)."""
        stalled = self.io.stalled("time")
        if self.phase == "rebuilt" and stalled:
            return f"differs: {self.case_text}: the rebuilt side {stalled}; the original returned", 1
        who = "the rebuilt side" if self.phase == "rebuilt" else f"the {self.phase} side"
        return f"cannot be checked: {who} did not finish {self.case_text} within {self.seconds:g} s", 2

    def run_case(self, rng, edge, k=0):
        values, blocks = self.make_case(rng, edge, k)
        words, c_args, (prepare, frame) = calls.arguments(self, values)
        shown = " ".join(f"{k}={v}" if not isinstance(v, Block) else f"{k}={bytes(v.c)[GUARD:GUARD + 12].hex()}"
                         for k, v in values.items() if k not in self.global_names)
        self.case_text = f"case {k} input {shown or '(globals only)'}"
        self.phase, start = "original", time.monotonic()
        self.watchdog.arm(self.seconds, self.overdue)
        try:
            return self.run_sides(values, blocks, words, c_args, prepare, frame, shown, start)
        finally:
            self.watchdog.disarm()
            self.phase = "done"

    def run_sides(self, values, blocks, words, c_args, prepare, frame, shown, start):
        cpu, self.blocks = self.dos.cpu, blocks
        for block in blocks:
            block.write(cpu)
        before = hooks.snapshot(cpu) if self.callees else None
        self.foreign_int = self.callee_sp = self.bridge_problem = None
        self.call_sps = {}
        self.stack_low = 16 * DS + STACK_LO
        self.clock = 0
        self.io.reset()
        if not self.dos.run(self.entry, *words, instruction_limit=self.limit, prepare=prepare, frame=frame,
                            near=self.near, timeout=self.seconds) and not self.io.exited:
            late = time.monotonic() - start >= self.seconds
            stalled = self.io.waiting or (not self.io.problem and self.io.stalled("time" if late else "instruction"))
            if stalled or late:
                raise Waits(f"{stalled or f'original did not finish within {self.seconds:g} s'} in "
                            f"{self.case_text.partition(' input')[0]}")
            return shown, self.io.problem or (
                f"original used INT {self.foreign_int:02x}h AH={self.foreign_ah:02x}h, not declared (setup "
                f"int:{self.foreign_int:02x}.{self.foreign_ah:02x}=..)" if self.foreign_int is not None
                else "original did not return (instruction limit or stack)")
        if self.io.problem:
            return shown, self.io.problem
        original_io, exited, files = self.io.log, self.io.exited, self.io.files
        original_files = files.written_files() if files else None
        ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        returned = Side(cpu=cpu).get(self.setup["ret"]) if self.setup.get("ret") else ax | dx << 16
        if self.stray:
            at = self.stray[0] - 16 * DS
            where = f"ds:0x{at:04x}" if 0 <= at < 0x10000 else f"linear 0x{self.stray[0]:05x}"
            return shown, f"original wrote undeclared memory at {where}; list it in globals"
        after = hooks.snapshot(cpu) if before else None
        if before:  # The rebuilt side's original callees start from the same memory.
            cpu.mem_write(0, before)
        self.clock = 0
        self.io.reset()
        self.phase = "rebuilt"
        try:
            if self.gates:
                self.gates.prime(self.gates.pattern)
            result = self.function(*c_args)
        except OSError as error:
            return shown, f"rebuilt C crashed: {error}"
        problem = self.bridge_problem or self.io.problem or self.io.difference(original_io) or (
            files and check_files.file_difference(original_files, files.written_files()))
        rebuilt = hooks.snapshot(cpu) if before else None
        if before:
            cpu.mem_write(0, after)
        for far in self.far:
            problem = problem or far.sync(self.resolve)
        if problem:
            return shown, problem
        if self.result[0] is not None and not exited:  # A program that exits has no result.
            original = norm(returned, self.result)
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
        stack = [(self.stack_low, 16 * DS + STACK_LO)]
        return shown, hooks.memory_difference(after, rebuilt, self.blocks, self.ignored + stack)

    def check(self, cases, seed):
        rng = random.Random(seed)
        self.gates = check_gates.Gates(self, seed) if self.gated else None
        for k in range(cases):
            shown, problem = self.run_case(rng, k if k < 2 else None, k)
            if problem:
                return f"differs: case {k} input {shown or '(globals only)'}: {problem}"
        return self.gates.verdict(cases) if self.gates else f"matches ({cases} cases)"


def load_spec(name):
    with SPECS.open(encoding="utf-8") as stream:
        rows = [r for r in csv.DictReader(stream, delimiter="\t") if not r["name"].startswith("#")]
    for row in rows:
        if row["name"] in (name, "w1_" + name):
            return row
    raise SpecError(f"{name} has no row in research/check-specs.tsv")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*")
    parser.add_argument("--all", action="store_true", help="every row of the spec table")
    parser.add_argument("--cases", type=int, default=200)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--no-gates", action="store_true", help="legacy comparison without coverage or junk fill")
    parser.add_argument("--c-symbol", help="call this C function instead of the spec's (for a negative check)")
    local = ROOT / ".work/checker/research"
    parser.add_argument("--research", type=Path, default=local if local.exists() else RESEARCH)
    parser.add_argument("--library", type=Path, default=ROOT / ".work/checker/dll/warlords1_compare.dll")
    parser.add_argument("--install", type=Path, default=next(filter(Path.exists, INSTALLS), None))
    parser.add_argument("--budget", type=float, default=check_limits.BUDGET, help="seconds for the whole run")
    parser.add_argument("--pidfile", type=Path, help="write this process's PID here")
    parser.add_argument("--worker", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.pidfile:
        args.pidfile.write_text(str(os.getpid()))
    if args.all:
        with SPECS.open(encoding="utf-8") as stream:
            args.names = [r["name"] for r in csv.DictReader(stream, delimiter="\t") if not r["name"].startswith("#")]
    if len(args.names) > 1 and not args.worker:  # Several rows: a supervised worker process (check_limits.py).
        passthrough = ["--cases", str(args.cases), "--seed", str(args.seed), "--research", str(args.research),
                       "--library", str(args.library)] + (["--install", str(args.install)] if args.install else []) + (
                       ["--c-symbol", args.c_symbol] if args.c_symbol else [])
        if args.no_gates:
            passthrough.append("--no-gates")
        status, matched = check_limits.supervise(args.names, passthrough, args.budget, not args.all)
        if args.all:
            print(f"{matched}/{len(args.names)} rows match")
        return status
    watchdog, status = check_limits.watch(args.budget), 0
    for name in args.names:
        watchdog.name = name
        try:
            checker = Checker(load_spec(name), args.research, args.library, args.install, args.c_symbol, not args.no_gates)
            verdict = checker.check(args.cases, args.seed)
        except SpecError as error:  # Waits too: the original waits for input or runs out of time.
            verdict = f"cannot be checked: {error}"
        except Exception as error:  # A checker fault on one row must not stop a batch.
            verdict = f"cannot be checked: checker error {type(error).__name__}: {error}"
        print(f"{name} {verdict}", flush=True)
        status = max(status, check_limits.status_of(f"{name} {verdict}"))
    return status


if __name__ == "__main__":
    sys.exit(main())
