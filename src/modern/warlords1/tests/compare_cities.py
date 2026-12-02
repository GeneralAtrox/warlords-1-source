"""Compare city adjacency, expansion, threat and garrison strength with the original DOS executables."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import Army
from compare_gameplay import City, I, LAYOUT, Trace, words


VERSIONS = {
    "demo-1.02": dict(list=(0xfb6, 0x4540), expansion=(0xfb6, 0x459c), razed=(0xfb6, 0x3d04),
                      threat=(0xfb6, 0x0b26), links=0x3456, terrain=0x2fc6, map_seg=0x8832,
                      army_seg=0x881a, highest=0x9f6a, turn=0xa8f6),
    "retail-2.10": dict(list=(0x19b2, 0x000c), expansion=(0x19b2, 0x0068), razed=(0x17ed, 0x1720),
                        threat=(0x14ef, 0x1198), links=0x3f8a, terrain=0x3934, map_seg=0x936a,
                        army_seg=0x9350, highest=0xacc8, turn=0xb6d4),
}


def compare(lib, edition, root, dosbox):
    demo = edition == "demo-1.02"
    layout = LAYOUT[edition]
    original = VERSIONS[edition]
    pshort, pcity = ct.POINTER(I), ct.POINTER(City)
    ptile, parmy = ct.POINTER(ct.c_uint16), ct.POINTER(Army)
    for name, args in {
        "list_city_neighbors": (pshort, pshort, pshort),
        "is_city_razed": (pcity, ptile, pshort),
        "find_city_expansion_targets": (pcity, pshort, ct.c_uint8, ptile, pshort, pshort, pshort),
        "assess_city_threat": (pcity, I, I, ct.c_uint8, pshort, parmy, I),
        "demo_assess_city_threat": (pcity, I, ct.c_uint8, I, parmy, I),
        "demo_garrison_strength": (pcity, I, parmy, I),
    }.items():
        function = getattr(lib, "w1_" + name)
        function.argtypes, function.restype = args, I

    g = random.Random(25912)
    trace = Trace()
    defense = (0, 0, 1, 1, 1, 1, 1, 2, 2, 3, 3)
    if demo:
        trace.expect(0, words(defense), 0x8830)
    for case in range(240):
        trace.group = f"city case {case}"
        origin = case % 80
        player = case % 8
        trace.write(layout["player"], words([player]))
        cities, records = (City * 80)(), bytearray(8000)
        tiles = (ct.c_uint16 * (109 * 156))()
        terrain = (I * 128)(*(10 if i % 3 else i % 10 for i in range(128)))
        trace.write(original["terrain"], bytes(terrain))
        for i, city in enumerate(cities):
            city.x, city.y = 2 + 5 * (i % 16), 2 + 5 * (i // 16)
            city.owner = g.choice((15, player, (player + 1) % 8))
            struct.pack_into("<hh", records, i * 100, city.x, city.y)
            records[i * 100 + 24] = i % 11
            records[i * 100 + 25] = city.owner
            for j in (0, 1, 109, 110):
                tiles[109 * city.y + city.x + j] = g.getrandbits(16) & (0xffff if case % 4 else 0xf7ff)
        trace.write(layout["cities"], records)
        trace.write(0x42, bytes(tiles), original["map_seg"])
        links = (I * 6)(*(g.choice((-1, 1 + g.randrange(80))) for _ in range(6)))
        if case < 3:
            links[:] = ((-1,) * 6, (1,) * 6, (2, 1, -1, 5, 80, 4))[case]
        trace.write(original["links"] + 12 * origin, bytes(links))
        city = cities[origin]
        answer = lib.w1_is_city_razed(ct.byref(city), tiles, terrain)
        trace.invoke(original["razed"], [origin], answer)
        for expand in (False, True):
            result, size = (I * 6)(-6, -5, -4, -3, -2, -1), I(-25)
            trace.write(0x1480, bytes(result) + bytes(size))
            if expand:
                answer = lib.w1_find_city_expansion_targets(cities, links, player, tiles, terrain, result, ct.byref(size))
                args = (origin, 0x1480, 0x148c)
            else:
                answer = lib.w1_list_city_neighbors(links, result, ct.byref(size))
                args = (origin, case, 0x1480, 0x148c)
            trace.invoke(original["expansion" if expand else "list"], args, answer)
            trace.expect(0x1480, bytes(result) + bytes(size))

        turn, owned_cities = [0, 15, 16][case % 3], case % 4
        count = (case % 13) if case > 40 else 1
        human = (I * 8)(*(g.randrange(3) for _ in range(8)))
        armies = (Army * max(1, count))()
        for j, army in enumerate(armies):
            delta = [0, 1, 10, 11, 19, 20, 21][(j + case) % 7]
            army.x, army.y = city.x + delta, city.y + (case % 2 if delta < 2 else 0)
            if case % 11 == 0:
                army.x = -1
            army.strength = g.randrange(-20, 120)
            army.owner = g.choice((player, (player + 1) % 8))
            army.destination_x = g.choice((origin, -1))
        trace.write(original["highest"], words([count]))
        trace.write(original["turn"], words([turn]))
        trace.write(0, bytes(armies), original["army_seg"])
        if demo:
            trace.write(0x17aa + 2 * player, words([owned_cities]))
            answer = lib.w1_demo_assess_city_threat(ct.byref(city), turn, player, owned_cities, armies, count)
            trace.invoke(original["threat"], (origin, player), answer)
            answer = lib.w1_demo_garrison_strength(ct.byref(city), defense[origin % 11], armies, count)
            trace.invoke((0xfb6, 0x4444), (origin,), answer)
        else:
            trace.write(layout["human"], bytes(human))
            answer = lib.w1_assess_city_threat(ct.byref(city), origin, turn, player, human, armies, count)
            trace.invoke(original["threat"], (origin,), answer)

    trace.execute(dosbox, root, edition)
    print(f"{edition}: 240 city fixtures, {len(trace.checks)} original return and memory comparisons.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", type=Path, required=True)
    parser.add_argument("--research", type=Path, required=True)
    args = parser.parse_args()
    library = ct.CDLL(str(args.library.resolve()))
    for label in VERSIONS:
        compare(library, label, args.research.resolve(), args.dosbox.resolve())
