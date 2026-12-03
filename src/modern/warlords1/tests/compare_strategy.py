"""Replay the retail regional strength, Warlord strike and hero orders using real DOS callees."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import Army, AP, I
from compare_dos import EDITIONS
from compare_exploration import Ruin, Item, Preferences
from compare_gameplay import City, Trace, words
from compare_inventory import World


PI = ct.POINTER(I)
class Strategy(ct.Structure):
    _fields_ = [("cities", ct.POINTER(City)), ("levels", ct.POINTER(ct.c_int8)),
                ("armies", AP), ("count", I), ("movement", PI), ("defense", PI),
                ("hero", PI), ("inventory", ct.POINTER(World))]

class Targets(ct.Structure):
    _fields_ = [("ruins", ct.POINTER(Ruin)), ("preferences", ct.POINTER(Preferences)),
                ("items", ct.POINTER(Item)), ("seer", I), ("oracle", I)]


def compare(lib, root, dosbox):
    ptr = ct.POINTER(Strategy)
    seedptr = ct.POINTER(ct.c_uint32)
    for name, args in {
        "region_army_strength": (ptr, I, I, ct.c_int8, PI),
        "city_region_strength": (ptr, I, PI, ct.c_int),
        "assign_warlord_strike": (ptr, AP, ct.c_uint8, I, I, PI, seedptr),
        "assign_hero_errand": (ptr, ct.POINTER(Targets), AP, ct.c_uint8, I, I, PI, seedptr),
    }.items():
        fn = getattr(lib, "w1_" + name)
        fn.argtypes, fn.restype = args, I

    edition = "retail-2.10"
    rng_addr = EDITIONS[edition][-1]
    trace, r = Trace(), random.Random(78323)
    # The preceding eleven words hold city-defense modifiers. The following ten are hero bonuses.
    bonuses = (I * 21)(0,0,1,1,1,1,1,2,2,3,3, 0,0,0,0,1,1,1,2,2,3)
    hero_bonus = ct.cast(ct.byref(bonuses, 22), PI)
    trace.expect(0, bytes(bonuses), 0x9368)
    outcomes = set()
    for case in range(240):
        trace.group = f"retail strategy {case}"
        mode = case % 12
        player = case % 8
        difficulty = (3, 2, 0, 3, 3)[(case // 12) % 5]
        war_target = -1 if case % 13 == 0 else (player + 1) % 8
        human = (I * 8)(*(int(i == (player + 2) % 8) for i in range(8)))
        trace.write(0x7ea6, words([player]))
        trace.write(0x7e96 + 2 * player, words([difficulty]))
        trace.write(0xcc74 + 2 * player, words([war_target]))
        trace.write(0x7e86, bytes(human))
        cities, levels, records = (City * 80)(), (ct.c_int8 * 80)(), bytearray(8000)
        for i, city in enumerate(cities):
            city.x, city.y = (3 + (i % 14) * 6, 5 + (i // 14) * 12)
            city.owner = 15 if (i > 10 or case % 17 == 0) else (player + i) % 8
            levels[i] = r.randrange(11)
            struct.pack_into("<hh", records, 100*i, city.x, city.y)
            struct.pack_into("<bb", records, 100*i+24, levels[i], city.owner)
        trace.write(0x4632, records)
        units = (Army * 32)()
        movement = (I * 16)(*(5 if t in (6, 12) else 1 for t in range(16)))
        trace.write(0x4376, bytes(movement))
        for i, unit in enumerate(units):
            city = cities[i % 10]
            unit.x, unit.y = city.x + r.randrange(-5,7), city.y + r.randrange(-5,7)
            unit.type = r.randrange(16)
            unit.owner = city.owner if city.owner < 8 else player
            unit.strength = r.randrange(1,13)
            unit.destination_x, unit.destination_y = -22, -88
        hero = units[0]
        hero.x, hero.y = (5,5) if mode == 0 else (39,29)
        hero.type, hero.owner, hero.strength = 15, player, 6
        for i, escort_type in enumerate({1:(12,), 2:(10,), 3:(12,14), 4:(6,15),
                                         5:(11,13), 6:(12,6), 7:(12,), 8:(10,)}.get(mode, ()),1):
            unit = units[i]
            unit.x, unit.y, unit.type, unit.owner = hero.x, hero.y, escort_type, player
        if mode in (10, 11):
            # Two special escorts are encountered first in the reverse scan.
            # Move the dragon between the first and last qualifying slots.
            for slot, kind in ((31, 12 if mode == 10 else 10), (30, 11),
                               (1, 14 if mode == 10 else 12)):
                unit = units[slot]
                unit.x, unit.y, unit.type, unit.owner = hero.x, hero.y, kind, player
        trace.write(0, bytes(units), 0x92f8)
        trace.write(0xacc8, words([len(units)]))
        seed = ct.c_uint32(r.getrandbits(32))
        trace.write(rng_addr, bytes(seed))
        world, ruins, preferences, items = World(), (Ruin * 40)(), Preferences(), (Item * 14)()
        for i, site in enumerate(ruins):
            site.x, site.y = i + 43, 48
            site.type = 2
            site.explored = int(i != 0 or mode in (1,4,5,7,8,9))
            if i == 0:
                site.x, site.y = hero.x + (0,14,15,29,30,49,50)[case % 7], hero.y
            rec = world.sites[i]
            rec.x, rec.y, rec.type = site.x, site.y, site.type
            trace.write(0x42 + 2*(site.y*109 + site.x), words([0x8000 if site.explored else 0]), 0x92fa)
        for i, obj in enumerate(world.items):
            obj.effect, obj.value = 1 + i % 2, r.randrange(5)
            obj.location, obj.carrier = 3, (0 if i < 4 else r.randrange(32))
            if i == 0:
                obj.location, obj.x, obj.y = 1, hero.x + case % 37, hero.y + 1
            itm = items[i]
            itm.value, itm.state = obj.value, obj.location
            itm.x, itm.y, itm.terrain = obj.x, obj.y, (2 if case % 2 else 4)
            if obj.location == 1:
                trace.write(0x42 + 2*(109*obj.y + obj.x), words([1]), 0x92fa)
        trace.write(0x3934 + 2, words([items[0].terrain]))
        trace.write(0x7ec6, bytes(world.sites))
        trace.write(0x217e, bytes(world.items))
        trace.write(0x2478, words([0,0]))
        trace.write(0x3a60 + player, bytes([0]))
        trace.write(0x3a68 + 6*player, bytes(6))
        trace.write(0xa86a, words([0]))
        trace.write(0xa97a, bytes(100))
        trace.write(0xae34, bytes(100))
        strategy = Strategy(cities, levels, units, len(units), movement, bonuses, hero_bonus, ct.pointer(world))
        targets = Targets(ruins, ct.pointer(preferences), items, 0, 0)

        def check_list():
            trace.expect(0xa86a, words([world.objects.count]))
            trace.expect(0xa97a, bytes(world.objects.ids))
            ptrs = [0 if not p else 0x217e + p - ct.addressof(world.items) for p in world.objects.names]
            trace.expect(0xae34, words(ptrs))

        i = case % 10
        city = cities[i]
        count = I(-5)
        answer = lib.w1_region_army_strength(ct.byref(strategy), city.x, city.y, city.owner, ct.byref(count))
        trace.invoke((0x17ed,0x1a36), (city.x,city.y,city.owner,0x1480), answer)
        trace.expect(0x1480, bytes(count))
        check_list()
        answer = lib.w1_city_region_strength(ct.byref(strategy), i, ct.byref(count), case % 2)
        trace.invoke((0x17ed,0x19d8), (i,0x1480,case % 2), answer)
        trace.expect(0x1480, bytes(count))
        check_list()
        common = (ct.byref(hero), player, difficulty, war_target, human, ct.byref(seed))
        for entry, name in ((0x1f5a, "warlord strike"), (0x1c60, "hero errand")):
            if entry == 0x1f5a:
                answer = lib.w1_assign_warlord_strike(ct.byref(strategy), *common)
            else:
                answer = lib.w1_assign_hero_errand(ct.byref(strategy), ct.byref(targets), *common)
            outcome = "none" if hero.destination_x < 0 else ("city" if hero.destination_x < 100 else
                      "ruin" if hero.destination_x < 200 else "item")
            outcomes.add((name, outcome))
            trace.command(7, 0xd88, entry, 6, words([0, 0x92f8, 2]))
            trace.checks.append((trace.group + " " + name, words([answer])))
            trace.expect(0, bytes(units), 0x92f8)
            trace.expect(rng_addr, bytes(seed))
            check_list()
    assert {("hero errand", x) for x in ("none","city","item","ruin")} <= outcomes
    trace.execute(dosbox, root, edition)
    print(f"{edition}: 960 original strategy calls, {len(trace.checks)} return and memory checks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", type=Path, required=True)
    parser.add_argument("--research", type=Path, required=True)
    options = parser.parse_args()
    compare(ct.CDLL(str(options.library.resolve())), options.research.resolve(), options.dosbox.resolve())
