"""The Deluxe memory manager for dos_check.

Memory manager. Deluxe keeps big blocks (the pathfinder's frame, map and picture buffers) in EMS through the
3081 module of 2.2.6 (31c2 in 2.2, 31de in 2.2.3 and 2.2.4, 307b in the demo). A handle is a word, an index into
the manager's tables; locking maps the block's 16 KB logical pages into the 64 KB page frame and the game reads
the frame through the far pointer the manager keeps (ds:0xdce6 in 2.2.6), often through a copy it made once
(the pathfinder's at ds:0x8df8). There is no unlock: _xUnlockBlock is empty. The checker models it the way
check_hooks.MemoryModel models Classic's 1d28 manager; these entries return at once (RETF) and a code hook
does the work:
  - map(h)   (3081:0714, called by _xLockBlock and 136 places directly): h's pages appear at frame pages 0..n-1.
  - alloc    (029c/039b/049a/0599: 64, 16, 32 and 48 KB, no arguments, called through _xAllocBlock): a zeroed
             block of that size and a new handle, paired with the rebuilt C's w2c_blockAlloc calls as Classic's.
  - free(h)  (0698): released, as Classic's.
  - pair(a, b), top(a), bottom(b) (the three entries after map): two blocks at once, a from frame page 0 and b
             after a's pages; top and bottom return the far address of their first page.
  The frame is F000:0000 (linear F0000h-FFFFFh, above the argument arena: check_values.DELUXE_LAYOUT.frame);
  the manager's frame pointer holds F000:0000 from the start of each check, and a spec gives the game's own copies
  as fixed(000000f0). The original's writes to a mapped page are writes to its block: they go back to the block
  when another block takes the page, at the end of the original's run and after each original callee, and the
  block is compared like any global. The frame itself is not compared. With no handle global in the spec,
  mapping an unknown handle leaves the frame as it is (the loose block) and writes there are undeclared, as
  Classic's loose block at F000:0020; with one, it is a difference. Handles are 1, 2, 3, ... in the order
  made. Entries are found per release from the _xLockBlock and _xAllocBlock labels and their code bytes.
  Not modelled: the manager's start-up, its tables and statistics (they stop at INT 67h), allocation failure.

Drivers and ports. Without MIDPAK, DIGPAK or the modem/network driver loaded, the game finds their interrupt
vectors empty and does not call them; the wrappers that call without looking (_SendDataFrame, _MultiOften,
_PlaySequence ...) get "nothing": INT 64h and INT 66h answer AX=0. That and the safe port reads are
check_devices.py's, shared with Classic (whose checks get the same port answers and silent sound driver).
"""
import struct

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_DX

from . import check_hooks as hooks
from .check_values import LAYOUT, SpecError

PAGE, PAGES = 0x4000, 4
ALLOC_SITES = {0x0f: 0x4000, 0x20: 0x8000, 0x31: 0xc000, 0x42: 0x10000}  # Far calls in _xAllocBlock, by size.


def far_call(code, at):
    if code[at] != 0x9a:
        raise SpecError("the Deluxe memory manager's entries are not where _xLockBlock and _xAllocBlock call them")
    off, seg = struct.unpack_from("<HH", code, at + 1)
    return 16 * seg + off


def manager_entries(ck):
    """Linear entries of map, free, pair, top, bottom and the allocs (size -> entry), and the frame pointer."""
    from .check_editions import FUNCTIONS, rows  # check_editions imports this module.
    cpu, names = ck.dos.cpu, ck.names
    if "_xLockBlock" not in names or "_xAllocBlock" not in names:
        raise SpecError(f"no _xLockBlock or _xAllocBlock label for {ck.edition}")
    lock = 16 * names["_xLockBlock"][0] + names["_xLockBlock"][1]
    code = bytes(cpu.mem_read(lock - 14, 35))
    if code[14 + 12:14 + 14] != b"\x8b\x16" or code[14 + 16] != 0xa1:
        raise SpecError("_xLockBlock does not read the frame pointer as expected")
    entries = {"map": far_call(code, 14 + 6), "free": far_call(code, 6)}
    frame = 16 * ck.dos.ds + struct.unpack_from("<H", code, 14 + 17)[0]
    alloc = 16 * names["_xAllocBlock"][0] + names["_xAllocBlock"][1]
    code = bytes(cpu.mem_read(alloc, 0x4d))
    sizes = {far_call(code, at): size for at, size in ALLOC_SITES.items()}
    table = sorted((16 * (int(r["entry"][:4], 16) - 0x1000) + int(r["entry"][5:], 16), int(r["indexed_bytes"] or 0))
                   for r in rows(FUNCTIONS) if r["edition"] == ck.edition)
    after = [t for t in table if t[0] > entries["map"]][:3]
    if len(after) < 3 or after[0][1] != 95 or after[1][1] != after[2][1]:
        raise SpecError(f"no pair, top and bottom entries after the {ck.edition} EMS map entry")
    entries.update(pair=after[0][0], top=after[1][0], bottom=after[2][0])
    return entries, sizes, frame


class DeluxeMemory(hooks.MemoryModel):
    def __init__(self, checker):
        cpu = self.cpu = checker.dos.cpu
        self.entries, sizes, frame = manager_entries(checker)
        handlers = {"map": self.on_map, "free": self.on_free, "pair": self.on_pair, "top": self.on_top,
                    "bottom": self.on_bottom}
        for at, size in sizes.items():
            handlers[at] = (lambda size: lambda cpu, *_: self.on_alloc(cpu, size))(size)
        for key, handler in handlers.items():
            at = self.entries[key] if isinstance(key, str) else key
            cpu.mem_write(at, b"\xcb")  # Return at once; the hook does the work.
            cpu.hook_add(UC_HOOK_CODE, handler, begin=at, end=at)
        checker.dos.reserved = [(frame, 4)]
        cpu.mem_write(frame, struct.pack("<HH", 0, LAYOUT.frame >> 4))
        self.c_hooks(checker)
        self.reset()

    def reset(self):
        super().reset()
        self.pages, self.split = [None] * PAGES, 0
        self.cpu.mem_write(LAYOUT.frame, bytes(PAGES * PAGE))  # Each case starts from the same frame.

    def add(self, block):
        block.handle = (1 + len(self.handles), 0)
        self.handles[block.handle] = block
        return block.handle

    def pack(self, value):
        return struct.pack("<H", value[0])

    def unpack(self, data):
        return (struct.unpack("<H", data)[0], 0)

    def block(self, cpu, value, what):
        """The handle's block, None for an unknown handle without handle globals; fails otherwise."""
        block = self.handles.get((value, 0))
        if block is None and self.strict:
            self.fail(cpu, f"original {what} handle {value:04x}, not a handle global in the spec")
        return block

    def show(self, cpu, block, first):
        count = (block.size + PAGE - 1) // PAGE
        if first + count > PAGES:
            return self.fail(cpu, f"{block.name} ({block.size} bytes) does not fit the page frame from page {first}")
        data = 16 * block.seg + block.off
        for i in range(count):
            self.leave(cpu, first + i)
            self.pages[first + i] = (block, i)
            size = min(PAGE, block.size - i * PAGE)
            cpu.mem_write(LAYOUT.frame + (first + i) * PAGE, bytes(cpu.mem_read(data + i * PAGE, size)))

    def leave(self, cpu, page):
        """Page `page` goes back to its block (it stays mapped)."""
        if self.pages[page] is not None:
            block, i = self.pages[page]
            size = min(PAGE, block.size - i * PAGE)
            cpu.mem_write(16 * block.seg + block.off + i * PAGE, bytes(cpu.mem_read(LAYOUT.frame + page * PAGE, size)))

    def settle(self, cpu):
        for page in range(PAGES):
            self.leave(cpu, page)

    def enter(self, cpu):
        """The mapped pages show their blocks again (after the C side wrote the blocks)."""
        for page, held in enumerate(self.pages):
            if held is not None:
                block, i = held
                size = min(PAGE, block.size - i * PAGE)
                cpu.mem_write(LAYOUT.frame + page * PAGE, bytes(cpu.mem_read(16 * block.seg + block.off + i * PAGE, size)))

    def restart(self):
        self.pages, self.split = [None] * PAGES, 0

    def mapped_at(self, address):
        page = (address - LAYOUT.frame) // PAGE
        return 0 <= page < PAGES and self.pages[page] is not None

    def on_map(self, cpu, *_):
        value = hooks.arguments(cpu, 1)[0]
        cpu.reg_write(UC_X86_REG_AX, 1)
        if value:
            block = self.block(cpu, value, "maps")
            if block is not None:
                self.show(cpu, block, 0)
            elif not self.strict:
                self.settle(cpu)
                self.pages = [None] * PAGES

    def on_pair(self, cpu, *_):
        first = self.block(cpu, hooks.arguments(cpu, 2)[0], "pairs")
        if first is not None:
            self.split = (first.size + PAGE - 1) // PAGE
        cpu.reg_write(UC_X86_REG_AX, 1)

    def on_top(self, cpu, *_):
        self.at_page(cpu, 0)

    def on_bottom(self, cpu, *_):
        self.at_page(cpu, self.split)

    def at_page(self, cpu, page):
        block = self.block(cpu, hooks.arguments(cpu, 1)[0], "maps")
        if block is not None:
            self.show(cpu, block, page)
        hooks.answer(cpu, page * PAGE, LAYOUT.frame >> 4)

    def on_alloc(self, cpu, size):
        super().on_alloc(cpu, size=size)
        cpu.reg_write(UC_X86_REG_DX, 0)

    def on_free(self, cpu, *_):
        block = self.handles.get((hooks.arguments(cpu, 1)[0], 0))
        if block is None:
            return self.fail(cpu, "original releases a handle it was not given")
        self.freed[self.phase].add(block.name)
        cpu.reg_write(UC_X86_REG_AX, 1)
