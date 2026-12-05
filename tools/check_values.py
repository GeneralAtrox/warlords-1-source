"""Spec values for tools/check_function.py: C types, generated buffers and the blocks both sides share.

A Block is one buffer or global: original memory at seg:off and a C copy with the same bytes. An Arena hands
out places for buffers: the near arena inside DGROUP first (a near pointer must reach it), the far arena when a
buffer does not fit. A FarPointer is a global that holds a far pointer (offset word, then segment word) to a
buffer the checker allocates; the syntax and the C convention are in the check_function.py docstring.
"""
import csv
import ctypes as ct
import re
import struct
from pathlib import Path

from check_dos import DS, FAR, FAR_END, NEAR, NEAR_END

ROOT = Path(__file__).resolve().parents[1]
FUNCTIONS, NAME_MAP = ROOT / "research/functions.tsv", ROOT / "src/modern/warlords1/name-map.tsv"
EDITION = "retail-2.10"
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
        cpu.mem_write(self.start, bytes(self.c))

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


class Arena:
    """Places for guarded buffers: (seg, off) of the first data byte."""

    def __init__(self, far=FAR, near_end=NEAR_END):
        self.near, self.far, self.near_end = NEAR, far, near_end

    def place(self, size, near=True):
        need = (size + 2 * GUARD + 15) & ~15
        if near and self.near + need <= self.near_end:
            self.near += need
            return DS, self.near - need + GUARD
        if self.far + need > FAR_END:
            raise SpecError("argument buffers do not fit in the arena")
        self.far += need
        return (self.far - need) >> 4, GUARD

    def buffer(self, name, data, near=True):
        return Block(name, *self.place(len(data), near), data, True)


class FarPointer:
    """A 4-byte global (slot) holding offset:segment of a guarded buffer (target) in the far arena.

    The C side sees the buffer through ptr(name+N), or the pointer itself through cell(name): a C pointer
    variable that starts at the buffer. After the call the cell is turned back into offset:segment in the
    slot's C copy, so the slot is compared with the original's like any other global."""

    def __init__(self, name, place, data, arena):
        self.target = arena.buffer(name, data, near=False)
        self.target.far = self
        self.slot = Block(name + " pointer", *place, struct.pack("<HH", self.target.off, self.target.seg), False)
        self.base = ct.addressof(self.target.c) + GUARD
        self.cell = ct.c_void_p(self.base)

    def sync(self, resolve=None):
        """Store the C cell in the slot's C copy; a pointer outside the buffer may point into another block."""
        value = self.cell.value or 0
        if value == 0:
            self.slot.c[:] = bytes(4)
            return None
        delta = value - self.base
        place = (self.target.seg, GUARD + delta) if -GUARD <= delta <= self.target.size + GUARD else None
        place = place or (resolve(value) if resolve else None)
        if place is None:
            return f"rebuilt {self.slot.name} moved {delta:+d} bytes, outside {self.target.name}"
        self.slot.c[:] = struct.pack("<HH", place[1] & 0xFFFF, place[0])
        return None

    def back(self, lookup):
        """After an original callee ran on the blocks: the C cell follows the slot."""
        off, seg = struct.unpack("<HH", bytes(self.slot.c))
        address = None if (off, seg) == (0, 0) else lookup(seg, off)
        if address is None and (off, seg) != (0, 0):
            return f"original callee left {self.slot.name} at {seg:04x}:{off:04x}, outside every block"
        self.cell.value = address
        return None


class SegPointer:
    """A 2-byte global holding the segment of a buffer whose data starts at offset 0 of that segment (the game
    keeps the map and picture segments this way). C sees the buffer through ptr(name+N); cell() is refused."""

    def __init__(self, name, place, data, arena):
        seg, off = arena.place(len(data), near=False)
        self.target = Block(name, seg + off // 16, 0, data, True)
        self.target.far = None
        self.slot = Block(name + " segment", *place, struct.pack("<H", self.target.seg), False)

    def sync(self, resolve=None):
        return None

    def back(self, lookup):
        return None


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
