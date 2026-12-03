"""Replay the original normal-board hit regions and menu drag with sampled mouse input."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        dispatch, controls, enable, button, area, context = (
            "1000:3f44", "1000:4514", "1000:34fe", "1000:3c8e", 0xBE6, 0xA0C6)
        desc, active, busy, mouse, pointer, shape = (
            0x1282, 0x9330, 0x962, 0x1BAE, 0x1BA2, 0x77F8)
        cursor_update, cursor_art, driver, center, tactical = (
            "1fb6:b40c", "1000:6fe6", "2fac:0014", "1000:a8d4", "1fb6:b8e8")
        initialize, menu, state, saved_strip, screen = (
            "1000:57d2", 0x1688, 0x933A, 0x128C, 0x7DDC)
        sample, mouse_edges, queue, allocate, release, key_ready = (
            "1fb6:e790", 0x7AB6, 0x96E4, "2fac:6e4a", "2fac:6e38", "2fac:74d0")
        setup_fonts, open_menu, paint, close, picture_reserve = (
            "1000:7568", "1000:4c82", "1000:5008", "1000:515a", "2fac:18ee")
        headings = 0x14F4
        graphics = ("1000:7222", "1000:71e2", "1000:55aa", "1000:5246",
                    "1fb6:ee4e", "2fac:21a2", "2fac:203e")
        heading_count, area_stride = 6, 12
    else:
        dispatch, controls, enable, button, area, context = (
            "1312:1dca", "155c:000e", "1312:1154", "1312:1b0e", 0xE54, 0xAE2E)
        desc, active, busy, mouse, pointer, shape = (
            0x1A8A, 0x9E74, 0xB96, 0x24B4, 0x24A8, 0x8326)
        cursor_update, cursor_art, driver, center, tactical = (
            "31e1:0042", "17f0:028a", "36e6:0014", "1b90:0aee", "3232:000e")
        initialize, menu, state, saved_strip, screen = (
            "1583:10cc", 0x1F50, 0x9E7E, 0x1A94, 0x8916)
        sample, mouse_edges, queue, allocate, release, key_ready = (
            "352b:003a", 0x85E8, 0xA4CE, "39e5:1d1c", "39e5:1d0a", "39e5:23a2")
        setup_fonts, open_menu, paint, close, picture_reserve = (
            "1870:000c", "1583:057c", "1583:0902", "1583:0a54", "3845:029e")
        headings = 0x1D6E
        graphics = ("17f0:04c6", "17f0:0486", "1583:0ea4", "1583:0b40",
                    "3587:0138", "3845:0b56", "3845:09f2")
        heading_count, area_stride = 7, 14

    trace = Trace()
    for helper in (cursor_art, button, close, release, *graphics):
        hook(trace, helper, ".byte 0xcb")
    for helper in (paint, picture_reserve):
        hook(trace, helper, "mov ax,1; .byte 0xcb")
    hook(trace, driver, "mov ax,[0x542]; .byte 0xcb")
    hook(trace, center, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x54A],ax;
        mov ax,[bp+8]; mov [0x54C],ax; inc word ptr [0x544];
        xor ax,ax; pop bp; .byte 0xcb
    """)
    hook(trace, tactical, "inc word ptr [0x546]; .byte 0xcb")
    hook(trace, key_ready, "xor ax,ax; .byte 0xcb")
    hook(trace, allocate, """
        push bp; mov bp,sp; mov ax,[0x548]; push bx; mov bx,[bp+6];
        add [0x548],bx; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, sample, f"""
        push si; mov si,[0x540]; mov ax,[si]; mov [0x542],ax;
        mov ax,[si+2]; mov [{pointer:#x}],ax; mov ax,[si+4]; mov [{pointer+2:#x}],ax;
        add si,6; mov [0x540],si; pop si; .byte 0xcb
    """)

    trace.group = "normal board descriptor and enabled areas"
    trace.invoke(address(controls), [], desc)
    trace.write(active, words([desc]))
    trace.write(screen, words([0x590]))
    trace.write(0x594, words([630]))
    trace.write(context, words([0x5A0]))
    trace.write(0x5A0, bytes(8))
    trace.write(mouse, words([1]))
    event(trace, address(enable), [])
    for index, (x, y, w, h) in enumerate(((405, 1, 218, 156), (8, 5, 360, 160), (0, 0, 639, 5)), 1):
        trace.expect(area + index * area_stride, words([index, 1, x, y, w, h]))
    event(trace, address(initialize), [menu])
    trace.expect(menu + 4, words([heading_count, 22 if demo else 27, state]))

    trace.group = "locate rows using the original campaign fonts and labels"
    event(trace, address(setup_fonts), [])
    trace.write(saved_strip, words([1]))
    layouts = [
        (151, 13, 132, [2]),
        (159, 57, 108, [2, 12, 24, 34, 46]),
        (111, 43, 76, [2, 12, 22, 32]),
        (135, 63, 100, [2, 12, 22, 32, 42, 52]),
        (103, 53, 68, [2, 12, 22, 32, 42]),
    ]
    if not demo:
        layouts.append((135, 55, 100, [2, 12, 22, 32, 44]))
    layouts.append((135, 13, 84, [2]))
    heading_starts = [8, 72, 120, 200, 272, 336] + ([] if demo else [384])
    for heading, (width, height, accelerators, rows) in enumerate(layouts):
        trace.group = f"original font layout for heading {heading}"
        record = headings + heading * 0x26
        event(trace, address(open_menu), [heading])
        trace.expect(record + 0x0E, words([heading_starts[heading], 10]))
        trace.expect(record + 0x1E, words([width, height, accelerators]))
        trace.expect(state + 0x32, words([255, *rows] + [255] * (30 - len(rows))))

    def replay(label, initial, samples, expected_result, heading, row=255, *,
               initial_button=1, inferred_cursor=True, cursor=0, map_target=None,
               tactical_calls=0, held=False, board_busy=False):
        trace.group = label
        trace.write(0x540, words([0x5B0, initial_button, 0, 0, 0x680]))
        trace.write(pointer, words(initial))
        trace.write(shape, words([cursor]))
        trace.write(mouse_edges, words([int(bool(initial_button & 1)), int(bool(initial_button & 2))]))
        trace.write(queue, bytes(6))
        trace.write(saved_strip, words([1]))  # The open routine can reuse the already saved strip.
        trace.write(state + 0x26, words([254, 255]))
        trace.write(busy, words([int(board_busy)]))
        # A final release keeps a failed transition from hanging the original menu.
        trace.write(0x5B0, words([word for item in [*samples, (0, 0, 80)] for word in item]))
        if inferred_cursor:
            event(trace, address(cursor_update), [])
        if held:
            trace.invoke(address("1312:1f84"), [1], expected_result)
        else:
            trace.invoke(address(dispatch), [0], expected_result)
        trace.expect(0x540, words([0x5B0 + 6 * len(samples)]))
        trace.expect(0x544, words([int(map_target is not None), tactical_calls]))
        if map_target is not None:
            trace.expect(0x54A, words(map_target))
        trace.expect(state + 0x26, words([heading, row]))

    for heading, x in enumerate(heading_starts):
        for edge in (x - 1, x):
            selected = heading if edge == x else heading - 1
            samples = [(0, edge, 4)] if selected >= 0 else []
            replay(f"heading boundary at x={edge}, y=4", (edge, 4), samples, 0, selected & 255)

    last = heading_count - 1
    replay("far-right pixel of the menu area", (638, 0), [(0, 638, 0)], 0, last)
    replay("first pixel past the right edge", (639, 0), [], 0, 254)
    replay("left edge enters the menu dispatcher but finds no heading", (0, 0), [], 0, 255)
    replay("unpressed mouse on a heading", (8, 0), [], 0, 254, initial_button=0)
    replay("button bits above the low three are masked before dispatch", (8, 0), [], 0, 254,
           initial_button=8)
    replay("busy board leaves the heading alone", (8, 0), [], 0, 254, board_busy=True)
    replay("top strip gives way to tactical map at y=5", (8, 5), [], 0, 254,
           tactical_calls=int(demo))
    if not demo:
        replay("retail handles tactical presses on their separate path", (8, 5), [], 0, 254,
               held=True, tactical_calls=1)
    replay("strategic area wins over the strip when the cursor changes shape", (405, 1), [], 0, 254,
           map_target=(3, 1))
    replay("last strategic pixel still wins over the strip", (622, 4), [], 0, 254, map_target=(112, 4))
    replay("adjacent strategic pixels round down in map coordinates", (407, 80), [], 0, 254,
           map_target=(4, 80))
    replay("last row of strategic area still centers the map", (622, 156), [], 0, 254, map_target=(112, 156))
    replay("first row below the strategic area leaves the map alone", (622, 157), [], 0, 254)
    replay("strategic input uses the actual cursor hotspot and signed division", (406, 5), [], 0, 254,
           inferred_cursor=False, map_target=(-2, -2))
    replay("one pixel left of strategic area opens the last heading", (404, 4), [(0, 404, 4)], 0, last)
    replay("one pixel above strategic area opens the last heading", (405, 0), [(0, 405, 0)], 0, last)
    replay("strategic cursor still blocks the heading beyond the strategic hit region", (623, 1), [], 0, 254)
    replay("right of strategic cursor region reopens the heading", (624, 1), [(0, 624, 1)], 0, last)
    replay("menu rectangle precedes strategic area when the cursor shape is still zero", (405, 1),
           [(0, 405, 1)], 0, last, inferred_cursor=False)
    replay("primary release over About row selects that command", (8, 0), [(0, 9, 12)], 63, 0, 1)
    replay("last pixel in the About row still selects it", (8, 0), [(0, 158, 20)], 63, 0, 1)
    replay("first pixel past the width of the About row does not select it", (8, 0),
           [(0, 159, 20)], 0, 0)
    replay("first pixel below the About row does not select it", (8, 0), [(0, 158, 21)], 0, 0)
    replay("secondary release over About row selects that command", (8, 0), [(0, 9, 12)], 63, 0, 1,
           initial_button=2)
    replay("third button opens the menu and a later primary release selects a command", (8, 0),
           [(5, 9, 12), (4, 9, 12)], 63, 0, 1, initial_button=4)
    replay("held pointer changes heading at y=8 and release selects Reports row one", (8, 0),
           [(1, 200, 8), (0, 201, 12)], ord("a"), 3, 1)
    replay("release can switch to a heading without selecting a row", (8, 0),
           [(0, 200, 8)], 0, 3)
    replay("an open menu tracks the last heading beyond the board activation rectangle", (8, 0),
           [(0, 639, 8)], 0, last)
    replay("y=9 is outside heading height even while dragging", (8, 0),
           [(1, 200, 9), (0, 201, 12)], 0, 0)
    replay("leaving every heading keeps the open panel until release", (200, 0),
           [(1, 2, 80), (0, 201, 12)], ord("a"), 3, 1)
    replay("releasing off the row clears the hovered row and returns no command", (200, 0),
           [(1, 201, 12), (0, 2, 80)], 0, 3)
    replay("release on the Game separator selects no command", (72, 0), [(0, 73, 32)], 0, 1)
    replay("next Game row starts two pixels after the standard pitch", (72, 0),
           [(0, 73, 34)], 0x11F, 1, 3)

    trace.execute(dosbox, research, edition)
    print(f"{edition}: normal-board pointer regions, button transitions and menu drag matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
