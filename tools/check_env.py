"""Ready environments for tools/check_function.py: original initialisation run before every case.

A function that draws in a window, opens a dialog or reads a picture needs the game's state as its start-up
code leaves it: the screen descriptor, the drawing contexts and their callbacks, loaded fonts and pictures, the
save directory. The spec's setup token `env=NAME` names a row of research/check-envs.tsv (tab-separated):

  name    the environment's name
  init    `;`-separated steps, run in order once per checker, as original code in the emulator:
            FUNC(A,B,..)       a far call to the original FUNC (a label or SSSS:OOOO) with word arguments
                               (numbers; near pointers are DGROUP offsets such as 0x2ee)
            ds:0xOFF=HEX       set bytes (any check_function location: ds:, abs:SSSS:0xOFF, ref:..)
            ds:0xOFF=code(P)   set a far code pointer to the original P (offset, then load segment)
            env:OTHER          the steps of environment OTHER first (and its setup tokens)
  setup   setup tokens the environment needs (int:, port:, dosmem, files, ...); they join the spec's own, which
          win where both give one key. They hold while the steps run and while every case runs.
  notes   free text

After the steps the whole 1 MB of memory, the DOS memory arena (check_memory.py) and the files and open
handles (check_files.py) are kept; every case of both sides starts from them. Globals the function reads but
the spec does not vary are seeded `keep(N)`: the N bytes memory holds there before the case (the environment's,
else the load image's), with overlays as usual (`keep(26) +0x4:words(1,0..639)`). Nothing the steps do is
compared: they only build the start. A step that hits an undeclared interrupt or port read, or does not return,
makes the row uncheckable with the step named.
"""
import csv
import re
import struct

from check_values import ROOT, SpecError, split
from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP

ENVS = ROOT / "research/check-envs.tsv"
STEP_LIMIT = 200_000_000


def rows():
    with ENVS.open(encoding="utf-8") as stream:
        return {r["name"]: r for r in csv.DictReader(stream, delimiter="\t") if not r["name"].startswith("#")}


def expand(name, table=None, seen=()):
    """(steps, setup tokens) of environment name, OTHER environments' first."""
    table = table if table is not None else rows()
    if name not in table:
        raise SpecError(f"env={name}: no row in research/check-envs.tsv")
    if name in seen:
        raise SpecError(f"env={name} includes itself")
    steps, tokens = [], []
    for step in split(table[name]["init"], ";"):
        if step.startswith("env:"):
            more, extra = expand(step[4:].strip(), table, seen + (name,))
            steps, tokens = steps + more, tokens + extra
        else:
            steps.append(step)
    return steps, tokens + split(table[name].get("setup"), " ")


def merge(spec_tokens):
    """The spec's setup tokens with its environment's joined in (the spec's win per key), and the env name."""
    name = next((t.partition("=")[2] for t in spec_tokens if t.startswith("env=")), None)
    if not name:
        return spec_tokens, None, []
    steps, env_tokens = expand(name)
    keys = {t.partition("=")[0] for t in spec_tokens}
    merged, taken = [], set()
    for token in env_tokens:
        key = token.partition("=")[0]
        if key not in keys and key not in taken:
            merged.append(token)
            taken.add(key)
    return merged + spec_tokens, name, steps


def keep_bytes(checker, gen, place):
    """keep(N) in a global's generator becomes the bytes memory holds at the global's place before the case."""
    def fixed(m):
        seg, off = checker.location(place)
        start, n = 16 * seg + off, int(m.group(1), 0)
        base = checker.base if checker.base is not None else checker.dos.image
        return f"fixed({bytes(base[start:start + n]).ljust(n, bytes(1)).hex()})"
    return re.sub(r"\bkeep\(\s*((?:0x)?[0-9a-fA-F]+)\s*\)", fixed, gen)


def build(checker, name, steps):
    """Run the environment's steps on the checker's CPU; checker.base becomes the memory every case starts from."""
    from check_hooks import snapshot
    cpu, io = checker.dos.cpu, checker.io
    io.reset()
    if io.memory:
        for block in io.memory.new_blocks(checker.dos.image):
            block.write(cpu)
    checker.bridging = True
    try:
        for step in steps:
            io.log = []
            m = re.fullmatch(r"([\w:]+)\((.*)\)", step)
            if m:
                words = [int(v, 0) for v in split(m.group(2), ",")]
                checker.foreign_int, checker.clock = None, 0
                done = checker.dos.run(checker.entry_of(m.group(1)), *words, instruction_limit=STEP_LIMIT)
                problem = io.problem or (
                    f"INT {checker.foreign_int:02x}h AH={checker.foreign_ah:02x}h is not declared"
                    if checker.foreign_int is not None else None if done else "did not return (at %04x:%04x)" % (
                        cpu.reg_read(UC_X86_REG_CS) + 0x1000, cpu.reg_read(UC_X86_REG_IP)))
                if problem:
                    raise SpecError(f"env={name} step {step}: {problem}")
                continue
            place, eq, value = step.partition("=")
            if not eq:
                raise SpecError(f"env={name}: cannot read step '{step}'")
            seg, off = checker.location(place)
            code = re.fullmatch(r"code\((.*)\)", value.strip())
            if code:
                cseg, coff = checker.entry_of(code.group(1).strip())
                data = struct.pack("<HH", coff, cseg)
            else:
                data = bytes.fromhex(value.strip())
            cpu.mem_write(16 * seg + off, data)
    finally:
        checker.bridging = False
    checker.base = checker.dos.patched(snapshot(cpu))
    if io.memory:
        io.memory.keep(checker.base)
    if io.files:
        io.files.keep()
