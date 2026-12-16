"""Ready environments for dos_check: original initialisation run before every case.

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
          win where both give one key, for the cases. The steps run with the environment's own int: and port:
          declarations only, so a spec's override (say int:21.40) never changes the start the steps build.
  notes   free text

After the steps the whole 1 MB of memory, the DOS memory arena (check_memory.py) and the files and open
handles (check_files.py) are kept; every case of both sides starts from them. Globals the function reads but
the spec does not vary are seeded `keep(N)`: the N bytes memory holds there before the case (the environment's,
else the load image's), with overlays as usual (`keep(26) +0x4:words(1,0..639)`). Nothing the steps do is
compared: they only build the start. A step that hits an undeclared interrupt or port read, or does not return,
makes the row uncheckable with the step named.

The start is built once per process and environment and kept on disk in .work/dos_check/envcache (keyed by the environment's
steps and tokens, the game folder and the checker's own sources), so later rows and runs reuse it instead of re-running
the steps; delete the folder to force a rebuild.
"""
import csv
import hashlib
import pickle
import re
import struct
from pathlib import Path

from ..config import EDITION, KIT
from .check_dos import STOP
from .check_values import ROOT, SpecError, split
from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP

ENVS = ROOT / "research" / ("check-envs-demo.tsv" if EDITION == "demo-1.02" else "check-envs.tsv")
STEP_LIMIT = 200_000_000
CACHE = ROOT / ".work/dos_check/envcache"
BUILT = {}  # cache key -> the start state, for this process


def rows():
    with ENVS.open(encoding="utf-8") as stream:
        return {r["name"]: r for r in csv.DictReader(stream, delimiter="\t") if not r["name"].startswith("#")}


def expand(name, table=None, seen=()):
    """(steps, setup tokens) of environment name, OTHER environments' first."""
    table = table if table is not None else rows()
    if name not in table:
        raise SpecError(f"env={name}: no row in research/{ENVS.name}")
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
    """The spec's setup tokens with its environment's joined in (the spec's win per key), the env name, its steps
    and its own setup tokens."""
    name = next((t.partition("=")[2] for t in spec_tokens if t.startswith("env=")), None)
    if not name:
        return spec_tokens, None, [], []
    steps, env_tokens = expand(name)
    keys = {t.partition("=")[0] for t in spec_tokens}
    merged, taken = [], set()
    for token in env_tokens:
        key = token.partition("=")[0]
        if key not in keys and key not in taken:
            merged.append(token)
            taken.add(key)
    return merged + spec_tokens, name, steps, env_tokens


def keep_bytes(checker, gen, place):
    """keep(N) in a global's generator becomes the bytes memory holds at the global's place before the case."""
    def fixed(m):
        seg, off = checker.location(place)
        start, n = 16 * seg + off, int(m.group(1), 0)
        base = checker.base if checker.base is not None else checker.dos.image
        return f"fixed({bytes(base[start:start + n]).ljust(n, bytes(1)).hex()})"
    return re.sub(r"\bkeep\(\s*((?:0x)?[0-9a-fA-F]+)\s*\)", fixed, gen)


def cache_key(checker, name, steps):
    """What the start depends on: the steps, the environment's declarations, the DOS models, the game folder and the
    checker's sources."""
    ports, services = checker.io.env_declared
    parts = [hashlib.sha256(checker.dos.image).hexdigest(), name, *steps, str(checker.install), repr(sorted((k, v.kind, v.body) for k, v in ports.items())),
             repr(sorted(((k, s.kind, s.log, s.data, sorted((n, v.kind, v.body) for n, v in s.outputs.items()))
                          for k, s in services.items()), key=repr)),
             repr(sorted((k, v) for k, v in checker.setup.items() if k in ("files", "dosmem", "dosblocks")))]
    digest = hashlib.sha256()
    for part in parts + [p.read_text(encoding="utf-8") for p in sorted(KIT.rglob("*.py"))]:
        digest.update(part.encode("utf-8") + b"\0")
    return digest.hexdigest()[:24]


def restore(checker, state):
    """Start from a kept environment: memory (with this checker's own trampolines), DOS arena, files, patches."""
    cpu, io = checker.dos.cpu, checker.io
    base = bytearray(state["base"])
    base[16 * STOP:16 * STOP + 0x1000] = cpu.mem_read(16 * STOP, 0x1000)
    checker.base = bytes(base)
    checker.dos.patches.update(state["patches"])
    cpu.mem_write(0, checker.base)
    if io.memory:
        io.memory.start, io.memory.base = state["memory"], checker.base
    if io.files:
        io.files.start = state["files"]
    io.reset()


def build(checker, name, steps):
    """checker.base becomes the memory every case starts from: the environment's steps run once on the checker's
    CPU, or a start kept from an earlier build (this process's, else .work/dos_check/envcache)."""
    key = cache_key(checker, name, steps)
    path = CACHE / f"{name}-{key}.pickle"
    state = BUILT.get(key)
    if state is None and path.exists():
        try:
            state = BUILT[key] = pickle.loads(path.read_bytes())
        except Exception:  # A damaged file: build again.
            state = None
    if state is None:
        state = BUILT[key] = run_steps(checker, name, steps)
        CACHE.mkdir(parents=True, exist_ok=True)
        temporary = path.with_suffix(".tmp")
        temporary.write_bytes(pickle.dumps(state, protocol=pickle.HIGHEST_PROTOCOL))
        temporary.replace(path)
    restore(checker, state)


def run_steps(checker, name, steps):
    """Run the environment's steps with its own declarations; the start state they leave."""
    from .check_hooks import snapshot
    cpu, io = checker.dos.cpu, checker.io
    io.ports, io.services = io.env_declared
    io.reset()
    if io.files:
        io.files.tries = None  # flip:NAME=N counts the cases' opens only.
    if io.memory:
        for block in io.memory.new_blocks(checker.dos.image):
            block.write(cpu)
    checker.bridging, checker.phase = True, f"env={name} step"
    try:
        for step in steps:
            io.log, io.polls, io.after_end = [], 0, 0
            m = re.fullmatch(r"([\w:]+)\((.*)\)", step)
            if m:
                words = [int(v, 0) for v in split(m.group(2), ",")]
                checker.foreign_int, checker.clock = None, 0
                done = checker.dos.run(checker.entry_of(m.group(1)), *words, instruction_limit=STEP_LIMIT,
                                       timeout=checker.watchdog.budget)
                problem = io.problem or (
                    f"INT {checker.foreign_int:02x}h AH={checker.foreign_ah:02x}h is not declared"
                    if checker.foreign_int is not None else None if done else io.stalled("instruction or time") or
                    "did not return (at %04x:%04x)" % (cpu.reg_read(UC_X86_REG_CS) + 0x1000, cpu.reg_read(UC_X86_REG_IP)))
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
        checker.bridging, checker.phase = False, "start"
        io.ports, io.services = io.case_declared
    base = checker.dos.patched(snapshot(cpu))
    memory = files = None
    if io.memory:
        io.memory.keep(base)
        memory = io.memory.start
    if io.files:
        io.files.keep()
        files = io.files.start
    return {"base": base, "patches": dict(checker.dos.patches), "memory": memory, "files": files}
