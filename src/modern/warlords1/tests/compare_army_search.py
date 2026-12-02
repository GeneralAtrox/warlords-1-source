"""Compare map stack searches and occupancy updates with the original DOS games."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_armies import AP, Army, I, VERSIONS
from compare_gameplay import Trace, words

ENTRY = {
    "retail-2.10": (0x1b32, (0x0008, 0x0102, 0x01a2, 0x0252), 0xaf36, 0x32ea),
    "demo-1.02": (0xfb6, (0x5238, 0x5332, 0x53d2, 0x5482), 0xa1ca, 0x297c),
}

def replay(lib, edition, dosbox, research):
    code_seg, (search, refresh, by_army, mark), group_addr, priority = ENTRY[edition]
    map_seg, army_seg, high_addr = VERSIONS[edition][4:7]
    rng, trace = random.Random(21119), Trace()
    for case in range(96):
        pool = (Army * 65).from_buffer_copy(rng.randbytes(65 * 24))
        x, y = rng.randrange(109), rng.randrange(156)
        high = (0, 1, 7, 8, 16, 64)[case % 6]
        for i, army in enumerate(pool):
            army.type = rng.randrange(16)
            if (case // 6) % 3 == 0 or i % 4 == case % 4:
                army.x, army.y = x, y
            else:
                army.x, army.y = (x + 1) % 109, y
        pool[64].x, pool[64].y = x, y
        if (case // 6) % 3 == 2:
            for i in range(high):
                pool[i].x = (x + 1) % 109
        tile = (ct.c_uint16 * (109 * 156)).from_buffer_copy(rng.randbytes(109 * 156 * 2))
        if case % 2:
            tile[y * 109 + x] |= 0x0800
        else:
            tile[y * 109 + x] &= 0xf7ff
        def offset(ptr):
            return ct.addressof(ptr.contents) - ct.addressof(pool) if ptr else None

        trace.group = f"tile ({x},{y}) case {case}, high {high}"
        trace.write(0, bytes(pool), army_seg)
        trace.write(0x42, bytes(tile), map_seg)
        trace.write(high_addr, words([high]))
        trace.write(priority, rng.randbytes(16))
        trace.write(group_addr, rng.randbytes(32))
        count, group = I(-123), (AP * 8)()
        trace.write(0x500, bytes(count))
        leader = offset(lib.w1_find_army(pool, high, x, y, group, ct.byref(count)))
        trace.command(6, code_seg, search, 6, words((x, y, 0x500)))
        trace.checks.append((trace.group + " leader", words((leader or 0, leader is not None))))
        trace.expect(0x500, bytes(count))
        trace.expect_pool_pointers(group_addr, army_seg, [offset(p) for p in group])

        survivor = lib.w1_refresh_tile_occupancy(tile, pool, high, x, y)
        trace.command(9, code_seg, refresh, 4, words((x, y)))
        trace.checks.append((trace.group + " survivor", words((survivor, survivor >> 16))))
        trace.expect(0x42, bytes(tile), map_seg)

        pointer = ct.pointer(pool[64])
        answer = lib.w1_mark_army_tile_occupied(tile, pointer)
        trace.command(7, code_seg, mark, 6, words((64 * 24, army_seg, 2)))
        trace.checks.append((trace.group + " mark", words((answer,))))
        trace.expect(0x42, bytes(tile), map_seg)
        survivor = lib.w1_refresh_army_tile_occupancy(tile, pool, high, pointer)
        trace.command(8, code_seg, by_army, 6, words((64 * 24, army_seg, 2)))
        trace.checks.append((trace.group + " survivor by army", words((survivor, survivor >> 16))))
        trace.expect(0x42, bytes(tile), map_seg)
        trace.expect(0, bytes(pool), army_seg)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 384 original army search/occupancy calls passed {len(trace.checks)} comparisons")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--research", required=True, type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    tile = ct.POINTER(ct.c_uint16)
    lib.w1_find_army.argtypes = (AP, I, I, I, ct.POINTER(AP), ct.POINTER(I))
    lib.w1_refresh_tile_occupancy.argtypes = (tile, AP, I, I, I)
    lib.w1_refresh_army_tile_occupancy.argtypes = (tile, AP, I, AP)
    lib.w1_find_army.restype = AP
    lib.w1_refresh_tile_occupancy.restype = ct.c_uint32
    lib.w1_refresh_army_tile_occupancy.restype = ct.c_uint32
    lib.w1_mark_army_tile_occupied.argtypes = (tile, AP)
    lib.w1_mark_army_tile_occupied.restype = I
    for edition in ENTRY:
        replay(lib, edition, args.dosbox.resolve(), args.research.resolve())


if __name__ == "__main__":
    main()
