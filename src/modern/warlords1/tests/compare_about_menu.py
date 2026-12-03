"""Trace the original About route and verify credits, window geometry and dismissal."""

import argparse
from pathlib import Path
import struct

from compare_board_options import DEMO, prepare, write_entry
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import words
from compare_settings_menu_route import prepare_menu


def compare(research, dosbox, edition):
    demo = edition == DEMO
    trace, keyboard, image = prepare(research, dosbox, edition)
    state = prepare_menu(trace, demo)
    if demo:
        paint, deferred, dialog, button = "1000:4c82", "1fb6:5d2e", "1000:413e", "1000:358a"
        active, descriptor, table, pending, modal, window = 0x9330, 0x1282, 0x10D6, 0x878E, 0x960, 0xA922
        restore_descriptor = [0xB36, 0xBE6, 0xD7A, 0xD78]
        about_descriptor = [table, 0x121E, 0x1256, 0x1258]
        create, font, draw = "1fb6:e9d2", "1fb6:e386", "1fb6:ee4e"
        display = ("1000:7222", "1000:71e2", "1000:58e2", "1000:3286", "1000:868e",
                   "1000:8f24", "1fb6:6c00")
        extra_restore = ("1000:441e", "1000:8a0a", "1fb6:d816", "1000:33fa", "1000:3c8e")
        lines = (0x2423, 0x243D, 0x245C, 0x246D, 0x2481, 0x249D, 0x24BA, 0x24D5, 0x24F3, 0x2514, 0x2532)
    else:
        paint, deferred, dialog, button = "1583:057c", "2c5c:000c", "1312:20d8", "1312:11e0"
        active, descriptor, table, pending, modal, window = 0x9E74, 0x1A8A, 0x134C, 0x92B8, 0xB94, 0xB6F8
        restore_descriptor = [0xDA4, 0xE54, 0xFF0, 0xFEE]
        about_descriptor = [table, 0x1972, 0x1A52, 0x1A54]
        create, font, draw = "3552:000c", "34b7:0370", "3587:0138"
        display = ("17f0:04c6", "17f0:0486", "169c:004c", "1888:0fca", "1312:0ed8",
                   "1a12:0214", "2d3c:00b8")
        extra_restore = ("1312:23b8",)
        lines = (0x2D75, 0x2D8F, 0x2DAE, 0x2DBF, 0x2DD3, 0x2DEF, 0x2E0C, 0x2E27, 0x2E45, 0x2E66, 0x2E84)

    for target in display:
        hook(trace, target, ".byte 0xcb")
    for entry in (deferred, dialog, *extra_restore):
        seg, off = address(entry)
        file_offset = 16 * struct.unpack_from("<H", image, 8)[0] + 16 * seg + off
        write_entry(trace, entry, image[file_offset:file_offset + (5 if entry == dialog else 4)])
    hook(trace, paint, f"""
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x712],ax;
        mov word ptr [{state+0x34:#x}],2; pop bp; .byte 0xcb
    """)
    hook(trace, create, """
        push bp; mov bp,sp; push si; mov si,[bp+8];
        mov ax,[si]; mov [0x580],ax; mov ax,[si+2]; mov [0x582],ax;
        mov ax,[si+4]; mov [0x584],ax; mov ax,[si+6]; mov [0x586],ax;
        mov ax,[bp+10]; mov [0x588],ax;
        mov ax,0x640; pop si; pop bp; .byte 0xcb
    """)
    hook(trace, font, "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x58a],ax; pop bp; .byte 0xcb")
    hook(trace, draw, """
        push bp; mov bp,sp; push bx; mov bx,[0x58c];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; add bx,6; mov [0x58c],bx;
        pop bx; pop bp; .byte 0xcb
    """)

    font_slot, close_text, title = (0x1CE0, 0xB13, 0x2422) if demo else (0x25E6, 0xD0B, 0x2D74)
    positions = ((28, 2), (8, 16), (64, 27), (8, 40), (8, 52), (8, 64), (8, 76),
                 (8, 90), (8, 102), (8, 114), (8, 126))
    trace.write(font_slot, words([0x700]))
    for key, source in ((ord("?"), 0), (ord("/"), 0), (0x11E, 1)):
        trace.group = f"{edition} About through {'menu' if source else 'shortcut'}"
        trace.write(0x710, words([0x730, 0xFFFF]))
        trace.write(0x730, words([13]))
        trace.write(0x580, bytes(14))
        trace.write(0x58C, words([0x600]))
        trace.write(modal, words([0, 0]))
        trace.write(0xBC12, words([0]), pending)
        trace.write(state + 0x2A, words([3, 1]))
        event(trace, keyboard, [key, source])
        trace.expect(0x710, words([0x732, 0] if source else [0x730, 0xFFFF]))
        trace.expect(0xBC12, words([1]), pending)
        trace.invoke(address(deferred), [], 1)
        trace.expect(0xBC12, words([0]), pending)
        trace.expect(modal, words([1]))
        trace.expect(active, words([descriptor]))
        trace.expect(descriptor, words(about_descriptor))
        trace.expect(window, words([0x640]))
        trace.expect(0x580, words([28, 15, 320, 140, title, 0x700, 0x642]))
        trace.expect(0x600, words([v for (x, y), text in zip(positions, lines) for v in (x, y, text)]))
        trace.expect(table + 22 + 4, words([0, 0]))
        trace.expect(table + 44, words([52, 0, 1, 1, 245, 125, 0, 0, 0, 0, close_text]))
        trace.expect(close_text, b" Cancel \0")
        event(trace, keyboard, [27, 0])
        trace.expect(modal, words([1]))
        event(trace, address(button), [52])
        trace.expect(modal, words([0]))
        trace.expect(descriptor, words(restore_descriptor))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: About key and menu routes, 11 credits, Cancel and restored board controls matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
