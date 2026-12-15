"""Spec values for dos_check: C types, generated buffers and the blocks both sides share.

A Block is one buffer or global: original memory at seg:off and a C copy with the same bytes. A FarPointer is
a global that holds a far pointer (offset word, then segment word) to a buffer the checker allocates; the
syntax and the C convention are in the check_function.py docstring.
"""
import ctypes as ct
import struct

from ..config import ROOT
from ..values import (GUARD, TYPES, Block, Ref, SpecError, c_type, generate, norm,
                      parse_prototype, split, transfer)


class Layout:
    """Where the checker keeps its own memory: the stack segment, the return segment STOP, the scratch and NOOP
    segments, the made-up handle segment and the argument arena (linear bounds). Classic's image and overlays end
    below 80000h; Deluxe's analysis image, with every overlay placed, runs to about B1000h, so a Deluxe check moves
    them above it (check_editions.py) and has a smaller arena. Modules read LAYOUT's fields when they run."""

    def __init__(self, stack, stop, scratch, hseg, noop, arena, arena_end, frame=None):
        self.stack, self.stop, self.scratch, self.hseg, self.noop = stack, stop, scratch, hseg, noop
        self.arena, self.arena_end, self.frame = arena, arena_end, frame

    def use(self, other):
        self.__dict__.update(other.__dict__)


CLASSIC_LAYOUT = Layout(0x8000, 0x9000, 0x9c00, 0x9e00, 0x9f00, 0xA0000, 0xF0000)
DELUXE_LAYOUT = Layout(0xB200, 0xC200, 0xC300, 0xC400, 0xC4F0, 0xC5000, 0xF0000, frame=0xF0000)  # EMS page frame.
LAYOUT = Layout(**CLASSIC_LAYOUT.__dict__)  # The layout of the edition being checked (Checker sets it).


class FarPointer:
    """A 4-byte global (slot) holding offset:segment of a guarded buffer (target) in the argument arena.

    The C side sees the buffer through ptr(name+N), or the pointer itself through cell(name): a C pointer
    variable that starts at the buffer. After the call the cell is turned back into offset:segment in the
    slot's C copy, so the slot is compared with the original's like any other global."""

    def __init__(self, name, place, data, arena):
        self.target = Block(name, arena >> 4, GUARD, data, True)
        self.target.far = self
        self.slot = Block(name + " pointer", *place, struct.pack("<HH", GUARD, arena >> 4), False)
        self.base = ct.addressof(self.target.c) + GUARD
        self.cell = ct.c_void_p(self.base)

    def sync(self, resolve=None):
        """Store the C cell in the slot's C copy. A pointer outside the buffer may point into another block the
        checker knows (resolve gives its segment and offset); anything else is a problem."""
        value = self.cell.value or 0
        if value == 0:
            self.slot.c[:] = bytes(4)
            return None
        delta = value - self.base
        place = (self.target.seg, GUARD + delta) if -GUARD <= delta <= self.target.size + GUARD else None
        place = place or (resolve(value) if resolve else None)
        if place is None:
            return f"rebuilt {self.slot.name} moved {delta:+d} bytes, outside {self.target.name}"
        self.slot.c[:] = struct.pack("<HH", place[1] & 0xffff, place[0])
        return None

    def back(self, lookup):
        """After an original callee ran on the blocks: the C cell follows the slot (lookup: seg, off -> C address)."""
        off, seg = struct.unpack("<HH", bytes(self.slot.c))
        address = None if (off, seg) == (0, 0) else lookup(seg, off)
        if address is None and (off, seg) != (0, 0):
            return f"original callee left {self.slot.name} at {seg:04x}:{off:04x}, outside every block"
        self.cell.value = address
        return None
