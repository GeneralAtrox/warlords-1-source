"""Execute city recruitment, vectoring and turn production in the two original games."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_armies import AP, Army, I, VERSIONS
from compare_gameplay import Trace, words

B, S = ct.c_uint8, ct.c_int8
class City(ct.Structure):
    _fields_ = [("x", I), ("y", I), ("name", B * 20), ("defense", S), ("owner", S), ("unused26", B * 20),
                ("strength", S * 10), ("moves", S * 10), ("cost", S * 10), ("type", S), ("elapsed", B),
                ("remaining", S), ("port", S), ("income", I), ("unused82", I), ("vector", I), ("vx", I),
                ("vy", I), ("end", B * 10)]

class Production(ct.Structure):
    _fields_ = [("cities", City * 80), ("serials", (I * 10) * 80), ("upkeep", I * 8), ("dx", I * 13),
                ("dy", I * 13), ("tx", I * 4), ("ty", I * 4), ("pool", AP), ("tiles", ct.POINTER(ct.c_uint16)),
                ("found", AP * 8), ("high", I), ("player", I), ("dialog", I)]

LAYOUT = {
    "retail-2.10": ((0x1f0e, 0x1010), (0x177d, 0x10), 0x4632, 0x6cc0, 0x9392, 0x4356, 0x434a, 0xaf36),
    "demo-1.02": ((0xfb6, 0x983a), (0xfb6, 0x2052), 0x3a90, 0x612a, 0x8858, 0x3822, 0x3816, 0xa1ca),
}

def replay(lib, edition, dosbox, research):
    produce, advance, cities, serials, port_seg, corners, dialog, group = LAYOUT[edition]
    map_seg, army_seg, high, player, upkeep = VERSIONS[edition][4:9]
    rng, trace = random.Random(20031990), Trace()
    for case in range(160):
        world = Production.from_buffer_copy(rng.randbytes(ct.sizeof(Production)))
        pool = (Army * 2000).from_buffer_copy(rng.randbytes(48000))
        tiles = (ct.c_uint16 * (109*156)).from_buffer_copy(rng.randbytes(109*156*2))
        world.pool, world.tiles = pool, tiles
        world.player = case % 8
        side = world.player
        world.high = 65
        for i, unit in enumerate(pool):
            unit.owner = i % 8 if i < world.high else -1
            unit.x, unit.y = (i % 4) + 88, i % 17 + 114
            unit.type, unit.destination_y = i % 16, -1
        if case % 16 == 0:
            world.high = 2000
            for unit in pool: unit.owner = 0
        for i in range(13):
            world.dx[i], world.dy[i] = rng.choice((-2,-1,0,1,2)), rng.choice((-2,-1,0,1,2))
        world.tx[:] = (0, 1, 0, 1)
        world.ty[:] = (0, 0, 1, 1)
        for i in range(8): world.found[i] = AP()
        for i, city in enumerate(world.cities):
            city.x, city.y = 6 + (i % 10) * 8, 6 + (i // 10) * 12
            city.owner, city.port = (side + i) % 8, rng.randrange(13)
            city.type, city.remaining, city.vector = rng.randrange(10), 0, 0
        index = case % 80
        city = world.cities[index]
        city.type = 5 if case % 3 == 0 else case % 10
        vector = -1 if case % 2 else (index + 4) % 80
        if case >= 80:
            # Include full garrisons, partial city corners, hostile ports, capture,
            # vectors still in transit, friendly arrivals and lost destinations.
            for i in range(6):
                c = world.cities[i]
                c.owner = side
                c.remaining = (1, 1, 1, 1, 2 + case % 6, -1)[i]
                c.type = 5 if i == 1 else 3
                c.vector = (case + i) % 2
                target = world.cities[(i + case) % 7]
                c.vx, c.vy = target.x, target.y
                if i == 0 and case % 4 == 0:
                    c.vector, c.vx, c.vy = 1, 101, 149
            center = world.cities[0 if case % 2 == 0 else 1]
            tx, ty = center.x, center.y
            if center.type == 5:
                tx += world.dx[center.port]
                ty += world.dy[center.port]
            for i in range(case % 35):
                pool[i].x, pool[i].y = tx + (i // 8 % 2), ty + (i // 16)
                pool[i].owner = side
            for i in range(48, 56):
                u = pool[i]
                u.owner = side if i % 3 else (side+1) % 8
                u.x, u.y = -1, -1
                u.destination_x = (0, 1, 2, 6, 7)[i % 5]
                u.destination_y = 100 + (i % 2)
        trace.group = f"production {case}, city {index}, type {city.type}, side {side}, vector {vector}"
        trace.write(cities, bytes(world.cities))
        trace.write(serials, bytes(world.serials))
        trace.write(upkeep, bytes(world.upkeep))
        trace.write(0, bytes(world.dx) + bytes(world.dy), port_seg)
        trace.write(corners, bytes(world.tx) + bytes(world.ty))
        trace.write(dialog, words((world.dialog,)))
        trace.write(player, words((side,)))
        trace.write(high, words((world.high,)))
        trace.write(group, bytes(32))
        trace.write(0, bytes(pool), army_seg)
        trace.write(0x42, bytes(tiles), map_seg)
        if case < 80:
            result = lib.w1_produce_city_unit(ct.byref(world), index, city.x, city.y, vector)
            off = ct.addressof(result.contents) - ct.addressof(pool) if result else 0
            trace.command(6, *produce, 8, words((index, city.x, city.y, vector)))
            trace.checks.append((trace.group + " produced army", words((off, bool(result)))))
        else:
            trace.invoke(advance, (), lib.w1_advance_city_production(ct.byref(world)))
        trace.expect(cities, bytes(world.cities))
        trace.expect(serials, bytes(world.serials))
        trace.expect(upkeep, bytes(world.upkeep))
        trace.expect(dialog, words((world.dialog,)))
        trace.expect(high, words((world.high,)))
        trace.expect_pool_pointers(group, army_seg, [ct.addressof(p.contents) - ct.addressof(pool) if p else None for p in world.found])
        trace.expect(0, bytes(pool), army_seg)
        trace.expect(0x42, bytes(tiles), map_seg)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 80 production calls and 80 complete city-turn calls passed {len(trace.checks)} comparisons")

class CityRoutes(ct.Structure):
    _fields_ = [("destination", I), ("sources", I * 4), ("departing", I * 2), ("arriving", (I * 2) * 4)]


def compare_review_routes(lib, dosbox, research):
    lib.w1_find_initial_vector_dialog_city.argtypes = [ct.POINTER(Production), I, I]
    lib.w1_find_initial_vector_dialog_city.restype = I
    lib.w1_collect_vector_review_routes.argtypes = [ct.POINTER(Production), I, ct.POINTER(CityRoutes)]
    lib.w1_collect_vector_review_routes.restype = None
    trace = Trace()
    for case in range(40):
        world, pool, routes = Production(), (Army * 30)(), CityRoutes()
        world.player, world.pool, world.high = 3, pool, len(pool)
        for i, city in enumerate(world.cities):
            city.x, city.y = i, 60
            city.owner = 3 if i % 2 == 0 and case else 15
        reviewed = world.cities[20]
        reviewed.vector, reviewed.remaining = int(case % 2 == 0), case % 3
        reviewed.vx, reviewed.vy = (200 if case % 7 == 0 else 30), 60
        for i in range(case % 7):
            city = world.cities[40 + i]
            city.vector, city.vx, city.vy = 1, reviewed.x, reviewed.y
        for i, unit in enumerate(pool):
            unit.owner, unit.type = (3 if i % 5 else 1), i % 12
            unit.home_city = 20 if i % 4 < 2 else 40 + i % 7
            unit.destination_x = 30 if unit.home_city == 20 else 20
            unit.destination_y = 99 + i % 4
        trace.group = f"production review {case}"
        trace.write(0x4632, bytes(world.cities))
        trace.write(0, bytes(pool), 0x9358)
        trace.write(0xacc8, words([world.high]))
        trace.write(0x7ea6, words([world.player]))
        x, y = case + 1, 60 - case % 8
        trace.write(0xaf00, words([x]))
        trace.write(0xaf04, words([y]))
        nearest = lib.w1_find_initial_vector_dialog_city(ct.byref(world), x, y)
        trace.invoke((0x100c, 0x0dda), [], int(nearest >= 0))
        trace.expect(0xa07c, words([nearest]))
        trace.write(0xa07c, words([20]))
        lib.w1_collect_vector_review_routes(ct.byref(world), 20, ct.byref(routes))
        trace.invoke((0x100c, 0x000c), [], 1)
        trace.expect(0xa08e, words([routes.destination]))
        trace.expect(0xa09a, bytes(routes.sources))
        trace.expect(0xa072, bytes(routes.departing))
        trace.expect(0xa07e, bytes(routes.arriving))
    trace.execute(dosbox, research, "retail-2.10")
    print(f"Retail production review: 40 nearest-city and route tables passed {len(trace.checks)} comparisons.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--research", required=True, type=Path)
    args = parser.parse_args()
    if ct.sizeof(City) != 100: raise ValueError("Wrong DOS city layout")
    lib = ct.CDLL(str(args.library.resolve()))
    lib.w1_produce_city_unit.argtypes = [ct.POINTER(Production), I, I, I, I]
    lib.w1_produce_city_unit.restype = AP
    lib.w1_advance_city_production.argtypes = [ct.POINTER(Production)]
    lib.w1_advance_city_production.restype = I
    compare_review_routes(lib, args.dosbox.resolve(), args.research.resolve())
    for edition in LAYOUT:
        replay(lib, edition, args.dosbox.resolve(), args.research.resolve())

if __name__ == "__main__":
    main()
