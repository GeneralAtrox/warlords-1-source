"""Replay original city production panel setup and its bitmap text helpers."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_terrain_view import addresses, check_planes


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



def compare_fill_geometry(research, dosbox, edition):
    demo = edition == "demo-1.02"
    setup, _, allocate, release, *_ = addresses(demo)
    if demo:
        ink, bounds, fill, horizontal, vertical, planar_horizontal, planar_vertical = (
            "1fb6:e396", "1000:ac2b", "1fb6:d9dc", "1fb6:de0e", "1fb6:de40", "2fac:21a2", "2fac:2450")
        hide, show = "1000:7222", "1000:71e2"
        context = 0xA0C6
    else:
        ink, bounds, fill, horizontal, vertical, planar_horizontal, planar_vertical = (
            "34ef:0000", "1c65:00fa", "3435:01e6", "3486:0108", "3486:013a", "3845:0b56", "3845:0e04")
        hide, show = "17f0:04c6", "17f0:0486"
        context = 0xAE2E
    explicit_fill = "1fb6:e708" if demo else "34ef:0372"
    trace = Trace()
    surface, context_data, rectangle = 0x500, 0x540, 0x590
    width, height = 64, 32
    event(trace, setup, [1])
    trace.write(0x7BD8 if demo else 0x8712, words([1]))
    trace.write(surface, bytes(30))
    trace.invoke(allocate, [surface, width, height], 1)
    for target in (hide, show):
        hook(trace, target, ".byte 0xcb")
    trace.write(context, words([context_data]))
    trace.write(context_data, words([surface, 3, 4]))
    trace.write(context_data + 0x38, words([21, 0, 23]))
    trace.group = "select drawing ink without changing neighboring context state"
    trace.invoke(address(ink), [5], 0)
    trace.invoke(address(ink), [10], 5)
    trace.expect(context_data + 0x38, words([21, 10, 23]))

    stride = width // 8
    expected = [bytearray([0x55 ^ (plane * 0x15)] * (stride * height)) for plane in range(4)]
    for plane, data in enumerate(expected):
        trace.write(0, data, surface + 10 + 2 * plane)

    def pixels(x, y, columns, rows, color):
        for row in range(y, y + rows):
            for col in range(x, x + columns):
                mask = 0x80 >> (col & 7)
                byte = row * stride + col // 8
                for plane, data in enumerate(expected):
                    data[byte] = (data[byte] & ~mask) | (mask if color & (1 << plane) else 0)
        check_planes(trace, surface, b"".join(expected))

    trace.group = "rectangle from endpoint arguments and drawing context"
    event(trace, address(bounds), [context_data, 5, 2, 21, 9])
    pixels(8, 6, 16, 7, 10)
    trace.group = "offset context rectangle with partial byte masks"
    trace.write(rectangle, words([11, 7, 13, 5]))
    trace.invoke(address(ink), [5], 10)
    event(trace, address(fill), [rectangle])
    pixels(14, 11, 13, 5, 5)
    trace.group = "draw context spans with nonzero origin"
    event(trace, address(horizontal), [4, 2, 21])
    pixels(7, 6, 21, 1, 5)
    event(trace, address(vertical), [8, 5, 14])
    pixels(11, 9, 1, 14, 5)
    trace.group = "fill the supplied picture with explicit coordinates and ink"
    trace.write(rectangle, words([13, 5, 19, 7]))
    event(trace, address(explicit_fill), [surface, rectangle, 10])
    pixels(13, 5, 19, 7, 10)
    trace.group = "draw explicit planar spans without a drawing context"
    event(trace, address(planar_horizontal), [surface, 23, 22, 11, 13])
    pixels(23, 22, 11, 1, 13)
    event(trace, address(planar_vertical), [surface, 24, 3, 21, 6])
    pixels(24, 3, 1, 21, 6)
    trace.group = "zero-height rectangle leaves all planes intact"
    trace.write(rectangle, words([7, 8, 11, 0]))
    event(trace, address(fill), [rectangle])
    event(trace, address(explicit_fill), [surface, rectangle, 15])
    check_planes(trace, surface, b"".join(expected))
    trace.invoke(release, [surface], 1)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: all four planes matched after rectangle, horizontal and vertical drawing.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)
        compare_fill_geometry(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
