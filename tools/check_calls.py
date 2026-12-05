"""Call logs, pinned code pointers and entry registers for tools/check_function.py.

Call log. Every call to an `originals` callee (check_hooks.py) goes into the side's I/O log (check_io.py) as it
starts, in order with the port and interrupt events, with ALL its arguments by the callee's prototype: integers
as words (a 32-bit one as one value), register-convention parameters as the registers, and pointers as the bytes
they point to at that moment (the pointee type's size, or [N]) when the pointee is const or lies in a declared
block; a non-const pointer to a caller's local is an output (its bytes before the call are stack junk in the
original): shown as ? and compared through what the C does with it afterwards; a null pointer is 0. A parameter named unused*
shows as ? and is not compared (the callee never reads it). The original's calls are seen where its code reaches
the callee's entry, the rebuilt side's where the C calls it; on both sides the calls listed callees make to each
other are seen too. So a callee called several times is compared call by call, not only by its last effect.
Several callees at one place (fixed-arity aliases of a formatter) log the parameters of the one with fewest.

Pinned pointers. A code(PLACE) seeded where an `originals` callee says `@ *g+N` holds the address of a trampoline
of its own (a far jump to PLACE at 9000:0010 + 8k), so calls through two pointers pinned to the same original are
told apart and each is logged with its own callee's prototype (e.g. an 8-word blit and an 11-word masked blit).

Entry registers, setup tokens for a function that takes inputs in registers or runs in its caller's frame:
  reg:R=EXPR  R (ax bx cx dx si di ds es bp, an 8-bit half, cf or zf) at entry to the original. EXPR is evaluated
              like a dos_args item: an input, a number, near(b+N)[0], far(b)[1], b.seg. The C takes the same
              values as explicit arguments in c_args.
  ret=R       the original's result is register or flag R (cf, cx, al, ..) instead of AL / AX / DX:AX.
  frame=NAME  the input buffer NAME is the caller's frame below BP (its locals, lowest address first), for a code
              fragment that ends with its caller's epilogue; BP points just above it (check_dos.run).
  near[=OFF]  the original is entered by a near call and ends with a near `ret` (a fragment of its segment that
              reads its caller's frame): the near return goes to OFF in the same segment, by default just after the
              first near call to it from its own segment in the research calls.tsv. BP points at the caller's saved
              BP, so dos_args are the caller's arguments (BP+6 on) and frame=NAME its locals.
"""
import ctypes as ct
import re
import struct

from check_dos import DS, STOP
from check_io import Side
from check_values import GUARD, Ref, SpecError, split
from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_BP, UC_X86_REG_DS, UC_X86_REG_SP, UC_X86_REG_SS

TRAMPOLINES = 0x10  # 9000:0010 onwards; 9000:0000 is the STOP the checker returns to.
ENTRY_REGS = {"ax", "bx", "cx", "dx", "si", "di", "ds", "es", "bp", "cf", "zf"} | {
    a + b for a in "abcd" for b in "lh"}


class CallLog:
    def __init__(self, checker):
        self.checker, self.trampolines = checker, {}
        cpu, first = checker.dos.cpu, {}
        for callee in checker.callees:
            linear = 16 * callee.entry[0] + callee.entry[1]
            if callee.pointer:
                name, _, n = callee.pointer.partition("+")
                key = (name.strip(), int(n or "0", 0))
                if key not in self.trampolines:
                    off = TRAMPOLINES + 8 * len(self.trampolines)
                    cpu.mem_write(16 * STOP + off, b"\xea" + struct.pack("<HH", callee.entry[1], callee.entry[0]))
                    self.trampolines[key] = (STOP, off)
                linear = 16 * STOP + self.trampolines[key][1]
            if linear not in first or len(callee.sizes) < len(first[linear].sizes):
                first[linear] = callee  # Aliases of one place: log the words every alias passes.
        for linear, callee in first.items():
            cpu.hook_add(UC_HOOK_CODE, lambda cpu, *_, c=callee: self.hit(cpu, c), begin=linear, end=linear)

    def hit(self, cpu, callee):
        side = Side(cpu=cpu)
        if callee.regs:
            per_param = [[side.get(r)] for r in callee.regs]
        else:
            widths = callee.widths()
            base = 16 * cpu.reg_read(UC_X86_REG_SS) + cpu.reg_read(UC_X86_REG_SP) + 4
            words = list(struct.unpack(f"<{sum(widths)}H", bytes(cpu.mem_read(base, 2 * sum(widths)))))
            chunks, at = {}, 0
            for i in (range(len(widths) - 1, -1, -1) if callee.pascal else range(len(widths))):
                chunks[i], at = words[at:at + widths[i]], at + widths[i]
            per_param = [chunks[i] for i in range(len(widths))]
        values = []
        for words, size, wide, far, unused, const in zip(per_param, callee.sizes, callee.wide, callee.far,
                                                         callee.unused, callee.const):
            if unused or size == 0:
                values.append(None)
            elif size is None:
                values.append(words[0] | words[1] << 16 if wide else words[0])
            elif not any(words):
                values.append(0)
            else:
                linear = 16 * (words[1] if far else cpu.reg_read(UC_X86_REG_DS)) + words[0]
                inside = any(b.start <= linear < b.start + len(b.c) for b in self.checker.blocks)
                values.append(bytes(cpu.mem_read(linear, size)).hex() if const or inside else None)
        if not self.checker.bridging:  # The original's call: the rebuilt side makes it at the same SP.
            self.checker.call_sps[len(self.checker.io.log)] = cpu.reg_read(UC_X86_REG_SP)
        self.checker.io.log.append(("call", callee.symbol, tuple(values)))

    def far_code(self, name, at, place):
        """The 4 bytes a code(PLACE) at byte `at` of global or input `name` seeds."""
        seg, off = self.trampolines.get((name, at)) or self.checker.entry_of(place)
        return struct.pack("<HH", off, seg).hex()


def pinned(checker, pointer):
    """The PLACE of code(PLACE) at byte N of global or input `name`, for an `originals` callee `@ *name+N`."""
    name, _, n = pointer.partition("+")
    for item in split(checker.spec.get("globals"), ";") + split(checker.spec.get("inputs"), ";"):
        head, _, gen = item.partition("=")
        if head.partition("@")[0].strip() == name.strip():
            for at, place in re.findall(r"(?:^|\+((?:0x)?[0-9a-fA-F]+):)code\(([^)]*)\)", gen.strip()):
                if int(at or "0", 0) == int(n or "0", 0):
                    return place.strip()
    raise SpecError(f"'*{pointer}': no code(PLACE) at that byte of a global or input {name}")


def codes(checker, gen, name):
    """code(PLACE), alone or as an overlay, becomes the far code pointer's 4 bytes (a trampoline when pinned)."""
    def far(m):
        return f"{m.group(1)}fixed({checker.calls.far_code(name, int(m.group(2) or '0', 0), m.group(3).strip())})"
    return re.sub(r"(^\s*|\+((?:0x)?[0-9a-fA-F]+):)code\(([^)]*)\)", far, gen)


def entry_registers(checker, env):
    """prepare(cpu) setting the setup's reg:R=EXPR registers, the frame bytes, and the result register."""
    values = {}
    for key, expr in checker.setup.items():
        if key.startswith("reg:"):
            reg = key[4:].lower()
            if reg not in ENTRY_REGS:
                raise SpecError(f"setup {key}: not an entry register ({' '.join(sorted(ENTRY_REGS))})")
            value = eval(expr, env)
            values[reg] = (value[0] if isinstance(value, list) else int(value)) & 0xFFFF
    name, frame = checker.setup.get("frame"), b""
    if name:
        block = env.get(name)
        if block is None or not hasattr(block, "c"):
            raise SpecError(f"frame={name}: not an input buffer")
        frame = bytes(block.c)[GUARD:GUARD + block.size]
        if len(frame) % 2:
            raise SpecError(f"frame={name}: give an even number of bytes")

    def prepare(cpu):
        for reg, value in values.items():
            cpu.reg_write(UC_X86_REG_BP, value) if reg == "bp" else Side(cpu=cpu).set(reg, value)
    return (prepare if values else None), frame


def near_return(checker, research):
    """The return offset of a near-call entry: setup near=OFF, else just after a near call from the same segment."""
    if checker.setup["near"]:
        return int(checker.setup["near"], 0)
    seg, off = checker.entry
    target = f"{seg + 0x1000:04x}:{off:04x}"
    with (research / "calls.tsv").open(encoding="utf-8") as stream:
        for line in stream:
            caller, site, callee = (line.split("	") + ["", ""])[:3]
            if callee.lower() == target and site[:4].lower() == target[:4]:
                at = int(site[5:], 16)
                if checker.dos.image[16 * seg + at] == 0xE8:  # call near rel16
                    return at + 3
    raise SpecError(f"near: no near call to {target} from its segment in calls.tsv; give near=OFF")


def arguments(checker, values):
    """(words for the original, C arguments, (prepare, frame)) from a case's values (check_function.py)."""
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
    inputs = [v for k, v in values.items() if k not in checker.global_names]
    if checker.spec.get("dos_args", "").strip():
        raw = eval("(" + checker.spec["dos_args"] + ",)", env)
    else:
        raw = [near(v) if isinstance(v, Ref) else v for v in inputs]
    words = []
    for item in raw:
        words.extend(item if isinstance(item, list) else [item & 0xFFFF])
    if checker.spec.get("c_args", "").strip():
        c_args = list(eval("(" + checker.spec["c_args"] + ",)", env))
    else:
        c_args = [ptr(v) if isinstance(v, Ref) else v for v in inputs]
    if len(c_args) != len(checker.params):
        raise SpecError(f"{len(c_args)} C arguments for {len(checker.params)} parameters")
    return words, c_args, entry_registers(checker, env)
