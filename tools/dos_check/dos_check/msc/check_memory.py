"""DOS memory (INT 21h AH 48h, 49h, 4Ah) and the run-time heap's start-up state for dos_check.

Declared by the spec's setup token `dosmem` (optionally `dosmem=PARAS`, the free paragraphs, at most 3B40h) and
`dosblocks=A+B+..` (blocks allocated before the call, in order; the first is at segment 54C1h, the next at
54C1h + A + 1, and so on, so a spec can seed globals with their segments).

The arena: the free paragraphs above DGROUP, 54C0h up to 9000h. Each block is preceded by one MCB paragraph,
first fit, as DOS allocates. 48h: AX = segment, or CF, AX = 8 and BX = the largest free block. 49h: CF and
AX = 9 when ES is not a block. 4Ah: grows into the free paragraphs after the block, or CF, AX = 8, BX = the
most it can have. The program block is the PSP's (FFF0h, 16 paragraphs below the image at load segment 0); it
ends at the top of the near heap (DGROUP F000h) and can grow to DGROUP FC00h, the near heap's ceiling.

Both sides start each case from the same arena; the log (check_io.py) compares each call's BX and ES, so equal
logs mean equal arenas. The arena's bytes and the near heap's are blocks, compared like globals, and an original
callee sees them; C reaches a segment's bytes with w1_dos_pointer (blocks/block_io.h). The near arena for
buffers then ends at F000h.

Start-up state: the Microsoft C run-time's heap globals as its start-up code leaves them, each a block: the
DGROUP DOS top (8BD6h), the segment table (8BDCh-8C2Dh; entry 0 is DGROUP with its top at the near heap's
start), the PSP (8C4Dh) and the near heap descriptor (8DD6h-8DEBh, still empty: the first malloc builds it).
So the original malloc (39e5:1d1c), free and their growth run as original code, both sides alike.
"""
import struct

from ..config import EDITION
from .check_dos import DS
from .check_values import Block, SpecError

ARENA, ARENA_END, PSP = DS + 0x1000, 0x9000, 0xFFF0
HEAP_LO, HEAP_HI = 0xF000, 0xFC00
# Demo startup stores top, table and PSP at 2fac:518e, 517d and 51a2.
# The table ends at 8102 (7052..7080), malloc loads its descriptor at 6e4f.
TOP, TABLE, OWNER, HEAP = ((0x80AC, 0x80B2, 0x8123, 0x82AC) if EDITION == "demo-1.02"
                           else (0x8BD6, 0x8BDC, 0x8C4D, 0x8DD6))
STARTUP = [(TOP, 2), (TABLE, 0x52), (OWNER, 2), (HEAP, 0x16)]


class DosMemory:
    def __init__(self, paras, preallocated):
        self.end = ARENA + paras
        if not 0 < paras <= ARENA_END - ARENA:
            raise SpecError(f"dosmem={paras:#x}: at most {ARENA_END - ARENA:#x} paragraphs")
        self.preallocated, self.start, self.base = preallocated, None, None
        self.reset()

    def keep(self, base):
        """After an environment ran (check_env.py): its arena and memory are every case's start."""
        self.start, self.base = (dict(self.blocks), self.program), base

    def reset(self):
        if self.start:
            self.blocks, self.program = dict(self.start[0]), self.start[1]
            return
        self.blocks, self.program = {}, (DS + HEAP_LO // 16 - PSP) & 0xFFFF
        for size in self.preallocated:
            if not self.allocate(size)[0]:
                raise SpecError(f"dosblocks: {size:#x} paragraphs do not fit")

    def gaps(self):
        """(MCB segment, paragraphs after the MCB) of each free gap, in address order."""
        at = ARENA
        for seg in sorted(self.blocks):
            if seg - 1 > at:
                yield at, seg - 1 - at - 1
            at = seg + self.blocks[seg]
        if self.end > at:
            yield at, self.end - at - 1

    def allocate(self, size):
        largest = 0
        for mcb, free in self.gaps():
            if free >= size:
                self.blocks[mcb + 1] = size
                return mcb + 1, 0
            largest = max(largest, free)
        return 0, largest

    def limit(self, seg):
        """The most paragraphs block seg can hold: up to the next block's MCB or the arena's end."""
        if seg == PSP:
            return (DS + HEAP_HI // 16 - PSP) & 0xFFFF
        later = [s - 1 for s in self.blocks if s > seg]
        return min(later + [self.end]) - seg

    def service(self, side, ah):
        """Answer 48h, 49h or 4Ah on one side (check_io.Side)."""
        bx, es = side.get("bx"), side.get("es")
        error, largest = 0, None
        if ah == 0x48:
            seg, largest = self.allocate(bx)
            if seg:
                side.set("ax", seg)
            else:
                error = 8
        elif es == PSP and self.program is not None:
            if ah == 0x49:
                self.program = None
            elif bx <= self.limit(PSP):
                self.program = bx
            else:
                error, largest = 8, self.limit(PSP)
        elif es not in self.blocks:
            error = 9
        elif ah == 0x49:
            del self.blocks[es]
        elif bx <= self.limit(es):
            self.blocks[es] = bx
        else:
            error, largest = 8, self.limit(es)
        if error:
            side.set("ax", error)
            if largest is not None:
                side.set("bx", largest)
        side.set("cf", int(bool(error)))

    def new_blocks(self, image, fill=bytes):
        """This case's blocks: the arena, the near heap and the run-time's start-up heap globals (as the
        environment left them when there is one)."""
        def kept(start, n):
            return self.base[start:start + n] if self.base else fill(n)
        blocks = [Block("dos memory", ARENA, 0, kept(16 * ARENA, 16 * (self.end - ARENA)), False),
                  Block("near heap", DS, HEAP_LO, kept(16 * DS + HEAP_LO, HEAP_HI - HEAP_LO), False)]
        for off, size in STARTUP:
            data = bytearray(image[16 * DS + off:16 * DS + off + size])
            if self.base:
                data = self.base[16 * DS + off:16 * DS + off + size]
            elif off == TOP:
                data[0:2] = struct.pack("<H", HEAP_LO)
            elif off == TABLE:
                data[0:4] = struct.pack("<HH", HEAP_LO, DS)
            elif off == OWNER:
                data[0:2] = struct.pack("<H", PSP)
            blocks.append(Block(f"run-time heap ds:{off:#06x}", DS, off, bytes(data), False))
        return blocks


def parse(setup):
    """The DosMemory a spec's setup tokens declare (dict token -> value), or None."""
    if "dosmem" not in setup:
        if "dosblocks" in setup:
            raise SpecError("dosblocks needs dosmem")
        return None
    paras = int(setup["dosmem"], 0) if setup["dosmem"] else ARENA_END - ARENA
    sizes = [int(v, 0) for v in setup.get("dosblocks", "").split("+") if v.strip()]
    return DosMemory(paras, sizes)
