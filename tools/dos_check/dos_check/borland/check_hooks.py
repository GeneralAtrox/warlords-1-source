"""Memory handles and original callees for dos_check. The C side of both conventions is
src/modern/warlords2-classic/block_hooks.h; the spec syntax is in the check_function.py docstring.

MemoryModel answers the 1d28 memory-manager calls game code makes, in the original and in the rebuilt C:
  mem_alloc (1d28:011f in 1.02), its release (048e), mem_lock (069a; 075d for resident blocks), mem_unlock (07a9). Each
  edition's entries are found from mem_lock (classic.py) at the same distances, and their sizes are
  checked against research/functions.tsv. The five entries return at once (RETF); a code hook does the work:
  - A handle is a made-up far value HSEG:off naming one block in the argument arena. A spec global
    `h@PLACE=handle(GEN)` holds a handle to a block made from GEN; `handle()` holds 0 (none yet).
  - mem_lock returns the block's far address; the C side has the block itself (ptr(h), or cell(h) for the
    pointer variable that stands for the handle global). mem_unlock changes nothing on either side.
  - mem_alloc(size) makes a zeroed block and a new handle; the C side's w2c_blockAlloc calls are paired with
    the original's allocations in order and must ask for the same size. Allocated blocks are compared like
    globals. A release (048e / w2c_blockFree) must happen on both sides; a block released on both is not
    compared. Allocation failure is not modelled.
  - When the spec declares a handle global, locking or unlocking any other handle is a difference (the spec
    must list it). With none declared, mem_lock answers one shared block at abs:10000:0x20 (linear 0xf0020, the
    BIOS ROM area, which no code or overlay occupies; it was abs:8000:0x20 inside the overlays' segments until
    2026-12-05, where a callee's writes through it could overwrite overlay code).
  Deluxe's EMS manager is modelled the same way by check_deluxe.DeluxeMemory (a subclass): word handles, a
  page frame at F000:0000.
  Not modelled: the other 1d28 routines (resize, EMS, file swap, compaction), which game code outside the
  front end does not call.

Callee runs one original function for the rebuilt C through the hook W2C_CALLEE_HOOK defines (`SYMBOL_hook`).
  On each call the C blocks are written to the original's memory, the original callee runs in Unicorn with the
  C arguments (integers as words, a pointer into a block as its far address, any other pointer copied through
  a scratch area by its pointee type), and the blocks are read back into C. Memory outside the blocks starts
  from the same state on both sides (a 1 MB snapshot taken before the original run); the original's writes
  made inside an original callee need not be listed in globals, but every byte outside the stack and the
  blocks must end the same on both sides. The rebuilt side's k-th callee call runs at the stack position of the
  original's k-th call (made by the function itself, not nested in another callee), so a callee that reads stack
  it never wrote (uninitialised locals, an index out of its arrays) sees the same bytes on both sides; a call
  beyond the original's count runs at the default position. Inside an original callee (on either side) the DOS
  and BIOS services in check_dos.py are answered the same way on both sides; any other interrupt, and any made
  by the function itself, is not checkable.
"""
from functools import cache
import csv
import ctypes as ct
import re
import struct

from unicorn import UC_HOOK_CODE, UcError
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_DX, UC_X86_REG_IP,
                               UC_X86_REG_SP, UC_X86_REG_SS)

from .check_values import GUARD, LAYOUT, ROOT, TYPES, Block, SpecError, c_type, norm, parse_prototype
from .check_machine import run_far
from .classic import START

MEMORY, LOOSE = 1 << 20, 0xf000
MANAGER = {"alloc": (-0x57b, 181), "free": (-0x20c, 123), "unlock": (0x10f, 91), "fix": (0xc3, 27)}  # From mem_lock.


@cache
def manager_entries(edition, lock):
    sizes = {}
    with (ROOT / "research/functions.tsv").open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row["family"] == "warlords2-classic" and row["edition"] == edition:
                seg, off = (int(v, 16) for v in row["entry"].split(":"))
                sizes[16 * (seg - 0x1000) + off] = int(row["indexed_bytes"] or 0)
    if sizes.get(lock) != 193:
        raise SpecError(f"mem_lock of {edition} is not a 193-byte entry")
    entries = {name: lock + delta for name, (delta, size) in MANAGER.items()}
    for name, (delta, size) in MANAGER.items():
        if sizes.get(entries[name]) != size:
            raise SpecError(f"no {size}-byte memory-manager {name} entry in {edition}")
    return entries


def arguments(cpu, count):
    at = 16 * cpu.reg_read(UC_X86_REG_SS) + cpu.reg_read(UC_X86_REG_SP) + 4
    return struct.unpack(f"<{count}H", cpu.mem_read(at, 2 * count))


def answer(cpu, off, seg):
    cpu.reg_write(UC_X86_REG_AX, off)
    cpu.reg_write(UC_X86_REG_DX, seg)


class HandleSlot:
    """A 4-byte global holding a handle. Same interface as check_values.FarPointer: target, slot, cell."""

    def __init__(self, model, name, place, data, arena):
        if not model.entries:
            raise SpecError("handle() globals need a modelled memory manager")
        self.model = model
        self.target = Block(name, arena >> 4, GUARD, data or b"", True)
        self.target.far = self
        self.value = model.add(self.target) if data is not None else (0, 0)
        self.slot = Block(name + " handle", *place, model.pack(self.value), False)
        self.cell = ct.c_void_p(ct.addressof(self.target.c) + GUARD if data is not None else None)

    def sync(self, resolve=None):
        value = self.model.handle_of(self.cell.value)
        if value is None:
            return f"rebuilt {self.slot.name} holds a pointer that is not the start of a handle's block"
        self.slot.c[:] = self.model.pack(value)
        return None

    def back(self, lookup):
        value = self.model.unpack(bytes(self.slot.c))
        block = self.model.handles.get(value)
        if value != (0, 0) and block is None:
            return f"original callee left {self.slot.name} at an unknown handle"
        self.cell.value = ct.addressof(block.c) + GUARD if block else None
        return None


class MemoryModel:
    kept = {}  # Handles the start-up fixture made (check_stops.py); every case starts with them.

    def __init__(self, checker):
        dos, cpu = checker.dos, checker.dos.cpu
        self.entries = {}
        self.entries = manager_entries(checker.edition, dos.lock)
        if self.entries["unlock"] != dos.unlock:
            raise SpecError("mem_unlock is not where classic.py found it")
        for name in ("alloc", "free", "fix"):
            cpu.mem_write(self.entries[name], b"\xcb")  # Return at once; the hook below does the work.
        dos.lock_hook = self.on_lock
        for name, handler in (("alloc", self.on_alloc), ("free", self.on_free), ("unlock", self.on_unlock),
                              ("fix", lambda cpu, *_: self.on_lock(cpu))):
            cpu.hook_add(UC_HOOK_CODE, handler, begin=self.entries[name], end=self.entries[name])
        self.c_hooks(checker)
        self.reset()

    def c_hooks(self, checker):
        self.c_alloc = ct.CFUNCTYPE(ct.c_void_p, ct.c_uint32)(self.c_allocate)
        self.c_free = ct.CFUNCTYPE(None, ct.c_void_p)(self.c_release)
        setter = getattr(checker.lib, "w2c_blockHooks", None)
        if setter is not None:
            setter.argtypes, setter.restype = [type(self.c_alloc), type(self.c_free)], None
            setter(self.c_alloc, self.c_free)

    # A handle global's bytes, and the page frame of a manager that has one (check_deluxe.py); none in Classic.
    def pack(self, value):
        return struct.pack("<HH", *value)

    def unpack(self, data):
        return struct.unpack("<HH", data)

    def settle(self, cpu):
        pass

    def enter(self, cpu):
        pass

    def restart(self):
        pass

    def mapped_at(self, address):
        return False

    def reset(self):
        self.handles, self.allocs, self.arena, self.strict, self.spare = dict(self.kept), [], LAYOUT.arena_end, False, []
        self.c_count, self.freed, self.problem, self.phase = 0, {"dos": set(), "c": set()}, None, "dos"

    def add(self, block):
        block.handle = (0x10 + 8 * len(self.handles), LAYOUT.hseg)
        self.handles[block.handle] = block
        return block.handle

    def handle_of(self, address):
        if not address:
            return (0, 0)
        return next((v for v, b in self.handles.items() if ct.addressof(b.c) + GUARD == address), None)

    def fail(self, cpu, text):
        self.problem = self.problem or text
        cpu.emu_stop()

    def on_lock(self, cpu):
        value = arguments(cpu, 2)
        block = self.handles.get(value)
        if block is not None:
            answer(cpu, block.off, block.seg)
        elif not self.strict:
            answer(cpu, START, LOOSE)
        else:
            self.fail(cpu, f"original locks handle {value[1]:04x}:{value[0]:04x}, not a handle global in the spec")

    def on_unlock(self, cpu, *_):
        value = arguments(cpu, 2)
        if self.strict and value not in self.handles:
            self.fail(cpu, f"original unlocks handle {value[1]:04x}:{value[0]:04x}, not a handle global in the spec")

    def on_alloc(self, cpu, *_, size=None):
        if size is None:
            low, high, _flags = arguments(cpu, 3)
            size = low | high << 16
        if self.phase == "dos":
            block = Block(f"allocation {len(self.allocs)}", self.arena >> 4, GUARD, bytes(size), True)
            self.arena += (len(block.c) + 15) & ~15
            if self.arena > LAYOUT.arena_end:
                return self.fail(cpu, f"allocations do not fit in the arena ({size} bytes; {len(self.allocs)} made)")
            if hasattr(self, "guard"):
                self.guard(block)
            self.allocs.append(block)
            self.add(block)
        else:  # An original callee allocating during the rebuilt side's run gets the paired block.
            block = self.pair(size)
            if block is None:
                return self.fail(cpu, self.problem)
        block.write(cpu)
        answer(cpu, *block.handle)

    def pair(self, size):
        k = self.c_count
        if k >= len(self.allocs) or self.allocs[k].size != size:
            got = f"{self.allocs[k].size} bytes" if k < len(self.allocs) else "nothing"
            self.problem = self.problem or f"rebuilt allocation {k} is {size} bytes, the original's {got}"
            return None
        self.c_count += 1
        block = self.allocs[k]
        ct.memset(ct.addressof(block.c) + GUARD, 0, block.size)
        return block

    def on_free(self, cpu, *_):
        block = self.handles.get(arguments(cpu, 2))
        if block is None:
            return self.fail(cpu, "original releases a handle it was not given")
        self.freed[self.phase].add(block.name)

    def c_allocate(self, size):
        block = self.pair(size)
        if block is None:
            self.spare.append((ct.c_uint8 * (size + 1))())
            return ct.addressof(self.spare[-1])
        return ct.addressof(block.c) + GUARD

    def c_release(self, address):
        block = next((b for b in self.handles.values() if ct.addressof(b.c) + GUARD == address), None)
        if block is None:
            self.problem = self.problem or "rebuilt C releases a block that is not a handle's"
        else:
            self.freed["c"].add(block.name)

    def finish(self):
        """(names of blocks released on both sides, problem)."""
        if self.c_count != len(self.allocs):
            return set(), f"original allocates {len(self.allocs)} blocks, rebuilt C {self.c_count}"
        dos, c = self.freed["dos"], self.freed["c"]
        if dos != c:
            return set(), f"released by one side only: {', '.join(sorted(dos ^ c))}"
        return dos, None


def resolve(blocks, address):
    """The original's (seg, off) for a C address inside a block, or None."""
    for b in blocks:
        base, lead = ct.addressof(b.c), GUARD if b.guard else 0
        if base <= address <= base + len(b.c):
            return b.seg, b.off + address - base - lead
    return None


def lookup(blocks, seg, off):
    linear = 16 * seg + off
    for b in blocks:
        if b.start <= linear <= b.start + len(b.c):
            return ct.addressof(b.c) + linear - b.start
    return None


HOLES = []  # Device memory left out of snapshots (check_devices.py: the VGA window); it reads as zeros there.


def snapshot(cpu):
    if not HOLES:
        return bytes(cpu.mem_read(0, MEMORY))
    image, at = bytearray(), 0
    for lo, hi in HOLES + [(MEMORY, MEMORY)]:
        image += bytes(cpu.mem_read(at, lo - at)) + bytes(hi - lo)
        at = hi
    return bytes(image)


def write_image(cpu, image):
    """A snapshot back into memory, the holes left alone."""
    at = 0
    for lo, hi in HOLES + [(MEMORY, MEMORY)]:
        cpu.mem_write(at, image[at:lo])
        at = hi


def memory_difference(original, rebuilt, blocks):
    """First byte outside the stack, the arena, the scratch area and the blocks where the two runs differ."""
    stack, scratch = 16 * LAYOUT.stack, 16 * LAYOUT.scratch
    frame = [(LAYOUT.frame, LAYOUT.frame + 0x10000)] if LAYOUT.frame else []  # Deluxe's EMS page frame.
    skip = sorted([(stack, stack + 0x10000), (scratch, scratch + 0x1000), (LAYOUT.arena, LAYOUT.arena_end)]
                  + frame + [(b.start, b.start + len(b.c)) for b in blocks])
    at = 0
    for lo, hi in skip + [(MEMORY, MEMORY)]:
        if at < lo and original[at:lo] != rebuilt[at:lo]:
            i = next(i for i in range(at, lo) if original[i] != rebuilt[i])
            return (f"memory outside the blocks differs at linear 0x{i:05x}: original 0x{original[i]:02x} "
                    f"rebuilt side 0x{rebuilt[i]:02x}")
        at = max(at, hi)
    return None


def run_at(dos, name, words, limit, sp):
    """classic.Original.run with the callee's return address at STACK:sp; (AX, DX) after."""
    (cs, ip), stack = dos.entries[name], [0, LAYOUT.stop] + [word & 0xffff for word in words]
    cs_, ip_, sp_, ax, dx = run_far(dos.cpu, cs, ip, dos.ds, LAYOUT.stack, sp, struct.pack(f"<{len(stack)}H", *stack),
                                    16 * LAYOUT.stop, limit)
    assert (cs_, ip_) == (LAYOUT.stop, 0)
    assert sp_ == sp + 4
    return ax, dx


class Callee:
    """One original callee the rebuilt C reaches through W2C_CALL: `PROTOTYPE @ PLACE` in the originals column."""

    def __init__(self, checker, text):
        proto, _, place = text.partition("@")
        self.checker = checker
        self.symbol, self.result, params = parse_prototype(proto)
        decls = [p.strip() for p in re.search(r"\((.*)\)", proto).group(1).split(",") if p.strip() not in ("", "void")]
        self.sizes = [None if "*" not in d else TYPES.get(re.sub(r"\bconst\b|\*|\b\w+$", "", d).strip(), (0, 8))[1] // 8
                      for d in decls]
        self.wide = [size is None and c_type(d.rsplit(None, 1)[0])[1] == 32 for d, size in zip(decls, self.sizes)]
        entry = checker.callee_entry(place.strip())
        self.name = "@callee " + self.symbol
        checker.dos.entries[self.name] = entry
        checker.load_code(entry)
        self.function = ct.CFUNCTYPE(self.result[0], *params)(self.call)
        try:
            setter = getattr(checker.lib, self.symbol + "_hook")
        except AttributeError:
            raise SpecError(f"{self.symbol}_hook is not in the library (declare it with W2C_CALLEE_HOOK)")
        setter.argtypes, setter.restype = [type(self.function)], None
        setter(self.function)
        linear = 16 * entry[0] + entry[1]
        checker.dos.cpu.hook_add(UC_HOOK_CODE, self.entered, begin=linear, end=linear)

    def entered(self, cpu, *_):
        ck = self.checker
        if not ck.bridging:  # Writes below this frame are the callee's, compared after both runs.
            sp = cpu.reg_read(UC_X86_REG_SP)
            if not ck.active:
                ck.call_sps.append(sp)  # A call by the function itself, not one nested in a callee.
            ck.callee_sp = sp if ck.callee_sp is None else max(ck.callee_sp, sp)
            ip, cs = struct.unpack("<HH", cpu.mem_read(16 * cpu.reg_read(UC_X86_REG_SS) + sp, 4))
            ck.active.append((sp + 4, 16 * cs + ip))
            # One lasting hook per return address: adding and removing code hooks during a run flushes Unicorn's
            # translated code, which made long runs many times slower (a hook per call did).
            known = ck.__dict__.setdefault("return_hooks", set())
            if 16 * cs + ip not in known:
                known.add(16 * cs + ip)
                cpu.hook_add(UC_HOOK_CODE, self.returned, begin=16 * cs + ip, end=16 * cs + ip)

    def returned(self, cpu, address, *_):
        ck, frame = self.checker, (cpu.reg_read(UC_X86_REG_SP), address)
        if not ck.bridging and frame in ck.active:
            ck.active.remove(frame)

    def call(self, *args):
        ck, cpu = self.checker, self.checker.dos.cpu
        if ck.bridge_problem:
            return None if self.result[0] is None else 0
        words, scratch, at = [], [], 0
        for value, size, wide in zip(args, self.sizes, self.wide):
            if size is None:
                words += [value & 0xffff, (value >> 16) & 0xffff] if wide else [value & 0xffff]
                continue
            place = resolve(ck.all_blocks(), value) if value else (0, 0)
            if place is None:
                if not size:
                    ck.bridge_problem = f"{self.symbol}: a pointer outside the blocks needs a sized pointee type"
                    return None if self.result[0] is None else 0
                cpu.mem_write(16 * LAYOUT.scratch + at, ct.string_at(value, size))
                scratch.append((value, at, size))
                place, at = (LAYOUT.scratch, at), at + 16
            words += [place[1] & 0xffff, place[0]]
        problem = ck.sync_to_dos()
        ck.memory.enter(cpu)
        ck.bridging, ck.foreign_int = True, None
        try:
            k, ck.c_calls = ck.c_calls, ck.c_calls + 1
            ax, dx = run_at(ck.dos, self.name, words, ck.limit, ck.call_sps[k] if k < len(ck.call_sps) else 0xfe00)
        except (AssertionError, UcError) as error:
            ck.foreign_int = ck.machine.fault(error) or ck.foreign_int
            problem = problem or ck.memory.problem or (
                f"original {self.symbol} used {ck.foreign_int}" if ck.foreign_int is not None
                else f"original {self.symbol} did not return (instruction limit or stack)")
        finally:
            ck.bridging = False
            ck.memory.settle(cpu)
        if problem:
            ax, dx = (cpu.reg_read(r) for r in (UC_X86_REG_AX, UC_X86_REG_DX))
        problem = problem or ck.sync_from_dos()
        for value, at, size in scratch:
            ct.memmove(value, bytes(cpu.mem_read(16 * LAYOUT.scratch + at, size)), size)
        ck.bridge_problem = problem
        return None if self.result[0] is None else norm(ax | dx << 16, self.result)
