"""Check the original board menu row geometry and framebuffer callback sequence."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        open_menu, close_menu, heading_highlight, row_highlight, lower = (
            "1000:4c82", "1000:515a", "1000:55aa", "1000:5246", "2fac:7338")
        font, measure, draw_text, draw_span, paint, release, invert = (
            "1fb6:e386", "1fb6:eff6", "1fb6:ee4e", "2fac:21a2", "1000:5008", "2fac:1f9a", "2fac:1b3a")
        hide, show = "1000:7222", "1000:71e2"
        state_ptr, menu_ptr, saved_strip, picture, copy, screen_ptr = 0x9334, 0x9336, 0x128C, 0x7CD4, 0x99C0, 0x7DDC
    else:
        open_menu, close_menu, heading_highlight, row_highlight, lower = (
            "1583:057c", "1583:0a54", "1583:0ea4", "1583:0b40", "39e5:220a")
        font, measure, draw_text, draw_span, paint, release, invert = (
            "34b7:0370", "3587:02e0", "3587:0138", "3845:0b56", "1583:0902", "3845:094e", "3845:04ea")
        hide, show = "17f0:04c6", "17f0:0486"
        state_ptr, menu_ptr, saved_strip, picture, copy, screen_ptr = 0x9E78, 0x9E7A, 0x1A94, 0x880E, 0xA6B0, 0x8916
    trace = Trace()
    for helper in (font, hide, show):
        hook(trace, helper, ".byte 0xcb")
    hook(trace, measure, """
        push bp; mov bp,sp; push bx; mov bx,[bp+8]; mov word ptr [bx],12;
        mov bx,[bp+10]; mov word ptr [bx],7; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, paint, "inc word ptr [0x548]; mov ax,1; .byte 0xcb")
    hook(trace, release, "inc word ptr [0x54a]; .byte 0xcb")
    hook(trace, draw_text, """
        push bp; mov bp,sp; push bx; mov bx,[0x540];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; add bx,6; mov [0x540],bx;
        pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, draw_span, """
        push bp; mov bp,sp; push bx; mov bx,[0x542];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; mov ax,[bp+12]; mov [bx+6],ax;
        mov ax,[bp+14]; mov [bx+8],ax; add bx,10; mov [0x542],bx;
        pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, invert, """
        push bp; mov bp,sp; push bx; push si; mov bx,[0x544]; mov si,[bp+8];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[si]; mov [bx+2],ax;
        mov ax,[si+2]; mov [bx+4],ax; mov ax,[si+4]; mov [bx+6],ax;
        mov ax,[si+6]; mov [bx+8],ax; add bx,10; mov [0x544],bx;
        pop si; pop bx; pop bp; .byte 0xcb
    """)
    callback = """
        push bp; mov bp,sp; push bx; mov bx,[0x546];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; mov ax,[bp+12]; mov [bx+6],ax;
        mov ax,[bp+14]; mov [bx+8],ax; mov ax,[bp+16]; mov [bx+10],ax;
        mov ax,[bp+18]; mov [bx+12],ax; mov ax,[bp+20]; mov [bx+14],ax;
        add bx,16; mov [0x546],bx; pop bx; pop bp; .byte 0xcb
    """
    trace.pointer(copy, 0x780)
    trace.write(0x780, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(callback)[0]))
    trace.write(0x540, words([0x830, 0x850, 0x870, 0x900, 0, 0]))

    descriptor, headings, state, labels, screen = 0x560, 0x580, 0x5E0, 0x660, 0x6D0
    first, divider, second, accelerator, right_label, limit = (0x690, 0x696, 0x69C, 0x6A2, 0x6A8, 0x6AE)
    trace.write(first, b"AAA\0\0\0%\0\0\0\0\0BB\0\0\0\0&\0\0\0\0\0CC\0\0\0\0\0")
    trace.write(labels, words([first, divider, second, accelerator, right_label, limit]))
    trace.write(state_ptr, words([state]))
    trace.write(menu_ptr, words([descriptor]))
    trace.write(descriptor, words([headings, 0, 1, 0, state]))
    trace.write(headings, words([0, 0, 36, 14, 6, 31, 11, 30, 45, 2, 0, 0, 0, 0, labels, 0, 0, 0]))
    trace.write(state, bytes(0x70))
    trace.write(state + 0x20, words([0xFF, 0xFF]))
    trace.write(state + 0x2E, words([0xFF, 0xFF]))
    trace.write(screen_ptr, words([screen]))
    trace.write(screen + 4, words([630]))
    trace.write(saved_strip, words([0]))

    trace.group = "lay out two menu rows with a divider and right-column accelerator"
    event(trace, address(open_menu), [0])
    trace.expect(headings + 0x1E, words([39, 23, 24]))
    trace.expect(state + 0x26, words([0]))
    trace.expect(state + 0x32, words([255, 2, 255] + [255] * 28))
    trace.expect(0x830, words([33, 47, first, 33, 59, second, 54, 59, right_label]))
    trace.expect(0x850, words([picture, 31, 56, 37, 0]))
    trace.expect(0x548, words([1]))
    trace.expect(saved_strip, words([1]))
    trace.expect(0x546, words([0x920]))

    trace.group = "invert the heading region only when the selected heading changes"
    for heading, count in ((0, 1), (0, 1), (0xFF, 2)):
        event(trace, address(heading_highlight), [descriptor, heading])
        trace.expect(state + 0x20, words([heading, heading]))
        trace.expect(0x544, words([0x870 + count * 10]))
    trace.expect(0x870, words([picture, 14, 6, 36, 11] * 2))

    trace.group = "invert previous and new row regions and allow the sentinel to clear a row"
    for index, count in ((1, 1), (1, 1), (0xFF, 2)):
        event(trace, address(row_highlight), [0, index])
        trace.expect(state + 0x2E, words([index, index]))
        trace.expect(0x544, words([0x884 + count * 10]))
    trace.expect(0x884, words([picture, 31, 46, 36, 9] * 2))

    trace.group = "restore the dropdown and optionally restore the saved heading strip"
    event(trace, address(close_menu), [0, 0])
    trace.expect(0x920, words([state, 0, 0, 39, 23, picture, 30, 45]))
    trace.expect(0x54A, words([1]))
    trace.expect(saved_strip, words([1]))
    event(trace, address(close_menu), [0, 1])
    trace.expect(0x54A, words([2]))
    trace.expect(saved_strip, words([0]))
    trace.expect(0x940, words([saved_strip + 2, 0, 0, 630, 10, picture, 0, 0]))

    trace.group = "normalize ASCII board shortcuts with the runtime lower-case table"
    for value in range(128):
        trace.invoke(address(lower), [value], value + 32 if 65 <= value <= 90 else value)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original menu geometry, highlight, panel restoration and ASCII key folding matched.")


def compare_button_focus(research, dosbox, edition):
    demo = edition == "demo-1.02"
    move, focus, context = ("1000:7364", "1000:3286", 0xA0C6) if demo else ("17f0:0608", "1312:0ed8", 0xAE2E)
    trace = Trace()
    hook(trace, move, """
        push bp; mov bp,sp; push bx; mov bx,[bp+6];
        mov ax,[bx]; mov [0x540],ax; mov ax,[bx+2]; mov [0x542],ax;
        mov ax,[bx+4]; mov [0x544],ax; mov ax,[bx+6]; mov [0x546],ax;
        mov ax,[bp+8]; mov [0x548],ax; mov ax,[bp+10]; mov [0x54a],ax;
        pop bx; pop bp; .byte 0xcb
    """)
    descriptor, context_data = 0x590, 0x600
    trace.write(context, words([context_data]))
    trace.write(context_data, words([0, 11, 7]))
    for requested, resolved in (
        ((0, 0), (0, 0) if demo else (31, 35)),
        ((0, 32), (0, 32)),
        ((29, 0), (29, 0)),
        ((24, 34), (24, 34)),
    ):
        trace.group = f"board button focus coordinates {requested}"
        trace.write(descriptor + 8, words([20, 31, 23, 9, *requested]))
        event(trace, address(focus), [descriptor])
        trace.expect(descriptor + 0x10, words(resolved))
        trace.expect(0x540, words([31, 38, 23, 9, resolved[0] + 11, resolved[1] + 7]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original button focus defaults, explicit coordinates and context translation matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)
        compare_button_focus(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
