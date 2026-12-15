"""Spec values for dos_check: C types, generated buffers and the blocks both sides share.

A Block is one buffer or global: original memory at seg:off and a C copy with the same bytes. An Arena hands
out places for buffers: the near arena inside DGROUP first (a near pointer must reach it), the far arena when a
buffer does not fit. A FarPointer is a global that holds a far pointer (offset word, then segment word) to a
buffer the checker allocates; the syntax and the C convention are in the check_function.py docstring.
"""
import csv
from functools import cache
import ctypes as ct
import re
import struct
from ..config import ROOT
from ..values import (GUARD, TYPES, Block, Ref, SpecError, c_type, generate, norm,
                      parse_prototype, split, transfer)
from ..config import EDITION
from .check_dos import DS, FAR, FAR_END, NEAR, NEAR_END

FUNCTIONS, NAME_MAP = ROOT / "research/functions.tsv", ROOT / "src/modern/warlords1/name-map.tsv"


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


def ghidra(text):
    seg, off = (int(v, 16) for v in text.split(":"))
    return seg - 0x1000, off


@cache
def edition_names():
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
