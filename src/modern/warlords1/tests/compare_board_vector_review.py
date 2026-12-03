"""Replay the original retail L production review and its strategic requests."""

import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_board_options import prepare, write_entry
from compare_city_orders import address, event
from compare_endgame import hook
from compare_gameplay import words
from compare_production import City
from compare_saves import LAYOUT


RETAIL = "retail-2.10"
DEMO = "demo-1.02"
CITY_TABLE, PLAYER = 0x4632, 0x7EA6
REVIEW_CITY, DESTINATION_CITY = 0xA07C, 0xA076
CHOSEN_UNIT, PICK_DESTINATION = 0xA07A, 0x3C00
MODAL, DESCRIPTOR = 0xB94, 0x1A8A
BUTTONS = 0x140E


def load_board(trace, edition):
    load, _, filename, *_ = LAYOUT[edition]
    trace.write(filename, b"BOARD.SAV\0")
    trace.invoke(load, [], 1)


def save_board(trace, edition, label_bytes, name):
    _, save, filename, slot, label, *_ = LAYOUT[edition]
    trace.write(slot, words([0]))
    trace.write(label, label_bytes)
    trace.write(filename, name.encode("ascii") + b"\0")
    trace.invoke(save, [], 1)


def compare_demo(research, dosbox, data):
    trace, keyboard, _ = prepare(research, dosbox, DEMO)
    load_board(trace, DEMO)
    trace.write(0x958, words([1]))
    trace.write(0x20C8, bytes(2))
    trace.write(0x960, bytes(2))
    trace.group = "plain L in the demo"
    trace.capture("controls before", 0x9330, 2)
    for key in "lL":
        event(trace, keyboard, [ord(key), 0])
        trace.expect(0x960, bytes(2))
    trace.capture("controls after", 0x9330, 2)
    save_board(trace, DEMO, data[:16], "AFTER.SAV")
    out = trace.execute(dosbox, research, DEMO, files={"BOARD.SAV": data}, output_files=["AFTER.SAV"])
    assert trace.captures["controls before"] == trace.captures["controls after"]
    assert out["AFTER.SAV"] == data
    print(f"Demo L leaves the board and all {len(data):,} save bytes unchanged.")


def prepare_review(research, dosbox):
    trace, keyboard, image = prepare(research, dosbox, RETAIL)
    for entry in ("17f0:04c6", "17f0:0486", "169c:004c", "1888:0fca", "1312:0ed8", "1a12:0214",
                  "34b7:0370", "3587:020e", "34ef:023a", "34ef:0070", "34ef:0000", "3435:01e6",
                  "200c:0be4", "200c:0d7c", "2e41:032c", "2f0e:11e4", "16c7:0150"):
        write_entry(trace, entry, b"\xb8\x01\x00\xcb")
    trace.pointer(0xA6B0, 0x570)
    trace.write(0x570, b"\xcb")
    hook(trace, "3552:000c", """
        push bp; mov bp,sp; push si; mov si,[bp+8];
        mov ax,[si]; mov [0x582],ax; mov ax,[si+2]; mov [0x584],ax;
        mov ax,[si+4]; mov [0x586],ax; mov ax,[si+6]; mov [0x588],ax;
        mov ax,1; pop si; pop bp; .byte 0xcb
    """)
    seg, offset = address("1312:23b8")
    pos = struct.unpack_from("<H", image, 8)[0] * 16 + seg * 16 + offset
    write_entry(trace, "1312:23b8", image[pos:pos + 4])
    return trace, keyboard


def compare_retail(research, dosbox, data):
    files = {"BOARD.SAV": data}
    board, _, _ = prepare(research, dosbox, RETAIL)
    load_board(board, RETAIL)
    board.capture("cities", CITY_TABLE, 80 * ct.sizeof(City))
    board.capture("current side", PLAYER, 2)
    board.execute(dosbox, research, RETAIL, files=files)
    cities = (City * 80).from_buffer_copy(board.captures["cities"])
    side = int.from_bytes(board.captures["current side"], "little")
    assert 0 <= side < 8
    owned = [i for i, city in enumerate(cities) if city.owner == side]
    assert owned
    if len(owned) < 2:
        dest = next(i for i, city in enumerate(cities) if city.owner == 15)
        cities[dest].owner = side
        owned = sorted([*owned, dest])
    source, dest = owned[-1], owned[0]
    start, target = cities[source], cities[dest]
    for city in cities:
        if city.vector and (city.vx, city.vy) == (target.x, target.y):
            city.vector = 0
    start.vector, start.vx, start.vy = 1, target.x, target.y
    start.type, start.elapsed, start.remaining = 0, 1, 2
    start.unused26[:10] = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0]
    start.cost[0], start.cost[5], start.unused26[10] = 12, 13, 4

    trace, keyboard = prepare_review(research, dosbox)
    load_board(trace, RETAIL)
    trace.write(CITY_TABLE, bytes(cities))
    gold = 0x20E0 + 20 * side
    trace.write(gold, words([100]))
    trace.write(0xAF00, words([start.x]))
    trace.write(0xAF04, words([start.y]))
    trace.write(0xB8C, words([1]))
    trace.write(0x2A04, bytes(2))
    trace.write(MODAL, bytes(2))
    city_data = CITY_TABLE + 100 * source

    def button(control):
        event(trace, address("1312:11e0"), [control])

    def button_state(index, state):
        trace.expect(BUTTONS + 22 * index + 4, words([state]))

    def production(remaining, vector, funds):
        trace.expect(city_data + City.remaining.offset, bytes([remaining]))
        trace.expect(city_data + City.vector.offset, words([vector, target.x, target.y]))
        trace.expect(gold, words([funds]))

    trace.group = "L rejects the command when the current side has no cities"
    trace.write(PLAYER, words([14]))
    event(trace, keyboard, [ord("L"), 0])
    trace.expect(MODAL, bytes(2))
    trace.expect(REVIEW_CITY, words([-1]))
    trace.write(PLAYER, words([side]))

    trace.group = "L opens production review for the nearest owned city"
    event(trace, keyboard, [ord("L"), 0])
    trace.expect(MODAL, words([1]))
    trace.expect(0x9E74, words([DESCRIPTOR]))
    trace.expect(0x582, words([22, 12, 332, 146]))
    trace.expect(DESCRIPTOR, words([BUTTONS, 0x13BA, 0x1A5E, 0x1A60]))
    trace.expect(REVIEW_CITY, words([source]))
    trace.expect(0xA08E, words([dest]))
    trace.expect(0xA06A, words([0, 5]))
    trace.expect(CHOSEN_UNIT, words([-1]))
    button_state(2, 2)
    button_state(3, 2)
    button_state(7, 1)

    hook(trace, "2f0e:11e4", """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x590],ax;
        mov ax,[bp+8]; mov [0x592],ax; pop bp; .byte 0xcb
    """)
    trace.group = "Loc highlights the existing route while its destination cursor starts at the source"
    event(trace, keyboard, [0x13f, 0])
    button(0x5e)
    trace.expect(0x590, words([dest, 1]))
    trace.expect(DESTINATION_CITY, words([source]))
    button(0x5f)
    trace.expect(0x590, words([dest, 1]))
    button(0x60)
    trace.expect(0x590, words([source, 1]))
    button(0x61)  # Reject a route to the same city and resume review.
    production(2, 1, 100)

    trace.group = "outgoing and incoming rows review their linked cities"
    button(0x69)
    trace.expect(REVIEW_CITY, words([dest]))
    trace.expect(0xA09A, words([source]))
    button(0x65)
    trace.expect(REVIEW_CITY, words([source]))
    button(0x63)
    trace.expect(REVIEW_CITY, words([dest]))
    button(0x64)
    trace.expect(REVIEW_CITY, words([source]))

    trace.group = "F6 allows local ship production and disables Loc"
    event(trace, keyboard, [0x140, 0])
    trace.expect(CHOSEN_UNIT, words([1]))
    button_state(2, 1)
    button_state(3, 2)
    trace.group = "insufficient funds disable both production choices"
    trace.write(gold, words([11]))
    event(trace, keyboard, [0x13F, 0])
    button_state(2, 2)
    button_state(3, 2)
    trace.write(gold, words([100]))
    event(trace, keyboard, [0x140, 0])

    trace.group = "F5 then Prod starts paid production without a route"
    event(trace, keyboard, [0x13F, 0])
    button_state(2, 1)
    button_state(3, 1)
    button(0x5D)
    production(4, 0, 88)

    trace.group = "Loc rejects routing to the source city and preserves production"
    event(trace, keyboard, [0x13F, 0])
    button(0x5E)
    button(0x61)
    trace.expect(PICK_DESTINATION, words([0]))
    production(4, 0, 88)

    trace.group = "Loc, next destination and star create a paid vector order"
    event(trace, keyboard, [0x13F, 0])
    button(0x5E)
    trace.expect(PICK_DESTINATION, words([1]))
    trace.expect(DESTINATION_CITY, words([source]))
    button(0x5F)
    trace.expect(DESTINATION_CITY, words([dest]))
    button(0x61)
    trace.expect(PICK_DESTINATION, words([0]))
    production(4, 1, 76)

    trace.group = "OK returns to the board and retains the vector order"
    button(0x5C)
    trace.expect(MODAL, bytes(2))
    trace.expect(DESCRIPTOR, words([0xDA4, 0xE54, 0xFF0, 0xFEE]))
    production(4, 1, 76)
    save_board(trace, RETAIL, data[:16], "ROUTE.SAV")
    trace.group = "the original save reader restores the vector order and debit"
    trace.write(CITY_TABLE, bytes(cities))
    trace.write(gold, words([100]))
    trace.write(LAYOUT[RETAIL][2], b"ROUTE.SAV\0")
    trace.invoke(LAYOUT[RETAIL][0], [], 1)
    production(4, 1, 76)

    trace.group = "an owned destination with four incoming routes cannot accept a fifth"
    trace.write(city_data + City.vector.offset, words([0]))
    staged = [i for i in range(80) if i not in (source, dest)][:4]
    for i in staged:
        address_of_city = CITY_TABLE + 100 * i
        trace.write(address_of_city + City.owner.offset, bytes([side]))
        trace.write(address_of_city + City.vector.offset, words([1, target.x, target.y]))
    event(trace, keyboard, [ord("l"), 0])
    event(trace, keyboard, [0x13F, 0])
    button(0x5E)
    event(trace, address("200c:0ed8"), [target.x, target.y])
    trace.expect(PICK_DESTINATION, words([0]))
    production(4, 0, 76)
    button(0x5C)
    for i in staged:
        trace.write(CITY_TABLE + 100 * i, bytes(cities[i]))
    trace.write(city_data + City.vector.offset, words([1]))

    trace.group = "Stop clears remaining production and vector flag without a charge"
    event(trace, keyboard, [ord("l"), 0])
    button(0x62)
    production(0, 0, 76)
    button(0x5C)
    save_board(trace, RETAIL, data[:16], "STOP.SAV")
    out = trace.execute(dosbox, research, RETAIL, files=files, output_files=["ROUTE.SAV", "STOP.SAV"])
    assert len(out["ROUTE.SAV"]) == len(out["STOP.SAV"]) == len(data)
    print(f"Retail L on {len(data):,}-byte save: reviewed {source} and {dest}, charged local and vectored production, saved and stopped.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument("demo_save", type=Path)
    parser.add_argument("retail_saves", type=Path, nargs="+")
    args = parser.parse_args()
    compare_demo(args.research, args.dosbox, args.demo_save.read_bytes())
    for path in args.retail_saves:
        compare_retail(args.research, args.dosbox, path.read_bytes())


if __name__ == "__main__":
    main()
