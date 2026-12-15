"""Port I/O and interrupt models for dos_check. The C side is src/modern/warlords1/blocks/block_io.h.

Declared in the spec's setup column (space-separated tokens):
  port:0xPORT=VALUES   what IN from that port reads: a number (0x20), seq(A,B,..) (in turn, then again from the
                       start), or int(LO..HI) / pick(A,B,..) drawn afresh for each read. OUT needs no declaration.
  int:NN.AH=SERVICE    a stubbed interrupt service (NN and AH hex; NN.* is every AH of NN):
                       regs(R=VALUES,..)  sets output registers: ax bx cx dx si di es, al ah bl bh cl ch dl dh, and
                                          the flags cf and zf (0 or 1)
                       read(GEN)          DOS read (21h 3Fh): GEN's bytes, at most CX of them, go to DS:DX; AX = count
                       write              DOS write (21h 40h): AX = CX
                       files              DOS files (check_files.py; set by the setup token files for its services)
                       input              the scripted keyboard and mouse (check_input.py; set by setup input=..)
                       exit               the program ends (21h 4Ch, AL the code): the side's run stops there, as if
                                          it returned; an original callee such as the run-time's exit() may get there.
                                          The original's result is then not compared; the C returns after its exit.
                       each may add log=R+R..: the input registers the two sides must agree on (default: by service
                       in INPUTS, else ax bx cx dx; `name` is the ASCIIZ string and `data` the CX bytes at DS:DX).
                       R is ax bx cx dx si di ds es, an 8-bit half, cf or zf. log=reads logs only what the service
                       reads: for INT 33h AX and the registers of mouse function AX (READS_33), else as the default
Every OUT (port, value, width), IN (port, width), interrupt (number, AH, logged inputs) and call to an `originals`
callee (check_calls.py) goes in order into one log per side: the original's (its own code and its original callees) and the rebuilt side's (the C hooks and the
original callees it calls). The logs must be equal. Both sides read the same values: each port and service has its
own random stream, seeded once per case. An IN from an undeclared port or an undeclared service is not checkable.
While an environment's start-up steps run (check_env.py) only the environment's own port: and int: declarations hold;
the spec's own (an INT 21h override, input=) apply to the cases only.
"""
import ctypes as ct
import random
import re

from . import check_files
from . import check_hooks as hooks
from . import check_input
from .check_dos import DS

from unicorn import UC_HOOK_INSN
from unicorn.x86_const import (UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX,
                               UC_X86_REG_DI, UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_EFLAGS, UC_X86_REG_ES,
                               UC_X86_REG_SI)

from .check_values import SpecError, generate

REGS = {"ax": UC_X86_REG_AX, "bx": UC_X86_REG_BX, "cx": UC_X86_REG_CX, "dx": UC_X86_REG_DX, "si": UC_X86_REG_SI,
        "di": UC_X86_REG_DI, "ds": UC_X86_REG_DS, "es": UC_X86_REG_ES}
FLAGS = {"cf": 0x0001, "zf": 0x0040}
INPUTS = {(0x21, 0x0B): "", (0x21, 0x19): "", (0x21, 0x2A): "", (0x21, 0x2C): "", (0x21, 0x25): "al ds dx",
          (0x21, 0x35): "al", (0x21, 0x3C): "cx name", (0x21, 0x3D): "al name", (0x21, 0x3E): "bx",
          (0x21, 0x3F): "bx cx", (0x21, 0x40): "bx cx data", (0x21, 0x41): "name", (0x21, 0x42): "al bx cx dx",
          (0x21, 0x43): "al cx name", (0x21, 0x44): "al bx", (0x21, 0x48): "bx", (0x21, 0x49): "es",
          (0x21, 0x4A): "bx es", (0x21, 0x4C): "al", (0x21, 0x0E): "dl", (0x21, 0x3B): "name", (0x21, 0x47): "dl", (0x21, 0x57): "al bx", (0x16, None): "ah", (0x1A, None): "ah"}
# INT 33h: the registers each mouse driver function reads besides AX (functions not listed read only AX).
READS_33 = {4: "cx dx", 5: "bx", 6: "bx", 7: "cx dx", 8: "cx dx", 9: "bx cx dx es", 0xA: "bx cx dx",
            0xC: "cx dx es", 0xF: "cx dx", 0x10: "cx dx si di", 0x13: "dx", 0x14: "cx dx es", 0x16: "bx dx es",
            0x17: "bx dx es", 0x1A: "bx cx dx", 0x1C: "bx", 0x1D: "bx"}
LOGGABLE = set(REGS) | set(FLAGS) | {a + b for a in "abcd" for b in "lh"} | {"name", "data", "reads"}


class DosRegs(ct.Structure):
    """W1DosRegs in block_io.h."""
    _fields_ = [(n, ct.c_uint16) for n in ("ax", "bx", "cx", "dx", "si", "di", "ds", "es", "flags")] + [
        ("data", ct.c_void_p)]


def args(body):
    """Split a comma list at depth 0."""
    out, depth, at = [], 0, 0
    for i, ch in enumerate(body + ","):
        depth += (ch == "(") - (ch == ")")
        if ch == "," and depth == 0:
            out.append(body[at:i].strip())
            at = i + 1
    return [a for a in out if a]


class Values:
    """One stream of 16-bit values: a number, seq(..), int(LO..HI) or pick(..)."""

    def __init__(self, text):
        m = re.fullmatch(r"(\w+)\((.*)\)", text.strip())
        self.kind, self.body = (m.group(1), m.group(2)) if m else ("fixed", text.strip())
        if self.kind not in ("fixed", "seq", "int", "pick"):
            raise SpecError(f"unknown port or register value '{text}'")
        self.items = ([int(v, 0) for v in self.body.split("..")] if self.kind == "int" else
                      [int(v, 0) for v in self.body.split(",")])

    def next(self, stream):
        if self.kind == "fixed":
            return self.items[0]
        if self.kind == "seq":
            stream.at = getattr(stream, "at", -1) + 1
            return self.items[stream.at % len(self.items)]
        return stream.randint(*self.items) if self.kind == "int" else stream.choice(self.items)


class Service:
    def __init__(self, key, text):
        m = re.fullmatch(r"(\w+)(?:\((.*)\))?", text.strip())
        if not m or m.group(1) not in ("regs", "read", "write", "dosmem", "exit", "files", "input"):
            raise SpecError(f"unknown interrupt service '{text}' (regs(..), read(..) or write)")
        self.kind, self.outputs, self.data = m.group(1), {}, None
        number, ah = key
        self.log = INPUTS.get(key, INPUTS.get((number, None), "ax bx cx dx")).split()
        for item in args(m.group(2) or ""):
            name, _, value = item.partition("=")
            if name == "log":
                self.log = [r.strip().lower() for r in value.split("+") if r.strip()]
                unknown = [r for r in self.log if r not in LOGGABLE]
                if unknown:
                    raise SpecError(f"cannot log '{unknown[0]}' in '{text}' (registers: {' '.join(sorted(LOGGABLE))})")
            elif self.kind == "read" and not value:
                self.data = name
            elif name in REGS or name in FLAGS or re.fullmatch(r"[abcd][lh]", name):
                self.outputs[name] = Values(value)
            else:
                raise SpecError(f"unknown register '{name}' in '{text}'")


class Side:
    """Register and memory access for one interrupt: the original CPU's, or the C struct's."""

    def __init__(self, cpu=None, regs=None):
        self.cpu, self.regs = cpu, regs

    def get(self, name):
        if name in FLAGS:
            flags = self.cpu.reg_read(UC_X86_REG_EFLAGS) if self.cpu else self.regs.flags
            return int(bool(flags & FLAGS[name]))
        if name in REGS:
            return self.cpu.reg_read(REGS[name]) if self.cpu else getattr(self.regs, name)
        word = self.cpu.reg_read(REGS[name[0] + "x"]) if self.cpu else getattr(self.regs, name[0] + "x")
        return (word >> 8) & 0xFF if name[1] == "h" else word & 0xFF

    def set(self, name, value):
        if name in FLAGS:
            flags = self.cpu.reg_read(UC_X86_REG_EFLAGS) if self.cpu else self.regs.flags
            flags = flags | FLAGS[name] if value else flags & ~FLAGS[name]
            self.cpu.reg_write(UC_X86_REG_EFLAGS, flags) if self.cpu else setattr(self.regs, "flags", flags & 0xFFFF)
            return
        if name not in REGS:
            word = self.get(name[0] + "x")
            value = (word & 0x00FF) | (value & 0xFF) << 8 if name[1] == "h" else (word & 0xFF00) | (value & 0xFF)
            name = name[0] + "x"
        self.cpu.reg_write(REGS[name], value & 0xFFFF) if self.cpu else setattr(self.regs, name, value & 0xFFFF)

    def read(self, n):
        if self.cpu:
            return bytes(self.cpu.mem_read(16 * self.get("ds") + self.get("dx"), n))
        if not self.regs.data:
            raise SpecError("the C side passed no data pointer")
        return ct.string_at(self.regs.data, n)

    def write(self, data, at="dx"):
        """data to DS:DX (or DS:SI with at="si"); the C side's regs.data stands for either."""
        if self.cpu:
            self.cpu.mem_write(16 * self.get("ds") + self.get(at), data)
        elif not self.regs.data:
            raise SpecError("the C side passed no data pointer")
        else:
            ct.memmove(self.regs.data, data, len(data))

    def string(self):
        if self.cpu:
            return self.read(128).split(b"\0")[0].decode("latin-1")
        if not self.regs.data:
            raise SpecError("the C side passed no data pointer")
        return ct.string_at(self.regs.data).decode("latin-1")


class IoModel:
    """The ports and services one spec declares, the log of the side running now, and the first problem."""

    def __init__(self, checker, setup_tokens, memory=None, files=None, polls=check_input.POLLS, env_tokens=None,
                 own=()):
        self.checker, self.seed, self.memory, self.files, self.allowed = checker, 0, memory, files, polls
        script = next((t.partition("=")[2] for t in setup_tokens if t.startswith("input=")), None)
        self.script = None if script is None else check_input.Script(script)
        own_keys = set()
        for token in own:
            number, _, ah = token.partition("=")[0][4:].partition(".")
            own_keys.add((int(number, 16), None if ah in ("", "*") else int(ah, 16)))
        self.ports, self.services = self.declare(setup_tokens, own_keys)
        self.case_declared = (self.ports, self.services)
        self.env_declared = None if env_tokens is None else self.declare(env_tokens, set())
        self.declared = bool(self.ports or self.services or self.script)
        self.reset()
        cpu = checker.dos.cpu
        cpu.hook_add(UC_HOOK_INSN, self.original_in, None, 1, 0, UC_X86_INS_IN)
        self.raw_out = None
        add = getattr(cpu, "_Uc__do_hook_add", None)  # A raw callback: OUT loops (plane selects) are hot.
        if add:
            out_t = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_uint32, ct.c_int, ct.c_uint32, ct.c_void_p)
            self.raw_out = out_t(lambda _, port, size, value, __: self.log.append(
                ("out", port, value & ((1 << 8 * size) - 1), size)))
            add(UC_HOOK_INSN, self.raw_out, 1, 0, ct.c_int(UC_X86_INS_OUT))
        else:
            cpu.hook_add(UC_HOOK_INSN, self.original_out, None, 1, 0, UC_X86_INS_OUT)
        self.c_hooks = None
        try:
            setter = checker.lib.w1c_io_hooks
        except AttributeError:
            return  # A library built before block_io.c: the C side has no I/O.
        out_t = ct.CFUNCTYPE(None, ct.c_uint16, ct.c_uint16, ct.c_int16)
        in_t = ct.CFUNCTYPE(ct.c_uint16, ct.c_uint16, ct.c_int16)
        int_t = ct.CFUNCTYPE(None, ct.c_uint8, ct.POINTER(DosRegs))
        self.c_hooks = (out_t(self.c_out), in_t(self.c_in), int_t(self.c_interrupt))
        setter.argtypes, setter.restype = [out_t, in_t, int_t], None
        setter(*self.c_hooks)
        pointer_t = ct.CFUNCTYPE(ct.c_size_t, ct.c_uint16, ct.c_uint16)
        self.c_pointer = pointer_t(self.c_dos_pointer)
        if hasattr(checker.lib, "w1c_pointer_hook"):
            checker.lib.w1c_pointer_hook.argtypes, checker.lib.w1c_pointer_hook.restype = [pointer_t], None
            checker.lib.w1c_pointer_hook(self.c_pointer)

    def declare(self, tokens, own_keys):
        """(ports, services) from setup tokens; the input script takes INT 16h, 33h and the console reads, except
        services the spec's own setup declares."""
        ports, services = {}, {}
        for ah in (0x48, 0x49, 0x4A) if self.memory else ():  # DOS memory: check_memory.py.
            services[(0x21, ah)] = Service((0x21, ah), "dosmem")
        for ah in check_files.SERVICES if self.files else ():  # DOS files: check_files.py.
            services[(0x21, ah)] = Service((0x21, ah), "files")
        for token in tokens:
            head, _, value = token.partition("=")
            kind, _, what = head.partition(":")
            if kind == "port":
                ports[int(what, 0)] = Values(value)
            elif kind == "int":
                number, _, ah = what.partition(".")
                key = (int(number, 16), None if ah in ("", "*") else int(ah, 16))
                services[key] = Service(key, value)
        if self.script and any(t.startswith("input=") for t in tokens):
            for number in (0x16, 0x33):
                for key in [k for k in services if k[0] == number and k not in own_keys]:
                    del services[key]
            for key, log in [((0x16, None), "ah"), ((0x33, None), "reads")] + [
                    ((0x21, ah), {0x06: "dl", 0x0C: "al"}.get(ah, "ah")) for ah in check_input.CONSOLE]:
                if key not in own_keys and (key[1] is None or (key[0], None) not in own_keys):
                    services[key] = Service(key, f"input(log={log})")
        return ports, services

    def c_dos_pointer(self, seg, off):
        """w1_dos_pointer: the C address of seg:off (segment 0 is DGROUP) inside a block, else a problem."""
        address = hooks.lookup(self.checker.blocks, seg or DS, off)
        if address is None:  # Point the C at a spare page so the problem is reported, not a crash.
            self.fail(f"rebuilt side asked for {seg or DS:04x}:{off:04x}, outside every block")
            self.spare = getattr(self, "spare", None) or (ct.c_uint8 * 0x10000)()
            return ct.addressof(self.spare)
        return address

    def new_case(self, rng):
        if self.declared:
            self.seed = rng.randrange(1 << 32)
        if self.files:
            self.files.new_case(rng, self.checker.install)

    def reset(self):
        """Before each side runs: an empty log and the case's streams from their start."""
        self.log, self.problem, self.streams, self.exited = [], None, {}, False
        self.polls, self.after_end, self.last_poll, self.waiting = 0, 0, None, None
        if self.script:
            self.script.reset()
        if self.memory:
            self.memory.reset()
        if self.files:
            self.files.reset()

    def stream(self, key):
        if key not in self.streams:
            self.streams[key] = random.Random(f"{self.seed}:{key}")
        return self.streams[key]

    def fail(self, text):
        self.problem = self.problem or text

    def stalled(self, limit):
        """'waits for input at ..' when a side stopped at a limit (instruction or time) after polling, else None."""
        if self.polls < 20 or not self.last_poll:
            return None
        return f"waits for input at {self.last_poll[0]} ({self.last_poll[1]} poll, {self.polls} polls before the {limit} limit)"

    def wait(self, text):
        self.waiting = self.waiting or text
        self.fail(text)
        self.checker.waiting(text)

    def port_in(self, port, width):
        self.log.append(("in", port, width))
        if port not in self.ports:
            self.fail(f"IN from port 0x{port:x} is not declared (setup port:0x{port:x}=..)")
            return 0
        return self.ports[port].next(self.stream(("port", port))) & ((1 << 8 * width) - 1)

    def port_out(self, port, value, width):
        self.log.append(("out", port, value & ((1 << 8 * width) - 1), width))

    def original_in(self, cpu, port, size, data):
        value = self.port_in(port, size)
        if self.problem:
            cpu.emu_stop()
        return value

    def original_out(self, cpu, port, size, value, data):
        self.log.append(("out", port, value & ((1 << 8 * size) - 1), size))  # port_out, inline: OUT loops are hot.

    def c_out(self, port, value, width):
        self.log.append(("out", port, value & ((1 << 8 * width) - 1), width))

    def c_in(self, port, width):
        return self.port_in(port, width)

    def interrupt(self, side, number):
        """Answer one interrupt from the declared services; False when none is declared."""
        ah = side.get("ah")
        service = self.services.get((number, ah)) or self.services.get((number, None))
        if service is None:
            return False
        kind = check_input.poll_kind(number, side)
        scripted = service.kind == "input"
        ended = not scripted or self.script.ended()
        try:
            names = service.log
            if names == ["reads"]:
                names = (["ax"] + READS_33.get(side.get("ax"), "").split() if number == 0x33 else
                         INPUTS.get((number, ah), INPUTS.get((number, None), "ax bx cx dx")).split())
            logged = tuple((r, side.string() if r == "name" else side.read(side.get("cx")).hex() if r == "data"
                            else side.get(r)) for r in names)
            self.log.append(("int", number, ah, logged))
            if service.kind == "read":
                data = service.data and generate(service.data, self.stream(("data", number, ah)), None,
                                                   self.checker.install)
                data = (data or b"")[:side.get("cx")]
                side.write(data)
                side.set("ax", len(data))
            elif service.kind == "write":
                side.set("ax", side.get("cx"))
            elif service.kind == "exit":
                self.exited = True
            elif service.kind == "dosmem":
                self.memory.service(side, ah)
            elif service.kind == "files":
                self.files.service(side, ah)
            elif scripted and self.script.service(side, number, ah) == "read":
                self.wait(f"waits for input at {check_input.place(side)} ({kind} read, no key left in the script)")
            for name, values in service.outputs.items():
                side.set(name, values.next(self.stream(("int", number, ah, name))))
        except SpecError as error:
            self.fail(f"INT {number:02x}h AH={ah:02x}h: {error}")
        if kind:
            self.polls, self.after_end = self.polls + 1, self.after_end + ended
            self.last_poll = (check_input.place(side), kind)
            if self.after_end > self.allowed and not self.waiting:
                self.wait(f"waits for input at {self.last_poll[0]} ({kind} poll, {self.after_end} polls"
                          f"{' after the script ended' if self.script else ''})")
        return True

    def original_interrupt(self, cpu, number):
        return self.interrupt(Side(cpu=cpu), number)

    def c_interrupt(self, number, regs):
        if not self.interrupt(Side(regs=regs.contents), number):
            ah = regs.contents.ax >> 8
            self.fail(f"rebuilt side used INT {number:02x}h AH={ah:02x}h, not declared (setup int:{number:02x}.{ah:02x}=..)")

    def difference(self, original):
        """The first place where the original's log (given) and the rebuilt side's (self.log) part."""
        for k, (a, b) in enumerate(zip(original, self.log)):
            if a != b:
                return f"I/O event {k} differs: original {show(a)}, rebuilt side {show(b)}"
        if len(original) != len(self.log):
            longer, who = (original, "original") if len(original) > len(self.log) else (self.log, "rebuilt side")
            return (f"the original made {len(original)} I/O events, the rebuilt side {len(self.log)}; next on the "
                    f"{who}: {show(longer[min(len(original), len(self.log))])}")
        return None


def show(event):
    if event[0] == "call":
        shown = ", ".join("?" if v is None else f"{v:#x}" if isinstance(v, int) else f"[{v}]" for v in event[2])
        return f"call {event[1]}({shown})"
    if event[0] == "out":
        return f"OUT 0x{event[1]:x} <- 0x{event[2]:x} ({event[3]} bytes)"
    if event[0] == "in":
        return f"IN 0x{event[1]:x} ({event[2]} bytes)"
    inputs = " ".join(f"{r}={v:#x}" if isinstance(v, int) else f"{r}={v!r}" for r, v in event[3])
    return f"INT {event[1]:02x}h AH={event[2]:02x}h {inputs}".rstrip()
