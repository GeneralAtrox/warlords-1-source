"""Run the original Search command and the movement and temple routines it calls."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_armies import AP, Army, I, VERSIONS
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_inventory import LAYOUT as INVENTORY
from compare_player_orders import Orders, Rules
from compare_saves import SavedGame


class Search(ct.Structure):
    _fields_ = [("site", I), ("blessed", I)]


def search_entries(trace, edition):
    if edition == "demo-1.02":
        code = "1fb6:9dc0 1fb6:a86f 1fb6:b2d5"
        output = "1000:4086 1fb6:6c00"
        formatter = "2fac:75f0"
    else:
        code = "307e:000c 307e:0ad5 307e:153b"
        output = "1312:2016 2d3c:00b8"
        formatter = "39e5:24c2"
    for target in output.split():
        trace.command(1, *address(target), 4, bytes.fromhex("b8 01 00 cb"))
    # Capture the format string and first value passed to the original message.
    logger = bytes.fromhex("55 89 e5 8b 46 08 a3 2c 06 8b 46 0a a3 2e 06 5d cb")
    trace.command(1, *address(formatter), len(logger), logger)
    return [address(entry) for entry in code.split()]


def set_army_pointer(trace, segment, location, index):
    if index is None:
        trace.write(location, bytes(4))
    else:
        trace.command(0x10b, segment, location, index * ct.sizeof(Army))


def compare(lib, edition, research, dosbox):
    demo = edition == "demo-1.02"
    tile_seg, army_seg, high, _, _, group, moves, active, slots, _ = VERSIONS[edition][4:]
    _, _, items, sites, count, ids, names, *_ = INVENTORY[edition]
    hero_ptr = 0xa546 if demo else 0xb2b6
    formats = (0x6e9c, 0x6ed8, 0x6f14) if demo else (0x79ca, 0x7a06, 0x7a42)
    trace = Trace()
    search, bless, spend = search_entries(trace, edition)
    rules = Rules()
    rules.terrain[17] = 11
    trace.write(0x2fc6 if demo else 0x3934, bytes(rules.terrain))
    for case in range(192):
        game, order, output = SavedGame(), Orders(), Search()
        pool, tiles = (Army * 8)(), (ct.c_uint16 * (109 * 156))()
        game.prod.pool, game.prod.tiles, game.prod.high = pool, tiles, len(pool)
        order.game, order.rules, order.edition = ct.pointer(game), ct.pointer(rules), int(demo)
        site = (0, 2, 5, 6, 7, 19)[case % 6]
        team = case % 4 != 0
        hero = 1 if case % 3 != 1 else None
        x, y = 11, 23
        for i, unit in enumerate(pool):
            unit.x, unit.y, unit.owner = x, y, 3
            unit.moves = (case + i) % 18
            unit.strength = (case // 2 + i) % 12
            unit.flags = (case * 9 + i * 7) & 255
        leader = None if case % 24 == 14 else 0
        order.selection.leader = ct.pointer(pool[0]) if leader is not None else AP()
        order.selection.group = int(team)
        order.selection.moves = game.moves = (case * 3) % 20
        if hero is not None: order.hero = ct.pointer(pool[hero])
        set_army_pointer(trace, army_seg, active, leader)
        set_army_pointer(trace, army_seg, hero_ptr, hero)
        for i in range(8):
            in_group = i < 2 or (i + case) % 3 != 0
            if in_group: order.selection.slot[i] = ct.pointer(pool[i])
            set_army_pointer(trace, army_seg, slots + i*4, i if in_group else None)
        trace.write(group, words([team]))
        trace.write(moves, words([order.selection.moves]))
        trace.write(high, words([len(pool)]))
        trace.write(0, bytes(pool), army_seg)
        tile = 17 if case % 7 < 5 else 1
        if case % 2: tile |= 0x8000
        tiles[109*y+x] = tile
        trace.write(0x42 + 2*(109*y+x), words([tile]), tile_seg)
        spot = game.inv.sites[site]
        spot.x, spot.y, spot.type = (x+1 if case % 9 == 0 else x), y, 3
        for i, item in enumerate(game.inv.items):
            item.location, item.x, item.y = 1, x if i % 4 == case % 5 else x+1, y
        trace.write(sites, bytes(game.inv.sites))
        trace.write(items, bytes(game.inv.items))
        trace.write(count, words([0]))
        trace.write(ids, bytes(100))
        trace.write(names, bytes(100))
        trace.group = f"search {case}"
        if case < 96:
            result = lib.w1_search_player_tile(ct.byref(order), ct.byref(output))
            trace.invoke(search, [], int(result in (2, 3)))
            if result == 3:
                trace.expect(0x62c, words([formats[min(2, output.blessed)]]))
                if output.blessed > 1: trace.expect(0x62e, words([output.blessed]))
            if result == 2:
                found = game.inv.objects
                trace.expect(count, words([found.count]))
                trace.expect(ids, bytes(found.ids))
                trace.expect(names, words(items + 30*found.ids[i] if i < found.count else 0 for i in range(50)))
        elif case < 144:
            # Supply a valid leader to the direct temple entry.
            order.selection.leader = ct.pointer(pool[0])
            set_army_pointer(trace, army_seg, active, 0)
            awarded = lib.w1_bless_selected_armies(ct.byref(order.selection), site)
            trace.invoke(bless, [site], 1)
            trace.expect(0x62c, words([formats[min(2, awarded)]]))
            if awarded > 1: trace.expect(0x62e, words([awarded]))
        else:
            order.selection.leader = ct.pointer(pool[0])
            set_army_pointer(trace, army_seg, active, 0)
            cost = (0, 1, 4, 20, 40)[case % 5]
            lib.w1_spend_search_movement(ct.byref(order.selection), order.hero, cost)
            trace.invoke(spend, [int(hero is not None), cost], 1)
        trace.expect(0, bytes(pool), army_seg)
        trace.expect(moves, words([order.selection.moves]))
        trace.expect(sites, bytes(game.inv.sites))
        trace.expect(items, bytes(game.inv.items))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 96 player searches, 48 blessings and 48 movement charges matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("library", "research", "dosbox"):
        parser.add_argument(arg, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for ed in EDITIONS: compare(library, ed, args.research, args.dosbox)
