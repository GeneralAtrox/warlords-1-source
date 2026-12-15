"""Scalar types, guards, shared buffers and spec generators."""
import ctypes as ct
import re
import struct

from .native import UCLIB, checked

GUARD = 16
FILL = bytes([0xA7]) * GUARD
# C type -> (ctypes type, width of the original's result: AL, AX or DX:AX). DOS int is 16 bits.
TYPES = {"void": (None, 0), "char": (ct.c_int8, 8), "signed char": (ct.c_int8, 8), "int8_t": (ct.c_int8, 8),
         "unsigned char": (ct.c_uint8, 8), "uint8_t": (ct.c_uint8, 8), "short": (ct.c_int16, 16),
         "int16_t": (ct.c_int16, 16), "unsigned short": (ct.c_uint16, 16), "uint16_t": (ct.c_uint16, 16),
         "int": (ct.c_int, 16), "unsigned": (ct.c_uint, 16), "unsigned int": (ct.c_uint, 16),
         "long": (ct.c_long, 32), "int32_t": (ct.c_int32, 32), "unsigned long": (ct.c_ulong, 32),
         "uint32_t": (ct.c_uint32, 32), "uint64_t": (ct.c_uint64, 64)}


class SpecError(Exception):
    pass


def norm(value, kind):
    ctype, bits = kind
    value &= (1 << bits) - 1
    return value - (1 << bits) if ctype(-1).value < 0 and value >> (bits - 1) else value


def c_type(decl):
    decl = re.sub(r"\b(const|far)\b", "", decl).strip()
    if "*" in decl or "[" in decl:
        return ct.c_void_p, 32
    if re.search(r"\bW2[cD]Point\b", decl):
        from .borland.classic import Point
        return Point, 32
    words = decl.split()
    for n in (len(words), len(words) - 1):
        if " ".join(words[:n]) in TYPES:
            return TYPES[" ".join(words[:n])]
    raise SpecError(f"unsupported C type in '{decl}' (pass structs by pointer)")


def parse_prototype(text):
    m = re.fullmatch(r"\s*(.+?)\s*\b(\w+)\s*\((.*)\)\s*;?\s*", text)
    if not m:
        raise SpecError(f"cannot read prototype '{text}'")
    result, symbol, params = m.groups()
    if "*" in result:
        raise SpecError("pointer results are not supported")
    params = [p for p in params.split(",") if p.strip() not in ("", "void")]
    return symbol, c_type(result), [c_type(p)[0] for p in params]


def split(text, sep):
    return [part.strip() for part in (text or "").split(sep) if part.strip()]


class Ref:
    def __init__(self, block, offset=0):
        self.block, self.offset = block, offset

    def __add__(self, n):
        return Ref(self.block, self.offset + n)


class Block(Ref):
    """One buffer or global: original memory at seg:off and a C copy with the same bytes."""

    def __init__(self, name, seg, off, data, guard):
        super().__init__(self)
        self.name, self.seg, self.off, self.size, self.guard = name, seg, off, len(data), guard
        self.far = None  # The FarPointer whose buffer this is, if any.
        pad = FILL if guard else b""
        self.c = (ct.c_uint8 * (len(data) + 2 * len(pad))).from_buffer_copy(pad + bytes(data) + pad)
        self.start = 16 * seg + off - len(pad)

    def write(self, cpu):
        checked(UCLIB.uc_mem_write(cpu._uch, self.start, self.raw(2), len(self.c)))

    def raw(self, k):
        """The C buffer as Unicorn's uc_mem_read/uc_mem_write argument k expects it."""
        if getattr(self, "_raw", None) is None:
            self._raw = ct.cast(self.c, UCLIB.uc_mem_write.argtypes[k])
        return self._raw

    def read(self, cpu):
        """The C copy becomes the original's memory (after an original callee ran on it)."""
        checked(UCLIB.uc_mem_read(cpu._uch, self.start, self.raw(2), len(self.c)))

    def first_difference(self, cpu):
        dos, c = bytes(cpu.mem_read(self.start, len(self.c))), bytes(self.c)
        if dos == c:
            return None
        lead = GUARD if self.guard else 0
        for i, (a, b) in enumerate(zip(dos, c)):
            if a != b:
                where = f"{self.name}[{i - lead}]" if 0 <= i - lead < self.size else f"{self.name} guard {i - lead}"
                return f"{where} original 0x{a:02x} rebuilt 0x{b:02x}"
        return None


def transfer(cpu, blocks, to_cpu, plans={}):
    """Copy every block's C buffer into the original's memory (to_cpu) or back. A check whose rebuilt C calls
    original callees tens of thousands of times per case does this around each call, so the Unicorn calls are
    made straight on cached pointers: about 1 us a block instead of 7."""
    key = tuple(map(id, blocks))
    if key not in plans:
        plans.clear()  # One case's blocks at a time; the ids of a finished case's blocks may be reused.
        plans[key] = [(block, block.start, block.raw(2), len(block.c)) for block in blocks]
    call, uch = (UCLIB.uc_mem_write if to_cpu else UCLIB.uc_mem_read), cpu._uch
    for block, start, raw, size in plans[key]:
        checked(call(uch, start, raw, size))


def generate(text, rng, edge, install):
    """One generated value; a buffer may carry overlays: `bytes(N) +OFF:GEN +OFF:GEN`."""
    base, *layers = re.split(r"\s+\+(?=(?:0x)?[0-9a-fA-F]+:)", text.strip())
    value = generate_one(base, rng, edge, install)
    if layers and not isinstance(value, bytes):
        raise SpecError(f"overlays need a buffer in '{text}'")
    for layer in layers:
        off, _, gen = layer.partition(":")
        data, off = generate_one(gen, rng, edge, install), int(off, 0)
        if not isinstance(data, bytes) or off + len(data) > len(value):
            raise SpecError(f"overlay '{layer}' does not fit in '{base}'")
        value = value[:off] + data + value[off + len(data):]
    return value


def generate_one(text, rng, edge, install):
    m = re.fullmatch(r"(\w+)\((.*)\)", text.strip())
    if not m:
        raise SpecError(f"cannot read generator '{text}'")
    kind, body = m.groups()
    if kind == "int":
        lo, hi = (int(v, 0) for v in body.split(".."))
        return (lo, hi)[edge] if edge is not None else rng.randint(lo, hi)
    if kind == "pick":
        values = [int(v, 0) for v in body.split(",")]
        return values[edge * (len(values) - 1)] if edge is not None else rng.choice(values)
    if kind == "fixed":
        return bytes.fromhex(body)
    if kind == "noop" and not body.strip():
        from .borland.check_values import LAYOUT
        return struct.pack("<HH", 0, LAYOUT.noop)
    if kind == "file":
        if install is None:
            raise SpecError("file() needs --install")
        path, off, n = body.split(",")
        return (install / path.strip()).read_bytes()[int(off, 0):int(off, 0) + int(n, 0)]
    count, _, span = body.partition(",")
    lo, hi = (int(v, 0) for v in span.split("..")) if span else ((0, 255) if kind == "bytes" else (-32768, 32767))
    values = [rng.randint(lo, hi) for _ in range(int(count, 0))]
    if kind == "bytes":
        return bytes(v & 255 for v in values)
    if kind == "words":
        return b"".join(struct.pack("<H", v & 0xFFFF) for v in values)
    raise SpecError(f"unknown generator '{kind}'")
