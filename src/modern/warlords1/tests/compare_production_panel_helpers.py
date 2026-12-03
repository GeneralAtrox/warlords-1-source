"""Replay original city production panel setup and its bitmap text helpers."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        init, clear_controls, set_button, enable_area, roster = (
            "1000:85c4", "1000:33fa", "1000:3c8e", "1000:3eb4", "1fb6:8c9c")
        clear_caption, color, fill, linked = ("1fb6:6b48", "1fb6:e396", "1000:ac2b", "1000:ab58")
        set_font, draw, glyph, measure, width, height, glyph_width, sprintf = (
            "1fb6:e386", "1fb6:ee4e", "1fb6:edb8", "1fb6:eff6", "1fb6:efc6", "1fb6:efb8",
            "1fb6:ef96", "2fac:75f0")
        hide, show = "1000:7222", "1000:71e2"
        palette, window, context, production, main_font = (0x7BDC, 0xA014, 0xA0C6, 0x20C8, 0x1CE0)
        linked_callbacks = ("2fac:5392",)
    else:
        init, clear_controls, set_button, enable_area, roster = (
            "1888:0f00", "1312:104e", "1312:1b0e", "1312:1d36", "2f0e:041e")
        clear_caption, color, fill, linked = ("2d3c:0000", "34ef:0000", "1c65:00fa", "1c65:0022")
        set_font, draw, glyph, measure, width, height, glyph_width, sprintf = (
            "34b7:0370", "3587:0138", "3587:00a2", "3587:02e0", "3587:02b0", "3587:02a2",
            "3587:0280", "39e5:24c2")
        hide, show = "17f0:04c6", "17f0:0486"
        palette, window, context, production, main_font = (0x8716, 0xAD76, 0xAE2E, 0x2A04, 0x25E6)
        linked_callbacks = ("39e5:0264", "3457:0100")

    trace = Trace()
    panel, font, widths, text, record, output = 0x580, 0x600, 0x640, 0x6A0, 0x6C0, 0x730
    for target in (hide, show, *linked_callbacks):
        hook(trace, target, ".byte 0xcb")
    hook(trace, color, "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x532],ax; pop bp; .byte 0xcb")
    hook(trace, fill, "push bp; mov bp,sp;" + "".join(
        f"mov ax,[bp+{6+2*i}]; mov [{0x534+2*i}],ax;" for i in range(5)
    ) + "pop bp; .byte 0xcb")

    trace.write(window, words([panel]))
    trace.write(context, words([panel]))
    for mode, ink in ((0, 7), (1, 3)):
        trace.group = f"clear board caption under palette {mode}"
        trace.write(palette, words([mode]))
        trace.invoke(address(clear_caption), [], 1)
        trace.expect(0x532, words([ink, panel, 8, 167, 632, 199]))

    trace.group = "set only the active context's font pointer"
    trace.write(panel + 0x3C, words([0xAAAA, 0xCCCC, 0xBBBB]))
    event(trace, address(set_font), [font])
    trace.expect(panel + 0x3C, words([0xAAAA, font, 0xBBBB]))

    trace.group = "measure bitmap text with a proportional font"
    trace.write(font + 10, words([32, 95, 8, widths, 13, 0]))
    trace.write(widths, bytes([4] * 96))
    trace.write(widths + ord("A") - 32, bytes([3, 7, 9]))
    trace.write(text, b"ABCA\0")
    trace.invoke(address(width), [text], 22)
    trace.invoke(address(height), [], 13)
    trace.invoke(address(glyph_width), [ord("B")], 7)
    event(trace, address(measure), [text, output, output + 2])
    trace.expect(output, words([22, 13]))
    event(trace, address(measure), [text + 4, output, output + 2])
    trace.expect(output, words([0, 13]))

    hook(trace, glyph, """
        push bp; mov bp,sp; push bx; mov bx,[0x530];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; add bx,6; mov [0x530],bx;
        and ax,7; add ax,[bp+6]; add ax,3; pop bx; pop bp; .byte 0xcb
    """)
    trace.group = "draw ends at the advance returned by the last glyph"
    trace.write(0x530, words([record]))
    trace.invoke(address(draw), [44, 19, text], 63)
    trace.expect(record, words([44, 19, 65, 48, 19, 66, 53, 19, 67, 59, 19, 65]))
    trace.expect(0x530, words([record + 24]))

    trace.group = "draw two linked captions relative to the supplied origin"
    trace.write(0x700, words([0, 0, 3, 9, 0, text + 8, 0x710]))
    trace.write(0x710, words([0, 0, 17, 25, 0, text + 10, 0]))
    trace.write(text + 8, b"A\0B\0")
    trace.write(main_font, words([font]))
    trace.write(0x530, words([record]))
    event(trace, address(linked), [panel, 0x700, 27, 12])
    trace.expect(record, words([30, 21, 65, 44, 37, 66]))
    trace.expect(0x530, words([record + 12]))
    trace.expect(panel + 0x3E, words([font]))

    trace.group = "format a signed cost and unsigned production time with the original CRT"
    trace.write(text, b"Order %s %d/%u\0")
    trace.write(text + 20, b"ABC\0")
    rendered = b"Order ABC -12/65535"
    trace.invoke(address(sprintf), [output, text, text + 20, -12, 65535], len(rendered))
    trace.expect(output, rendered + b"\0")

    hook(trace, clear_controls, "inc word ptr [0x570]; .byte 0xcb")
    hook(trace, roster, "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x572],ax; pop bp; .byte 0xcb")
    for target, cursor, argc in ((set_button, 0x574, 2), (enable_area, 0x576, 1)):
        pairs = "".join(f"mov ax,[bp+{6+2*i}]; mov [bx+{2*i}],ax;" for i in range(argc))
        hook(trace, target, f"push bp; mov bp,sp; push bx; mov bx,[{cursor}]; " + pairs
             + f"add bx,{2*argc}; mov [{cursor}],bx; pop bx; pop bp; .byte 0xcb")
    trace.group = "rebuild the production review control state and pass through the city pointer"
    trace.write(0x570, words([0, 0, record, record + 16]))
    trace.write(production, bytes(2))
    event(trace, address(init), [0x1C20])
    trace.expect(production, words([1]))
    trace.expect(0x570, words([1, 0x1C20, record + 16, record + 32]))
    trace.expect(record, words([26, 2, 27, 2, 28, 1, 29, 1, 4, 5, 6, 7, 8, 9, 1, 2]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original production panels, captions, text measurement and CRT formatting matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
