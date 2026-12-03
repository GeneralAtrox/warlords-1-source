"""Compare the three library messages, dice and movement against each original Search entry."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import AP, Army, VERSIONS
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_inventory import LAYOUT as INVENTORY
from compare_player_orders import Orders, Rules
from compare_player_search import set_army_pointer
from compare_saves import SavedGame
from compare_world_start import extract
from prepare_scenario import load_module


def seeds():
    # Exercise each one-past-the-table result of the original floating-point dice.
    mask = 0xffffffff
    inverse = pow(214013, -1, 1 << 32)
    last = 0x7fff0000
    exceptional = {(last - 2531011) * inverse & mask}
    for previous in (0x0100, 0x4000, 0x6000):
        for low in range(65536):
            middle = ((last + low - 2531011) * inverse) & mask
            if (middle >> 16 & 0x7fff) // 0x100 == previous // 0x100:
                exceptional.add(((middle - 2531011) * inverse) & mask)
                break
    assert len(exceptional) == 4
    generator = random.Random(210102)
    return [generator.getrandbits(32) for _ in range(256)] + sorted(exceptional)


def compare(lib, research, dosbox, edition):
    demo = edition == "demo-1.02"
    source = research / edition / EDITIONS[edition][0]
    tables = extract(source)[1]
    tag = tables.rindex(b"W1LIBTXT")
    length, = struct.unpack_from("<H", tables, tag + 8)
    text = (ct.c_char * length).from_buffer_copy(tables, tag + 10)
    ds = 0x3f8f0 if demo else 0x44c00
    image = load_module(source.read_bytes())[ds:]
    saying_pointers = struct.unpack_from("<13H", image, 0x6cec if demo else 0x781a)
    intro = (0x6f56, 0x6f73) if demo else (0x7a84, 0x7aa1)
    buffer = 0x9fac if demo else 0xad0e
    search = address("1fb6:9dc0" if demo else "307e:000c")
    direct = address("1fb6:aa7a" if demo else "307e:0ce0")
    print_entry = address("1000:4086" if demo else "1312:2016")
    wait_entry = address("1fb6:6c00" if demo else "2d3c:00b8")
    # Intercept display only. Keep the last three near-string pointers and count
    # waits. Formatting, the original dice and the Search-to-library call run intact.
    record = bytes.fromhex("55 89 e5 50 a1 26 06 a3 24 06 a1 28 06 a3 26 06 "
                           "8b 46 06 a3 28 06 58 5d cb")
    trace = Trace()
    trace.command(1, *print_entry, len(record), record)
    trace.command(1, *wait_entry, 5, bytes.fromhex("ff 06 2a 06 cb"))
    map_seg, army_seg, high, _, _, group, moves, leader, _, view = VERSIONS[edition][4:]
    item_offset, site_offset = INVENTORY[edition][2:4]
    game, rules, orders = SavedGame(), Rules(), Orders()
    army, tiles = (Army * 2)(), (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles, game.prod.high = army, tiles, 2
    orders.edition, orders.game, orders.rules = int(demo), ct.pointer(game), ct.pointer(rules)
    rules.terrain[17] = 11
    trace.write(0x2fc6 if demo else 0x3934, bytes(rules.terrain))
    trace.write(high, words([2]))
    for i, unit in enumerate(army):
        unit.x, unit.y, unit.type = 5, 6, 15 if i == 0 else 1
    library = game.inv.sites[3]
    library.x, library.y, library.type = 5, 6, 1
    tiles[6*109+5] = 17
    trace.write(0x42 + 2*(6*109+5), words([17]), map_seg)
    orders.selection.leader = orders.hero = ct.pointer(army[0])
    set_army_pointer(trace, army_seg, leader, 0)
    set_army_pointer(trace, army_seg, 0xa546 if demo else 0xb2b6, 0)
    for i, site in enumerate(game.inv.sites):
        site.name = f"Site {i}".encode()
        site.reserved[1] = i % 10
    trace.write(site_offset, bytes(game.inv.sites))
    game.alive[0] = 1
    trace.write(0x1a1e if demo else 0x2322, bytes(game.alive))
    # Make the rare thirteenth saying read from a known live city/serial record.
    raw = game.prod.serials if demo else game.prod.cities
    ct.memmove(ct.addressof(raw) + 0x6564 - (0x612a if demo else 0x4632), b"edge\0", 5)
    trace.write(0x6564, b"edge\0")
    categories, choices, locations = set(), set(), set()
    for number, seed in enumerate(seeds()):
        for i, item in enumerate(game.inv.items):
            item.name, item.location = f"Artifact {i}".encode(), (i + number) % 4
            item.carrier, item.x, item.y = (i + number) % 40, 108, 155
        trace.write(item_offset, bytes(game.inv.items))
        game.view.x, game.view.y = number * 29 % 109, number * 37 % 156
        trace.write(view[0], words([game.view.x]))
        trace.write(view[1], words([game.view.y]))
        army[0].moves, army[1].moves = 1 + number % 12, 18
        orders.selection.group, orders.selection.moves = number % 2, 7
        trace.write(group, words([orders.selection.group]))
        trace.write(moves, words([orders.selection.moves]))
        trace.write(0, bytes(army), army_seg)
        trace.write(0x624, bytes(8))
        state = ct.c_uint32(seed)
        trace.write(EDITIONS[edition][-1], bytes(state))
        orders.rng = ct.pointer(state)
        sample = ct.c_uint32(seed)
        category = lib.w1_dice(ct.byref(sample), 1, 3, 0)
        categories.add(category)
        last = buffer
        if category <= 3:
            sides, bonus = [(12, -1), (14, -1), (32, 7)][category - 1]
            index = lib.w1_dice(ct.byref(sample), 1, sides, bonus)
            choices.add((category, index))
            if category == 1: last = saying_pointers[index]
            if category == 2 and index < 14: locations.add(game.inv.items[index].location)
        message = ct.create_string_buffer(96)
        wait = lib.w1_search_library(ct.byref(orders), text, message)
        trace.group = f"library case {number}, category {category}"
        trace.invoke(search if number % 2 else direct, [], 1)
        trace.expect(0x624, words([*intro, last, wait]) if category <= 3 else words([0, *intro, wait]))
        if category <= 3: trace.expect(last, message.value + b"\0")
        trace.expect(0, bytes(army), army_seg)
        trace.expect(moves, words([orders.selection.moves]))
        trace.expect(EDITIONS[edition][-1], bytes(state))
    assert categories == {1, 2, 3, 4} and locations == {0, 1, 2, 3}
    assert all((category, index) in choices for category, index in [(1, 12), (2, 14), (3, 40)])
    trace.execute(dosbox, research, edition)
    print(f"{edition}: {len(seeds())} library visits matched original messages, movement and RNG.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        compare(lib, args.research, args.dosbox, edition)
