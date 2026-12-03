"""Replay the original board pull-down controller with controlled key and mouse events."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        menu, key_menu, poll, feedback = "1000:4830", "1000:475a", "1fb6:da24", "1000:1ddc"
        open_panel, close_panel = "1000:4c82", "1000:515a"
        visual_helpers = ("1000:7222", "1000:71e2", "1000:55aa", "1000:5246", "1fb6:e790")
        state_ptr, menu_ptr, cancelled, pointer = 0x9334, 0x9336, 0x12AC, 0x1BA2
    else:
        menu, key_menu, poll, feedback = "1583:012a", "1583:0054", "3457:000e", "1224:0004"
        open_panel, close_panel = "1583:057c", "1583:0a54"
        visual_helpers = ("17f0:04c6", "17f0:0486", "1583:0ea4", "1583:0b40", "352b:003a")
        state_ptr, menu_ptr, cancelled, pointer = 0x9E78, 0x9E7A, 0x1AB4, 0x24A8

    trace = Trace()
    for target in visual_helpers:
        hook(trace, target, ".byte 0xcb")
    hook(trace, feedback, "inc word ptr [0x542]; .byte 0xcb")
    hook(trace, open_panel, "inc word ptr [0x544]; .byte 0xcb")
    hook(trace, close_panel, "inc word ptr [0x546]; .byte 0xcb")
    hook(trace, poll, f"""
        push bp; mov bp,sp; push bx; push si; mov bx,[bp+10]; mov si,[0x540];
        mov ax,[si]; mov [bx],ax; mov ax,[si+2]; mov [bx+2],ax;
        mov ax,[si+4]; mov [{pointer:#x}],ax; mov ax,[si+6]; mov [{pointer+2:#x}],ax;
        add si,8; mov [0x540],si;
        pop si; pop bx; pop bp; .byte 0xcb
    """)
    menu_table, state, headings, commands, key_input, event_input = 0x560, 0x590, 0x620, 0x680, 0x6C0, 0x720
    trace.write(state_ptr, words([state]))
    trace.write(menu_ptr, words([menu_table]))
    trace.write(menu_table, words([headings, commands, 2, 5, state]))
    for ident, x, low_mask, high_mask, accelerator in ((0, 20, 0x000A, 0, 0x121), (1, 80, 0x0008, 2, 0x122)):
        start = headings + 0x26 * ident
        trace.write(start, words([ident, accelerator, 0, x, 4, 40, 12, x, 47, low_mask, high_mask]))
        trace.write(start + 0x1E, words([40, 80]))
    trace.write(commands, words([
        0, 0, 1, 0x61,
        0, 0, 3, 0x62,
        0, 0, 3, 0x72,
        0, 1, 3, 0x73,
        0, 1, 17, 0x81,
    ]))

    enter, escape, up, down, right = ((7, code, 0, 0) for code in (13, 27, 0x148, 0x150, 0x14D))
    for label, start_heading, start_row, initial_pointer, mode, records, result, heading, row, abort, tones in (
        ("keyboard down skips a disabled row and activates the last matching command", 0, 1, (0, 0),
         2, [down, enter], 0x72, 0, 3, 0, 0),
        ("keyboard up skips a disabled row", 0, 3, (0, 0), 2, [up, enter], 0x61, 0, 1, 0, 0),
        ("keyboard up at the first row gives feedback", 0, 1, (0, 0), 2, [up, enter], 0x61, 0, 1, 0, 1),
        ("keyboard right selects the next heading's first available row", 0, 1, (0, 0),
         2, [right, enter], 0x73, 1, 3, 0, 0),
        ("keyboard replaces a disabled stored row", 0, 2, (0, 0), 2, [enter], 0x61, 0, 1, 0, 0),
        ("keyboard preserves the no-row sentinel", 0, 0xFF, (0, 0), 2, [enter], 0, 0, 0xFF, 0, 0),
        ("escape cancels the selection", 0, 1, (0, 0), 2, [escape], 0, 0, 1, 1, 0),
        ("keyboard accelerator opens its heading and reuses its saved row", 0, 1, (0, 0),
         0x122, [enter], 0x81, 1, 17, 0, 0),
        ("pointer accepts the selected row on release", 0, 1, (21, 8),
         1, [(2, 0, 35, 60)], 0x72, 0, 3, 0, 0),
        ("pointer crosses to another heading before accepting a row", 0, 1, (21, 8),
         1, [(5, 0, 85, 8), (4, 0, 85, 60)], 0x73, 1, 3, 0, 0),
        ("pointer outside all headings leaves the menu closed", 0, 1, (200, 100),
         1, [], 0, 0xFF, 1, 0, 0),
    ):
        trace.group = label
        trace.write(state, bytes(0x70))
        trace.write(state + 0x26, words([start_heading, start_row, 1, 17]))
        rows = [255] * 31
        for index, position in ((1, 5), (3, 13), (17, 129)):
            rows[index] = position
        trace.write(state + 0x32, words(rows))
        trace.write(pointer, words(initial_pointer))
        trace.write(0x540, words([event_input, 0, 0, 0]))
        trace.write(event_input, words([word for record in records for word in record] + [2, 0, 0, 0] * 3))
        if mode > 2:
            trace.write(key_input, words([mode]))
            event(trace, address(key_menu), [menu_table, key_input])
            trace.expect(key_input, words([result]))
        else:
            trace.invoke(address(menu), [menu_table, mode], result)
        trace.expect(state + 0x26, words([heading, row]))
        trace.expect(cancelled, words([abort]))
        panels = int(heading != 0xFF) + int(right in records or len(records) > 1 and mode == 1)
        trace.expect(0x540, words([event_input + 8 * len(records), tones, panels, panels]))
        if mode != 1 and not abort:
            trace.expect(state + 0x2A, words([heading, row]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original board menu controller matched 11 keyboard and pointer cases.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
