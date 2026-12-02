"""Compare the original human Build and Raze menus, including the confirmation callbacks."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, VERSIONS
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import LAYOUT as PRODUCTION
from compare_saves import SavedGame
from compare_world_start import extract


class Order(ct.Structure):
    _fields_ = [("action", ct.c_int)] + [(n, ct.c_int16) for n in ("x", "y", "city", "price")]


def original_commands(trace, edition):
    if edition == "demo-1.02":
        controls = "1fb6:5b74 1fb6:5cb6 1fb6:9b0c 1fb6:9b2a"
        display = "1000:4086 1fb6:6c00 1000:4388 1000:8f24"
    else:
        controls = "2c41:0002 2c41:0144 3043:0000 3043:009a"
        display = """1312:2016 2d3c:00b8 1312:2322 1a12:0214 1312:20d8
                     17f0:04c6 2d3c:083a 1000:059c 17f0:0486 16c7:0150 39e5:24c2"""
        # Disable only the optional ruin illustration.
        trace.command(1, *address("11a6:067c"), 4, bytes.fromhex("b8 00 00 cb"))
    for target in display.split():
        trace.command(1, *address(target), 4, bytes.fromhex("b8 01 00 cb"))
    return [address(target) for target in controls.split()]


def compare(args, lib, edition):
    demo = int(edition == "demo-1.02")
    ref = args.research / edition / EDITIONS[edition][0]
    tables = extract(ref)[1]
    pos = tables.index(b"W1CITYAI") + 10
    prices = (ct.c_int16 * 11).from_buffer_copy(tables[pos:])
    terrain = (ct.c_int16 * 128)()
    terrain[2], terrain[10], terrain[12], terrain[86] = 9, 7, 11, 10
    _, _, _, _, map_seg, army_seg, _, side_addr, *_ = VERSIONS[edition]
    city_addr = PRODUCTION[edition][2]
    players = 0x17da if demo else 0x20de
    leader = 0xa56a if demo else 0xb2e2
    trace = Trace()
    build, buy, raze, destroy = original_commands(trace, edition)
    trace.write(0x2fc6 if demo else 0x3934, bytes(terrain))
    outcomes = set()
    for case in range(160):
        game, order, unit = SavedGame(), Order(), Army()
        tiles = (ct.c_uint16 * (109 * 156))()
        world = game.prod
        world.tiles = tiles
        side = case // 20
        variant = case % 20
        world.player = side
        for i, city in enumerate(world.cities):
            city.x, city.y, city.owner = 3 + 8 * (i % 10), 4 + 12 * (i // 10), 15
        index = 35
        origin = world.cities[index]
        for i in (4, 5, index):
            world.cities[i].owner = side
        origin.defense, origin.income = case % 10, 13
        game.income[side], game.city_counts[side] = 45, 3
        dx, dy = side % 2, side // 2 % 2
        unit.x, unit.y = origin.x + dx, origin.y + dy
        ground = 10 if variant in (1, 2, 11) else 12 if variant in (4, 12) else 2 if variant in (14, 15, 19) else 86
        tile_owner = 15 if variant == 13 else side
        loc = unit.y * 109 + unit.x
        tiles[loc] = ground | (tile_owner << 7) | 0xb800
        if variant == 3:
            origin.defense = 10
        if variant == 6:
            origin.owner = 15
        cost = prices[origin.defense + 1] if ground == 86 and origin.defense < 10 else 100
        funds = cost - int(variant in (2, 5))
        struct.pack_into("<h", game.players, side * 20 + 2, funds)
        dest = world.cities[4]
        dest.vector, dest.vx, dest.vy, dest.remaining = 1, origin.x, origin.y, 2
        trace.group = f"human construction {case}"
        trace.write(0x42, bytes(tiles), map_seg)
        trace.write(0, bytes(unit), army_seg)
        trace.write(city_addr, bytes(world.cities))
        trace.write(players, bytes(game.players))
        trace.write(0x17aa if demo else 0x20ae, bytes(game.city_counts))
        trace.write(0x17ca if demo else 0x20ce, bytes(game.income))
        trace.write(0xaa2e if demo else 0xb804, bytes(game.dip.hostility))
        trace.write(side_addr, words([side]))
        active = None if variant in (0, 10) else ct.byref(unit)
        if active is None:
            trace.write(leader, bytes(4))
        else:
            trace.command(0x10b, army_seg, leader, 0)
        if variant < 10:
            status = lib.w1_offer_construction(ct.byref(order), ct.byref(game), active, terrain, prices)
            trace.invoke(build, [], int(status == 0 or active is None))
            if order.action:
                trace.expect(0x9530 if demo else 0xa338, words([order.price]))
                if variant != 9:
                    event(trace, buy)
                    lib.w1_build_fortification(ct.byref(order), ct.byref(game))
        else:
            status = lib.w1_offer_razing(ct.byref(order), demo, ct.byref(game), active, terrain)
            trace.invoke(raze, [], int(status == 0))
            if order.action and variant not in (18, 19):
                event(trace, destroy, [unit.x, unit.y, terrain[ground]])
                lib.w1_raze_fortification(ct.byref(order), demo, ct.byref(game))
        outcomes.add(status)
        trace.expect(0x42, bytes(tiles), map_seg)
        trace.expect(city_addr, bytes(world.cities))
        trace.expect(players, bytes(game.players))
        trace.expect(0x17aa if demo else 0x20ae, bytes(game.city_counts))
        trace.expect(0x17ca if demo else 0x20ce, bytes(game.income))
        trace.expect(0xaa2e if demo else 0xb804, bytes(game.dip.hostility))
    assert {0, 1, 2, 3, 5, 6} <= outcomes
    assert (7 if demo else 4) in outcomes
    trace.execute(args.dosbox, args.research, edition)
    print(f"{edition}: 160 human construction and razing sessions, {len(trace.checks)} state checks matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--research", required=True, type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    args = parser.parse_args()
    args.research, args.dosbox = args.research.resolve(), args.dosbox.resolve()
    library = ct.CDLL(str(args.library.resolve()))
    for edition in EDITIONS:
        compare(args, library, edition)
