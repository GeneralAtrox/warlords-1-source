"""Replay the original vector arrival input and production icon drawing."""

import argparse
import ctypes as ct
from pathlib import Path
import struct
import random

from compare_board_overlays import Picture

from compare_armies import Army, VERSIONS
from compare_city_orders import address, event
from compare_production import City, Production, LAYOUT as PRODUCTION
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT


def compare(research, dosbox, edition, library=None):
    demo = edition == "demo-1.02"
    if demo:
        poll, hit, key, button, icon = ("1fb6:25ac", "1fb6:2652", "1fb6:26c6", "1fb6:26ec", "1fb6:99c0")
        sample_input, event_reader = "1fb6:e790", "1fb6:da24"
        hide, show, panel = "1000:7222", "1000:71e2", "1fb6:6c00"
        pointer, enabled, button_data = 0x1BA2, 0x3816, 0x3832
        blit, masked, sheet, mask, screen = 0x99C0, 0xAA06, 0x3BC, 0x3DA, 0x7CD4
    else:
        poll, hit, key, button, icon = ("277d:056a", "277d:0610", "277d:0684", "277d:06aa", "2f0e:1196")
        sample_input, event_reader = "352b:003a", "3457:000e"
        hide, show, panel = "17f0:04c6", "17f0:0486", "2d3c:00b8"
        pointer, enabled, button_data = 0x24A8, 0x434A, 0x4366
        blit, masked, sheet, mask, screen = 0xA6B0, 0xB7D8, 0x3FC, 0x41A, 0x880E

    trace = Trace()
    for target in (hide, show, sample_input):
        hook(trace, target, ".byte 0xcb")
    hook(trace, panel, "inc word ptr [0x538]; .byte 0xcb")
    hook(trace, event_reader, """
        push bp; mov bp,sp; push bx; mov bx,[bp+10];
        mov ax,[0x530]; mov ss:[bx],ax;
        mov ax,[0x532]; mov ss:[bx+2],ax;
        pop bx; pop bp; .byte 0xcb
    """)

    def record_draw(location, entry, dest, count):
        code = bytes.fromhex("55 8b ec")
        for i in range(count):
            code += bytes([0x8B, 0x46, 6 + 2 * i, 0xA3]) + words([dest + 2 * i])
        code += bytes.fromhex("5d cb")
        trace.pointer(location, entry)
        trace.write(entry, code)

    record_draw(blit, 0x600, 0x540, 8)
    record_draw(masked, 0x640, 0x550, 11)
    path = research / edition / EDITIONS[edition][0]
    file_offset = LAYOUT[edition][-1]
    sx0, sx1, sy0, sy1, x0, x1, w0, w1 = struct.unpack_from("<8H", path.read_bytes(), file_offset + button_data)
    button_positions = [(sx0, sy0, x0, w0), (sx1, sy1, x1, w1)]

    def expect_button(which, pressed):
        sx, sy, x, width = button_positions[which]
        trace.expect(0x540, words([sheet, sx, sy + pressed * 13, width, 13, screen, x, 183]))

    if library:
        rng = random.Random(42)
        plane = ct.c_uint8 * (80 * 200)
        art = [plane.from_buffer_copy(rng.randbytes(len(plane()))) for _ in range(4)]
        sheet_picture = Picture(640, 200, 80, (ct.POINTER(ct.c_uint8) * 4)(*art))
    for which in (0, 1):
        for pressed in (0, 1):
            trace.group = f"arrival button {which}, pressed {pressed}"
            event(trace, address(button), [which, pressed])
            expect_button(which, pressed)
            if library:
                output = [plane() for _ in range(4)]
                target = Picture(640, 200, 80, (ct.POINTER(ct.c_uint8) * 4)(*output))
                library.w1_draw_vector_arrival_button(ct.byref(target), ct.byref(sheet_picture), which, pressed)
                sx, sy, x, width = button_positions[which]
                for source, actual in zip(art, output):
                    expected = bytearray(len(actual))
                    for dy in range(13):
                        for dx in range(width):
                            col = sx + dx
                            if source[(sy + 13 * pressed + dy) * 80 + col // 8] & (128 >> (col % 8)):
                                col = x + dx
                                expected[(183 + dy) * 80 + col // 8] |= 128 >> (col % 8)
                    assert bytes(actual) == expected

    for palette, unit, x, y in ((0, 0, 44, 12), (1, 5, 192, 55), (2, 9, 23, 146), (3, 15, 398, 121)):
        trace.group = f"city production icon {unit}, palette row {palette}"
        event(trace, address(icon), [0x5610, unit, palette, x, y])
        trace.expect(0x550, words([sheet, palette * 32, unit * 14, 32, 14, 0x5610, x, y,
                                   mask, palette * 32, unit * 14]))

    for x, y, expected in ((47, 183, -1), (48, 183, 1), (95, 195, 1), (96, 195, -1),
                           (519, 183, -1), (520, 183, 0), (615, 195, 0), (616, 195, -1),
                           (48, 182, -1), (48, 196, -1), (520, 196, -1)):
        trace.group = f"arrival button point {x},{y}"
        trace.write(pointer, words([x, y]))
        if library:
            assert library.w1_hit_test_vector_arrival_buttons(x, y) == expected
        trace.invoke(address(hit), [], expected)

    for value, expected in ((27, 0), (ord("e"), 0), (ord("E"), 1), (13, 1), (0x153, 1), (0, 1)):
        trace.group = f"arrival key {value:#x}"
        if library:
            assert library.w1_decode_vector_arrival_key(value) == expected
        trace.invoke(address(key), [value], expected)

    events = [(7, 27, 0, 0, 0), (7, ord("e"), 0, 0, 0), (7, 13, 0, 0, 1),
              (2, 0, 48, 183, 1), (4, 0, 520, 183, 0), (2, 0, 96, 195, -1),
              (0, 0, 520, 183, -1), (1, 0, 520, 183, -1), (3, 0, 520, 183, -1),
              (8, 0, 520, 183, -1)]
    for kind, value, x, y, expected in events:
        trace.group = f"arrival event {(kind, value, x, y)}"
        trace.write(0x530, words([kind, value]))
        trace.write(0x538, bytes(2))
        trace.write(0x540, bytes(16))
        trace.write(enabled, words([2]))
        trace.write(pointer, words([x, y]))
        trace.invoke(address(poll), [], expected)
        trace.expect(enabled, words([2 if expected == -1 else expected]))
        trace.expect(0x538, words([int(expected == 0)]))
        if expected == -1:
            trace.expect(0x540, bytes(16))
        else:
            expect_button(expected, 1)
    tile_seg, army_seg, high, side_word = VERSIONS[edition][4:8]
    _, advance, city_table, _, ports_seg, corners, *_ = PRODUCTION[edition]
    deliver = "1fb6:22c8" if demo else "277d:0286"
    blocked = "1fb6:22c4" if demo else "277d:0282"
    city = (City * 80)()
    city[0].x, city[0].y, city[0].owner = 42, 37, 1
    city[0].name[:5] = b"Port\0"
    city[0].type, city[0].port = 5, 0
    trace.write(side_word, words([1]))
    trace.write(0, bytes(13 * 4), ports_seg)
    trace.write(corners, words([0, 1, 0, 1, 0, 0, 1, 1]))
    trace.group = "the blocked-production callback returns without changing the pending order"
    trace.invoke(address(blocked), [], 1)

    def army_at(point, owner):
        unit = Army()
        unit.x, unit.y = point
        unit.owner, unit.type = owner, 5
        unit.destination_x = unit.destination_y = -1
        return unit

    for kind, locations, owner, unit_type, expected in (
        ("hostile ship at port", [(42, 37)], 2, 5, 1),
        ("full friendly port", [(42, 37)] * 8, 1, 5, 0),
        ("full land city", [(x, y) for x in (42, 43) for y in (37, 38) for _ in range(8)], 1, 0, 1),
    ):
        trace.group = kind
        city[0].type, city[0].remaining = unit_type, 1
        trace.write(city_table, bytes(city))
        trace.write(high, words([len(locations)]))
        pool = b"".join(bytes(army_at(point, owner)) for point in locations)
        trace.write(0, pool, army_seg)
        for x, y in set(locations):
            trace.write(0x42 + 2 * (109 * y + x), words([0x0800 | (owner << 7)]), tile_seg)
        trace.invoke(advance, [], 1)
        trace.expect(city_table + City.remaining.offset, bytes([expected]))
        trace.expect(high, words([len(locations)]))
        trace.expect(0, pool, army_seg)

    graphics = ("1000:5c1c", "1fb6:7f28", "1000:5cb8", "1fb6:6b48", "1fb6:e386", "1fb6:eff6", "1fb6:ee4e") if demo else (
        "16c7:0150", "2e41:032c", "16c7:01ec", "2d3c:0000", "34b7:0370", "3587:02e0", "3587:0138"
    )
    for entry in graphics:
        hook(trace, entry, ".byte 0xcb")
    caption = "1fb6:57e4" if demo else "2b32:0632"
    hook(trace, caption, "push bp; mov bp,sp; push bx; mov bx,[bp+12]; mov byte ptr ss:[bx],0; pop bx; pop bp; .byte 0xcb")
    # Count synthesized events as a proxy for the number of actual notices.
    hook(trace, event_reader, """
        push bp; mov bp,sp; push bx; mov bx,[bp+10];
        inc word ptr [0x534]; mov word ptr ss:[bx],7;
        mov ax,[0x532]; mov ss:[bx+2],ax;
        pop bx; pop bp; .byte 0xcb
    """)
    point = (42, 37)
    city[0].remaining = 0
    trace.write(city_table, bytes(city))
    for automatic, answer, notices in ((0, 27, 1), (0, 13, 2), (1, 13, 0)):
        trace.group = f"two deliveries, mode {automatic}, key {answer}"
        in_transit = [army_at((-1, -1), 1) for _ in range(3)]
        for unit, timer in zip(in_transit, [101, 101, 100]):
            unit.destination_x, unit.destination_y = 0, timer
        if library:
            world = Production()
            pool = (Army * len(in_transit))(*in_transit)
            tiles = (ct.c_uint16 * (109 * 156))()
            world.pool, world.tiles, world.high, world.player = pool, tiles, len(pool), 1
            world.tx[:], world.ty[:] = (0, 1, 0, 1), (0, 0, 1, 1)
            world.cities[0] = city[0]
            delivery = (ct.c_int16 * 3)(len(pool), -1, -1)
            displayed = 0
            show = not automatic
            while library.w1_continue_vector_deliveries(ct.byref(world), ct.byref(delivery), show):
                assert delivery[1] == 1 - displayed and delivery[2] == 0
                assert bool(tiles[109 * point[1] + point[0]] & 0x800) == bool(displayed)
                displayed += 1
                show = library.w1_decode_vector_arrival_key(answer)
            assert displayed == notices and world.dialog == 0
            assert tiles[109 * point[1] + point[0]] == 0x800
        trace.write(high, words([len(in_transit)]))
        trace.write(0, b"".join(bytes(unit) for unit in in_transit), army_seg)
        trace.write(0x532, words([answer, 0]))
        trace.write(0x42 + 2 * (109 * point[1] + point[0]), bytes(2), tile_seg)
        event(trace, address(deliver), [automatic])
        trace.expect(0x534, words([notices]))
        trace.expect(enabled, bytes(2))
        for index, unit in enumerate(in_transit):
            if index < 2:
                unit.x, unit.y = point
                unit.destination_x = unit.destination_y = -1
            else:
                unit.destination_y = 101
        expected_pool = b"".join(bytes(unit) for unit in in_transit)
        trace.expect(0, expected_pool, army_seg)
        if library:
            assert bytes(pool) == expected_pool
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 42 original arrival input, delivery, blocked production and icon checks matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument('--library', type=Path, help='also compare the rebuilt gameplay library')
    args = parser.parse_args()
    library = ct.CDLL(str(args.library.resolve())) if args.library else None
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition, library)


if __name__ == "__main__":
    main()
