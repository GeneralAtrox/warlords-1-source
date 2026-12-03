"""Check original army selection, cursor actions, sprite calls and battle timer services."""

import argparse
from pathlib import Path
import struct

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT
from compare_terrain_view import addresses


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        action, cursor_picture, marker, point, sprite, bios = (
            "1fb6:b8aa", "1000:6fe6", "1000:8a4a", "1fb6:e3b4", "1fb6:e442", "2fac:7f2e")
        action_seg, role, marker_words, context, gfx = (0x878E, 0x77F8, 0x267E, 0xA0C6, 0x7BD8)
        point_slot, copy_slot, mask_slot, sprite_tmp, mask_tmp = (0xBEB0, 0x99C0, 0xAA06, 0x7AFC, 0x7B1A)
        hide, show = "1000:7222", "1000:71e2"
    else:
        action, cursor_picture, marker, point, sprite, bios = (
            "31e1:04e0", "17f0:028a", "19d8:001a", "34ef:001e", "34ef:00ac", "39e5:2ef2")
        action_seg, role, marker_words, context, gfx = (0x92BA, 0x8326, 0x2FE8, 0xAE2E, 0x8712)
        point_slot, copy_slot, mask_slot, sprite_tmp, mask_tmp = (0xCC84, 0xA6B0, 0xB7D8, 0x862E, 0x864C)
        hide, show = "17f0:04c6", "17f0:0486"

    if demo:
        direction, cursor_shape, notice_cursor_shape, direction_table = "1fb6:b87a", "1fb6:b408", "1fb6:b8e4", 0x78D2
    else:
        direction, cursor_shape, notice_cursor_shape, direction_table = "31e1:04b0", "31e1:003e", "31e1:051a", 0x8400

    trace = Trace()
    for entry in (hide, show):
        hook(trace, entry, ".byte 0xcb")
    hook(trace, cursor_picture, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x500],ax;
        inc word ptr [0x502]; pop bp; .byte 0xcb
    """)
    trace.write(role, words([0]))
    trace.write(0x500, bytes(4))
    for style, mode, old_icon, count in ((0, 999, 0, 0), (6, 2, role + 2 + 12 * 6, 1),
                                          (6, 7, role + 2 + 12 * 6, 1), (3, 11, role + 2 + 12 * 3, 2)):
        trace.group = f"cursor style {style}, command panel action {mode}"
        trace.invoke(address(action), [style, mode], 1)
        trace.expect(0xBC14, words([mode]), action_seg)
        trace.expect(role, words([style]))
        trace.expect(0x500, words([old_icon, count]))

    trace.group = "resolve attack fallback directions using the original cursor table"
    directions = [8, 0, 1, 2, 3, 4, 5, 6, 7, 8, 8]
    trace.expect(direction_table, words(directions))
    sector_pointer = 0x886A if demo else 0x93A4
    trace.write(0, words([0]), sector_pointer)
    for style, expected in enumerate(directions + [8, 8, 8, 8]):
        trace.write(role, words([style]))
        trace.invoke(address(cursor_shape), [], style)
        trace.invoke(address(notice_cursor_shape), [], style)
        trace.invoke(address(direction), [], expected)
    trace.write(role, words([0xFFFF]))
    trace.invoke(address(direction), [], 8)
    trace.write(role, words([12]))
    for attack_sector, expected in enumerate(directions):
        trace.write(0, words([attack_sector]), sector_pointer)
        trace.invoke(address(direction), [], expected)
    trace.write(0, words([0]), sector_pointer)

    trace.group = "record marker position, type and color without changing animation state"
    trace.write(marker_words, words([0, 27, 0, 0, 0]))
    event(trace, address(marker), [68, 99, 2, 14])
    trace.expect(marker_words, words([2, 27, 14, 68, 99]))

    def append_callback(pointer_location, code_location, output, size):
        # Store consecutive far-call argument blocks in DGROUP.
        code = bytes.fromhex("55 8b ec 53 8b 1e") + words([output])
        for i in range(size):
            code += bytes([0x8B, 0x46, 6 + 2 * i, 0x89, 0x47, 2 * i])
        code += bytes([0x83, 0xC3, 2 * size, 0x89, 0x1E]) + words([output])
        code += bytes.fromhex("5b 5d cb")
        trace.pointer(pointer_location, code_location)
        trace.write(code_location, code)

    setup, *_ = addresses(demo)
    event(trace, setup, [1])
    source, mask, shape, drawing_context, target = (0x560, 0x590, 0x5C0, 0x5E0, 0x620)
    trace.write(context, words([drawing_context]))
    trace.write(drawing_context, words([target, 11, 7]))
    trace.write(drawing_context + 0x3A, words([13]))
    append_callback(point_slot, 0x680, 0x520, 4)
    append_callback(copy_slot, 0x6B0, 0x522, 8)
    append_callback(mask_slot, 0x720, 0x524, 11)
    trace.group = "context point applies the picture origin and ink"
    trace.write(0x520, words([0x850]))
    event(trace, address(point), [9, 12])
    trace.expect(0x520, words([0x858]))
    trace.expect(0x850, words([target, 20, 19, 13]))

    trace.write(shape, words([8, 3, 32, 14]))
    trace.write(mask + 24, b"\x01")
    for planar in (0, 1):
        trace.group = f"battle sprite uses aligned temporary pictures, planar={planar}"
        trace.write(gfx, words([planar]))
        trace.write(0x522, words([0x850, 0x890]))
        event(trace, address(sprite), [source, shape, 12, 15, mask, 4, 2])
        copies = [source, 8, 3, 32, 14, sprite_tmp, 7, 0]
        if planar:
            copies.extend([mask, 4, 2, 32, 14, mask_tmp, 7, 0])
        trace.expect(0x522, words([0x850 + 2 * len(copies), 0x890 + 22]))
        trace.expect(0x850, words(copies))
        trace.expect(0x890, words([sprite_tmp, 0, 0, 62, 14, target, 16, 22, mask_tmp if planar else 0, 0, 0]))
        trace.expect(sprite_tmp + 24, bytes(1))
        trace.expect(mask_tmp + 24, bytes(1))

    trace.group = "BIOS timer set, read and invalid service mode"
    trace.write(0x540, words([0x1234, 0xA]))
    trace.write(0x546, words([0xBEEF, 0xCAFE]))
    trace.invoke(address(bios), [1, 0x540], 0)
    trace.invoke(address(bios), [0, 0x546], 0)
    trace.capture("ticks", 0x546, 4)
    trace.invoke(address(bios), [2, 0x546], -1)
    trace.capture("ticks after invalid mode", 0x546, 4)
    trace.execute(dosbox, research, edition)
    ticks = trace.captures["ticks"]
    assert ticks == trace.captures["ticks after invalid mode"]
    assert 0xA1234 <= int.from_bytes(ticks, "little") < 0xA1254
    print(f"{edition}: cursor action, attack direction, marker, context point, both sprite paths and BIOS ticks matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
