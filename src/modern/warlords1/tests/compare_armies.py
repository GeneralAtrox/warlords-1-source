"""Run DOS army allocation, movement, release and occupancy on synthetic army/map records."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_gameplay import Trace, DS, words

I = ct.c_int16
class Army(ct.Structure):
    _fields_ = [("x", I), ("y", I), ("type", ct.c_int8), ("owner", ct.c_int8),
                ("max_moves", ct.c_int8), ("moves", ct.c_int8), ("strength", ct.c_int8),
                ("home_city", ct.c_int8), ("serial", I), ("hp", ct.c_int8),
                ("reserved13", ct.c_uint8), ("reserved14", I), ("upkeep", ct.c_int8),
                ("reserved17", ct.c_uint8), ("flags", ct.c_uint8), ("secondary_flags", ct.c_uint8),
                ("destination_x", I), ("destination_y", I)]

AP = ct.POINTER(Army)
class View(ct.Structure):
    _fields_ = [(n, I) for n in ("x", "y", "left", "right", "top", "bottom")]

class Selection(ct.Structure):
    _fields_ = [("leader", AP), ("slot", AP * 8), ("group", I), ("moves", I)]

VERSIONS = {
    "retail-2.10": ((0x1b32, 0x27c), (0x1b32, 0x318), (0x174c, 0x274), (0x1289, 0x466),
                    0x9356, 0x9358, 0xacc8, 0x7ea6, 0x20be, 0x377c, 0xb716, 0xb2e2, 0xb2ba,
                    [0xaf00, 0xaf04, 0xb712, 0xb6f6, 0xad60, 0xd1ca]),
    "demo-1.02": ((0xfb6, 0x54ac), (0xfb6, 0x5548), (0xfb6, 0x1fa6), (0, 0xdacb),
                  0x8820, 0x8822, 0x9f6a, 0x7378, 0x17ba, 0x2e0e, 0xa944, 0xa56a, 0xa54a,
                  [0xa194, 0xa198, 0xa940, 0xa920, 0x9ffe, 0xc3a8]),
}


def cases(lib, trace, version):
    alloc, release, occupancy, move, tiles_seg, army_seg, high, player, upkeep_ds, group, group_moves, active, slots, viewport = VERSIONS[version]
    randomizer = random.Random(1990210)
    n = 0
    for hole in (-1, 0, 1, 127, 198, 1998, 1999):
        for mark in (0, 3, 1999, 2000):
            pool = (Army * 2000).from_buffer_copy(randomizer.randbytes(48000))
            for unit in pool:
                unit.owner &= 7
            if hole >= 0:
                pool[hole].owner = -1
                pool[1999].owner = -1
            owner, highest = randomizer.randrange(8), I(mark)
            trace.group = f"allocate hole {hole} old high {mark}"
            trace.write(0, bytes(pool), army_seg)
            trace.write(high, bytes(highest))
            trace.write(player, bytes([owner]))
            result = lib.w1_allocate_army_slot(pool, ct.byref(highest), owner)
            offset = ct.addressof(result.contents) - ct.addressof(pool) if result else 0
            trace.command(6, *alloc, 0)
            trace.checks.append((trace.group + " far result", words([offset, bool(result)])))
            trace.expect(0, bytes(pool), army_seg)
            trace.expect(high, bytes(highest))
            n += 1
    for owner in range(-1, 8):
        for upkeep in (-128, -3, 0, 5, 127):
            unit = Army.from_buffer_copy(randomizer.randbytes(24))
            unit.owner, unit.upkeep = owner, upkeep
            totals = (I * 8)(*[randomizer.randint(-32768, 32767) for _ in range(8)])
            trace.group = f"release owner {owner}, upkeep {upkeep}"
            trace.write(0x500, bytes(unit))
            trace.write(upkeep_ds, bytes(totals))
            result = lib.w1_release_army_slot(ct.byref(unit), totals)
            trace.command(5, *release, 4, words([0x500, 0]))
            trace.checks.append((trace.group + " result", words([result])))
            trace.expect(0x500, bytes(unit))
            trace.expect(upkeep_ds, bytes(totals))
            n += 1
    for highest in (0, 1, 2, 17, 97, 1999, 2000):
        tiles = (ct.c_uint16 * (109 * 156)).from_buffer_copy(randomizer.randbytes(109 * 156 * 2))
        pool = (Army * 2000)()
        for i, unit in enumerate(pool):
            unit.x = randomizer.randrange(109) if i % 17 else -1
            unit.y = randomizer.randrange(156)
            unit.owner = -1 if i % 5 == 0 else i % 8
        pool[0].x = pool[1].x = 108
        pool[0].y = pool[1].y = 155
        pool[0].owner = pool[1].owner = 3
        trace.group = f"occupancy {highest} slots"
        trace.write(0x42, bytes(tiles), tiles_seg)
        trace.write(0, bytes(pool), army_seg)
        trace.write(high, words([highest]))
        trace.invoke(occupancy, (), lib.w1_rebuild_army_occupancy(tiles, pool, highest))
        trace.expect(0x42, bytes(tiles), tiles_seg)
        trace.expect(0, bytes(pool), army_seg)
        n += 1
    for k in range(240):
        cx, cy = randomizer.randrange(4, 105), randomizer.randrange(4, 152)
        anchor_x, anchor_y = [(cx, cy), (-1, -1), (0, 0), (108, 155), (cx-4, cy), (cx, cy-4)][k % 6]
        x, y = cx + randomizer.randrange(-3, 4), cy + randomizer.randrange(-3, 4)
        view = View(cx, cy, cx-4, cx+4, cy-4, cy+3)
        pool = (Army * 8).from_buffer_copy(randomizer.randbytes(8 * 24))
        team = Selection()
        team.leader = ct.pointer(pool[3])
        team.group = k % 2
        team.moves = [-32768, -32767, 0, 31, 32767][k % 5]
        trace.group = f"attacking stack {k} to {x},{y} from {anchor_x},{anchor_y}"
        trace.write(0x500, bytes(pool))
        trace.pointer(active, 0x500 + 3 * 24)
        trace.write(group, words([team.group]))
        trace.write(group_moves, words([team.moves]))
        for j in range(8):
            if randomizer.randrange(3):
                # Repeated slots verify that movement charges accumulate.
                slot = randomizer.randrange(8)
                team.slot[j] = ct.pointer(pool[slot])
                trace.pointer(slots + j * 4, 0x500 + slot * 24)
            else:
                trace.write(slots + j * 4, bytes(4))
        for (name, _), address in zip(View._fields_, viewport):
            trace.write(address, words([getattr(view, name)]))
        result = lib.w1_move_attacking_stack(ct.byref(team), ct.byref(view), x, y, anchor_x, anchor_y)
        trace.invoke(move, (x, y, anchor_x, anchor_y), result)
        trace.expect(0x500, bytes(pool))
        trace.expect(group_moves, words([team.moves]))
        for (name, _), address in zip(View._fields_, viewport):
            trace.expect(address, words([getattr(view, name)]))
        n += 1
    return n


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--research", required=True, type=Path)
    args = parser.parse_args()
    if ct.sizeof(Army) != 24:
        raise ValueError("Wrong DOS army layout")
    lib = ct.CDLL(str(args.library.resolve()))
    lib.w1_allocate_army_slot.argtypes = [AP, ct.POINTER(I), ct.c_int8]
    lib.w1_allocate_army_slot.restype = AP
    lib.w1_release_army_slot.argtypes = [AP, ct.POINTER(I)]
    lib.w1_rebuild_army_occupancy.argtypes = [ct.POINTER(ct.c_uint16), AP, I]
    lib.w1_move_attacking_stack.argtypes = [ct.POINTER(Selection), ct.POINTER(View), I, I, I, I]
    for name in ("release_army_slot", "rebuild_army_occupancy", "move_attacking_stack"):
        getattr(lib, "w1_" + name).restype = I
    for version in VERSIONS:
        trace = Trace()
        count = cases(lib, trace, version)
        trace.execute(args.dosbox.resolve(), args.research.resolve(), version)
        print(f"{version}: {count} army cases and {len(trace.checks)} memory/return comparisons passed")


if __name__ == "__main__":
    main()
