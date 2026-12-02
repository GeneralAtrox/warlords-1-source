"""Compare the retail and demo object list and fallen-hero inventory against native C."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_armies import Army, AP, I
from compare_gameplay import Trace, words


class Item(ct.Structure):
    _fields_ = [("name", ct.c_char * 20), ("effect", ct.c_uint8), ("value", ct.c_int8),
                ("location", ct.c_uint8), ("reserved23", ct.c_uint8), ("carrier", I), ("x", I), ("y", I)]


class Site(ct.Structure):
    _fields_ = [("x", I), ("y", I), ("name", ct.c_char * 20), ("type", ct.c_uint8),
                ("reserved", ct.c_uint8 * 3)]


class ObjectList(ct.Structure):
    _fields_ = [("count", I), ("ids", I * 50), ("names", ct.c_void_p * 50)]


class World(ct.Structure):
    _fields_ = [("items", Item * 14), ("sites", Site * 40), ("objects", ObjectList),
                ("active", ct.c_uint8 * 40), ("count", I)]


LAYOUT = {
    "retail-2.10": ((0x1e03, 0), (0x1289, 0x139e), 0x217e, 0x7ec6, 0xa86a, 0xa97a, 0xae34,
                    0x65be, 0xb8c4, 0xacc8, 0x9358),
    "demo-1.02": ((0xfb6, 0x781c), (0, 0xe982), 0x187a, 0x7398, 0x9b5a, 0x9c6c, 0xa0cc,
                  0x5a28, 0xaaf0, 0x9f6a, 0x8822),
}


def replay(lib, edition, dosbox, research):
    list_call, death_call, items, sites, count, ids, names, active, hero_count, high, segment = LAYOUT[edition]
    randomizer = random.Random(198957)
    trace = Trace()
    pool = (Army * 2000)()
    modes = (0, 1, 2, 3, 4, 5, 6, -1, 2, 3)
    strength_cases = 128 if edition == "retail-2.10" else 0
    for case in range(240 + strength_cases):
        query = modes[case % len(modes)]
        drop = 160 <= case < 240
        strength = case >= 240
        slot = (0, 1, 7, 1999)[case % 4]
        height = (0, slot, slot + 1, 2000)[(case // 4) % 4]
        unit = pool[slot]
        unit.serial = case % 40
        x, y = randomizer.randrange(109), randomizer.randrange(156)
        world = World.from_buffer_copy(randomizer.randbytes(ct.sizeof(World)))
        address_map = {None: 0}
        for i, item in enumerate(world.items):
            address_map[ct.addressof(item)] = items + i * 30
            item.location = 3 if case % 7 == 0 else randomizer.randrange(5)
            item.carrier = (slot, -1, 1, randomizer.randrange(2000))[i % 4]
            item.effect = 1 if case % 5 == 0 else randomizer.randrange(4)
            if strength and case % 5 == 0:
                item.location, item.carrier, item.value = 3, slot, (-128, 127)[case % 2]
            if i % 4 == 0 or case % 13 == 0:
                item.x, item.y = x, y
        for i, site in enumerate(world.sites):
            address_map[ct.addressof(site) + 4] = sites + i * 28 + 4
        for i in range(50):
            world.objects.names[i] = randomizer.choice(tuple(address_map))
        trace.group = f"{'bonus' if strength else 'hero death' if drop else 'query'} {case}, query {query}, slot {slot}/{height}"
        trace.write(items, bytes(world.items))
        trace.write(sites, bytes(world.sites))
        trace.write(count, words((world.objects.count,)))
        trace.write(ids, bytes(world.objects.ids))
        trace.write(names, words(address_map[p] for p in world.objects.names))
        trace.write(active, bytes(world.active))
        trace.write(hero_count, words((world.count,)))
        trace.write(high, words((height,)))
        trace.write(slot * 24, bytes(unit), segment)
        if strength:
            answer = lib.w1_hero_strength_item_bonus(ct.byref(world), pool, height, ct.byref(unit))
            entry, args, far_arg = (0x13cd, 0xbdc), (slot * 24, segment), 1
        elif drop:
            answer = lib.w1_drop_fallen_hero_items(ct.byref(world), pool, height, ct.byref(unit), x, y)
            entry, args, far_arg = death_call, (slot * 24, segment, x, y), 1
        else:
            answer = lib.w1_build_object_list(ct.byref(world), query, x, y, pool, height, ct.byref(unit))
            entry, args, far_arg = list_call, (query, x, y, slot * 24, segment), 4
        args = (*args, far_arg * 2)
        trace.command(7, *entry, 2 * len(args), words(args))
        trace.checks.append((trace.group + " return", words((answer,))))
        trace.expect(count, words((world.objects.count,)))
        trace.expect(ids, bytes(world.objects.ids))
        trace.expect(names, words(address_map[p] for p in world.objects.names))
        trace.expect(active, bytes(world.active))
        trace.expect(hero_count, words((world.count,)))
        trace.expect(items, bytes(world.items))
        trace.expect(sites, bytes(world.sites))
        trace.expect(slot * 24, bytes(unit), segment)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 160 object queries, 80 hero deaths and {strength_cases} strength bonuses passed "
          f"{len(trace.checks)} return and memory checks")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--research", required=True, type=Path)
    args = parser.parse_args()
    if ct.sizeof(Item) != 30 or ct.sizeof(Site) != 28:
        raise ValueError("Wrong DOS inventory record sizes")
    lib = ct.CDLL(str(args.library.resolve()))
    lib.w1_build_object_list.argtypes = (ct.POINTER(World), I, I, I, AP, I, AP)
    lib.w1_build_object_list.restype = I
    lib.w1_drop_fallen_hero_items.argtypes = (ct.POINTER(World), AP, I, AP, I, I)
    lib.w1_drop_fallen_hero_items.restype = I
    lib.w1_hero_strength_item_bonus.argtypes = (ct.POINTER(World), AP, I, AP)
    lib.w1_hero_strength_item_bonus.restype = I
    for edition in LAYOUT:
        replay(lib, edition, args.dosbox.resolve(), args.research.resolve())


if __name__ == "__main__":
    main()
