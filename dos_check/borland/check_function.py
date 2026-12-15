"""The original is found through research/functions.tsv (edition, entry, compiled_name), or through the
`entries` column of its spec. A function becomes checkable by one row in research/check-specs.tsv:

  name       the C name, e.g. w2c_rand (NAME on the command line may omit the w2c_ prefix)
  prototype  the C prototype; it gives the C argument and return types
  inputs     `;`-separated generated values:  x=int(LO..HI)  x=pick(A,B,..)
             buffers: b=bytes(N[,LO..HI])  b=words(N[,LO..HI])  b=fixed(HEXBYTES)  b=file(PATH,OFF,N)
             (file() reads from the --install folder)
  globals    `;`-separated original memory blocks, seeded like buffers and compared after the call:
             g@LOCATION=GENERATOR.  LOCATION is ds:0xOFF (data segment), abs:SSSS:0xOFF (Ghidra
             segment), ref:FUNC+0xN (the data-segment word operand at that code byte), or
             segref:FUNC+0xN:0xOFF (segment taken from the code). Prefix EDITION= and join with | for
             edition-specific places: 1.02=ds:0x10|1.11=ds:0x12
             g@LOCATION=farptr(GENERATOR): the global is a far pointer (offset word, then segment word).
             The checker puts a guarded buffer from GENERATOR in its argument arena, stores its
             offset:segment at LOCATION, and compares both the buffer and the pointer afterwards.
             Any buffer may take overlays seeded separately: bytes(0xa560,0..8) +0xbc:words(16,-1..1)
             g@LOCATION=handle(GENERATOR): the global holds a memory handle to a block from GENERATOR;
             handle() holds 0. The 1d28 memory manager is modelled (check_hooks.py): mem_lock returns the
             block, C takes ptr(g) for the block or cell(g) for the pointer that stands for the handle.
             Deluxe's EMS manager likewise (check_deluxe.py): a word handle, mapped into the F000:0000 frame.
             g@LOCATION=noop(): a far pointer to the checker's NOOP routine (check_machine.py).
  dos_args   comma-separated words pushed for the original (cdecl, first argument lowest):
             a plain value is one word, far(b) or far(b+N) pushes offset then segment, long(v) two words.
             Blank: inputs in order (integers as words, buffers as far pointers).
  c_args     comma-separated C arguments: values, ptr(b+N) for a pointer, pt(x,y) for a W2cPoint.
             Blank: inputs in order (buffers as pointers). Globals reach C only through ptr(g).
             A far-pointer global g: ptr(g+N) points into the buffer it points at, cell(g) points at a
             C pointer variable that holds the buffer's address (far(g+N) works in dos_args too).
             devices: scr=vga(), in=events(M,K), clk=clock(), snd=sound(), passed to C as pointers to the
             fe_devices.h blocks and compared after the call (check_devices.py)
  setup      optional: fpu (route the x87 emulator interrupts), limit=N (instructions per call). The emulator's
             code patches, overlays (INT 3Fh) and the DOS and BIOS services original callees may use are
             handled by check_machine.py and check_dos.py; their docstrings say what is modelled.
             draws or draws=NAME+NAME: the function is expected to draw (into the vga device, or the named
             devices or buffers); when the original changes none of them in any case the verdict is "no drawing
             seen", never a match. waits=N: input reads past the script before "waits for input" (100).
             stop=SSSS:OOOO+...: places that end a case (check_stops.py). fixture: run the game's start-up steps
             once and start every case from them; a global's fixture(N) is the N bytes they left there.
  entries    optional: 1.02=SSSS:OOOO 1.02a=... when research/functions.tsv has no compiled_name yet
  notes      free text
  originals  optional: `;`-separated callees that run as the ORIGINAL code, `PROTOTYPE @ PLACE`, PLACE a label
             or 1.02=SSSS:OOOO|1.11=... The C calls them with W2C_CALL (block_hooks.h); the checker runs the
             original on the same blocks (check_hooks.py says how memory outside the blocks is compared).

The C function gets each global as a pointer to a block with the original byte layout. Every buffer and
global is compared byte for byte after the call (buffers with guard bytes on both sides), and so is the
return value (AL, AX or DX:AX by the C return type). A write by the original outside the stack and the
declared blocks is reported as a difference, since the spec must then list that global.

Far-pointer globals follow the same rule: rebuilt C takes what the original reaches through the pointer.
A function that only reads or writes through it takes the data pointer, `const uint8_t *workspace` with
ptr(g), the way every other global is passed. A function that reads, moves or stores the pointer itself
takes `uint8_t **workspace` with cell(g); after the call the C pointer is turned back into offset:segment
(same segment, offset moved by the same number of bytes) and compared with the original's 4 bytes. NULL is
0000:0000. A rebuilt pointer outside the buffer and its guards is a difference. Not supported: a pointer
to another segment the original loads itself, far pointers stored inside the pointed-to buffer (pointer to
pointer), huge-pointer normalisation (an offset carried into the segment) and buffers over 64 KB.
"""
import ctypes as ct
import random
from pathlib import Path

from . import check_devices as devices
from . import check_hooks as hooks
from . import check_stops as stops
from .check_values import (LAYOUT, GUARD, ROOT, Block, FarPointer, Ref, SpecError, generate, norm,
                          parse_prototype, split, transfer)
from unicorn import UcError
from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_DX
from .classic import Point
from .check_machine import Machine
from . import check_editions as editions


class Checker:
    def __init__(self, spec, edition, research, install, library, c_symbol=None):
        self.spec, self.edition, self.install = spec, edition, install
        self.symbol, self.result, self.params = parse_prototype(spec["prototype"])
        self.symbol = c_symbol or self.symbol
        self.setup = dict((s.split("=") + [""])[:2] for s in split(spec.get("setup"), " "))
        editions.open_original(self, research)  # binary, folder, dos and the memory layout
        self.devices, self.stop = devices.Devices(self), None  # Before the machine: a vga device moves the arena.
        self.names = editions.label_entries(self)
        self.entry = entry = editions.find_entry(self)
        self.dos.entries["self"] = self.names["self"] = entry
        self.load_code(entry)
        editions.install_fpu(self)
        self.foreign_int, self.globals, self.stray = None, [], []
        self.bridging, self.callee_sp, self.bridge_problem, self.blocks = False, None, None, []
        self.call_sps, self.c_calls, self.active = [], 0, []
        self.limit = int(self.setup.get("limit", 2000000))
        self.machine = Machine(self)
        self.lib = ct.CDLL(str(Path(library).resolve()))
        self.function = getattr(self.lib, self.symbol)
        self.function.argtypes, self.function.restype = self.params, self.result[0]
        self.memory = editions.memory_model(self)
        self.memory.kept = {}
        self.callees = [hooks.Callee(self, text) for text in split(spec.get("originals"), ";")]
        self.devices.attach()
        self.stops = stops.Stops(self)
        stops.run_fixture(self, random.Random(0))

    def load_code(self, entry):
        editions.load_code(self, entry)

    def callee_entry(self, place):
        places = dict((p.split("=", 1) if "=" in p else ("", p)) for p in place.split("|"))
        text = places.get(self.edition, places.get(""))
        if text is None:
            raise SpecError(f"no {self.edition} place for an original callee in '{place}'")
        if ":" in text:
            seg, off = (int(v, 16) for v in text.split(":"))
            return seg - 0x1000, off
        if text.removeprefix("w2c_") not in self.names:
            raise SpecError(f"unknown original callee '{text}'")
        return self.names[text.removeprefix("w2c_")]

    def all_blocks(self):
        return self.blocks + self.memory.allocs

    def resolve(self, address):
        return hooks.resolve(self.all_blocks(), address)

    def lookup(self, seg, off):
        return hooks.lookup(self.all_blocks(), seg, off)

    def sync_to_dos(self):
        problem = next(filter(None, (far.sync(self.resolve) for far in self.far)), None)
        transfer(self.dos.cpu, self.all_blocks(), True)
        return problem

    def sync_from_dos(self):
        transfer(self.dos.cpu, self.all_blocks(), False)
        return next(filter(None, (far.back(self.lookup) for far in self.far)), None)

    def location(self, text):
        places = dict((p.split("=", 1) if "=" in p else ("", p)) for p in text.split("|"))
        if places.get(self.edition, places.get("")) is None:
            raise SpecError(f"no {self.edition} place in '{text}'")
        text = places.get(self.edition, places.get(""))
        kind, _, rest = text.partition(":")
        word = lambda at: int.from_bytes(self.dos.cpu.mem_read(at, 2), "little")
        def code(expr):
            name, _, n = expr.partition("+")
            if name not in self.names:
                raise SpecError(f"unknown function '{name}' in location")
            seg, off = self.names[name]
            return 16 * seg + off + (int(n, 0) if n else 0)
        if kind == "ds":
            return self.dos.ds, int(rest, 0)
        if kind == "abs":
            seg, off = rest.split(":")
            return int(seg, 16) - 0x1000, int(off, 0)
        if kind == "ref":
            return self.dos.ds, word(code(rest))
        if kind == "segref":
            expr, off = rest.rsplit(":", 1)
            return word(code(expr)), int(off, 0)
        raise SpecError(f"unknown location '{text}'")

    def make_case(self, rng, edge):
        values, blocks, self.globals, self.stray, arena = {}, [], [], [], LAYOUT.arena
        self.far, self.global_names = [], set()
        if self.fixture_image is not None:
            self.machine.restore(self.machine.carry(self.fixture_image))
        self.memory.reset()
        self.machine.reset()
        for item in split(self.spec.get("inputs"), ";"):
            name, _, gen = item.partition("=")
            if devices.is_device(gen):
                values[name.strip()] = self.devices.make(name.strip(), gen, rng)
                continue
            value = generate(gen, rng, edge, self.install)
            if isinstance(value, bytes):
                value = Block(name.strip(), arena >> 4, GUARD, value, True)
                arena += (len(value.c) + 15) & ~15
                blocks.append(value)
            values[name.strip()] = value
        for item in split(self.spec.get("globals"), ";"):
            head, _, gen = item.rpartition("=")  # Edition-specific places contain '=' too.
            name, _, place = head.partition("@")
            name, gen = name.strip(), gen.strip()
            self.global_names.add(name)
            if gen.startswith(("farptr(", "handle(")) and gen.endswith(")"):
                inner, where = gen[7:-1].strip(), self.location(place.strip())
                data = generate(inner, rng, None, self.install) if inner or gen[0] == "f" else None
                if gen[0] == "f":
                    far = FarPointer(name, where, data, arena)
                else:
                    far, self.memory.strict = hooks.HandleSlot(self.memory, name, where, data, arena), True
                arena += (len(far.target.c) + 15) & ~15
                if arena > LAYOUT.arena_end:
                    raise SpecError("argument buffers do not fit in the arena")
                self.far.append(far)
                self.globals.append(far.slot)
                blocks += [far.target] if data is not None else []
                values[name] = far.target
                continue
            where = self.location(place.strip())
            if gen.startswith("fixture(") and gen.endswith(")"):
                data = stops.fixture_bytes(self, *where, int(gen[8:-1], 0))
            else:
                data = generate(gen, rng, None, self.install)
            block = Block(name, *where, data, False)
            self.globals.append(block)
            values[name] = block
        self.memory.arena = arena
        return values, blocks + self.globals

    def arguments(self, values):
        def far(ref):
            return [ref.block.off + ref.offset, ref.block.seg]
        def long(v):
            return [v & 0xffff, (v >> 16) & 0xffff]
        def ptr(ref):
            lead = GUARD if ref.block.guard else 0
            return ct.c_void_p(ct.addressof(ref.block.c) + lead + ref.offset)
        def cell(ref):
            if ref.block.far is None:
                raise SpecError(f"cell({ref.block.name}): not a farptr global")
            return ct.c_void_p(ct.addressof(ref.block.far.cell))
        env = {"__builtins__": {}, "far": far, "long": long, "ptr": ptr, "cell": cell, "pt": Point,
               "dev": devices.Device.pointer, **values}
        inputs = [v for k, v in values.items() if k not in self.global_names]
        pushed = [v for v in inputs if not isinstance(v, devices.Device)]
        if self.spec.get("dos_args", "").strip():
            raw = eval("(" + self.spec["dos_args"] + ",)", env)
        else:
            raw = [far(v) if isinstance(v, Ref) else v for v in pushed]
        words = []
        for item in raw:
            words.extend(item if isinstance(item, list) else [item & 0xffff])
        if self.spec.get("c_args", "").strip():
            c_args = list(eval("(" + self.spec["c_args"] + ",)", env))
        else:
            c_args = [ptr(v) if isinstance(v, Ref) else v.pointer() if isinstance(v, devices.Device) else v
                      for v in inputs]
        if len(c_args) != len(self.params):
            raise SpecError(f"{len(c_args)} C arguments for {len(self.params)} parameters")
        return words, c_args

    def run_case(self, rng, edge, k):
        values, blocks = self.make_case(rng, edge)
        self.gates.fill(k, arena=self.memory.arena, buffers=blocks)
        words, c_args = self.arguments(values)
        shown = " ".join(f"{k}={v}" if not isinstance(v, Block) else f"{k}={bytes(v.c)[GUARD:GUARD + 12].hex()}"
                         for k, v in values.items() if k not in self.global_names)
        cpu, self.blocks = self.dos.cpu, blocks
        for block in blocks:
            block.write(cpu)
        self.devices.start()
        self.machine.fresh_registers()  # Nothing carries over from the previous case.
        before = hooks.snapshot(cpu) if self.callees else None
        context = cpu.context_save() if before else None
        self.foreign_int = self.callee_sp = self.bridge_problem = self.stop = None
        self.call_sps, self.c_calls, self.active = [], 0, []
        try:
            self.phase = "original"
            self.dos.run("self", *words, instruction_limit=self.limit)
        except (AssertionError, UcError) as error:
            self.foreign_int = self.machine.fault(error) or self.foreign_int
            return shown, self.stop or self.memory.problem or (
                f"original used {self.foreign_int}, not checkable" if self.foreign_int is not None
                else "original did not return (instruction limit or stack)")
        ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        self.memory.settle(cpu)  # Mapped EMS pages back to their blocks (Deluxe).
        if self.stray:
            at = self.stray[0] - 16 * self.dos.ds
            where = f"ds:0x{at:04x}" if 0 <= at < 0x10000 else f"linear 0x{self.stray[0]:05x}"
            return shown, f"original wrote undeclared memory at {where}; list it in globals"
        after = hooks.snapshot(cpu) if before else None
        self.drew = self.drew or self.drawn(values)
        self.sound_cases += bool(self.devices.made_sound())
        if before:  # The rebuilt side's original callees start from the same memory and code.
            self.machine.restore(self.machine.carry(before))
            cpu.context_restore(context)  # The same registers, x87 stack and control word too.
        self.phase = "rebuilt"
        self.memory.phase = "c"
        self.memory.restart()
        self.machine.reset()
        self.machine.watch(False)
        try:
            if self.progress:
                self.progress(self.case_index)
            self.gates.prime(self.gates.pattern)
            result = self.function(*c_args)
            if self.progress:
                self.progress(None)
        except OSError as error:
            return shown, f"rebuilt C crashed: {error}"
        finally:
            self.machine.watch(True)
        problem = self.stop or self.bridge_problem or self.memory.problem
        rebuilt = hooks.snapshot(cpu) if before else None
        if before:
            self.machine.restore(after)
        for far in self.far:
            problem = problem or far.sync(self.resolve)
        released, freed_problem = self.memory.finish()
        problem = problem or freed_problem
        if problem:
            return shown, problem
        if self.result[0] is not None:
            original = norm(ax | (dx << 16), self.result)
            rebuilt_result = norm(int(getattr(result, "value", result)), self.result)
            if original != rebuilt_result:
                return shown, f"original returns {original} rebuilt returns {rebuilt_result}"
        problem = self.devices.difference()
        if problem:
            return shown, problem
        for block in self.all_blocks():
            difference = None if block.name in released else block.first_difference(cpu)
            if difference:
                return shown, difference
        return shown, (hooks.memory_difference(after, rebuilt, self.all_blocks()) if before else None)

    def drawn(self, values):
        """Whether the original changed what setup `draws` names (the vga device by default) in this case."""
        if "draws" not in self.setup:
            return False
        names = [n for n in self.setup["draws"].split("+") if n] or [d.name for d in self.devices.all() if d.kind == "vga"]
        if not names or any(n not in values for n in names):
            raise SpecError("setup draws: name the devices or buffers drawn into (a vga() input by default)")
        targets = [values[n] for n in names]
        return any(v.changed() if isinstance(v, devices.Device) else
                   bytes(self.dos.cpu.mem_read(v.start, len(v.c))) != bytes(v.c) for v in targets)
