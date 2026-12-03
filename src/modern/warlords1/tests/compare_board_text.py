"""Compare the board's fixed-width text with the original DOS font and graphics calls."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_gameplay import Trace, words
from compare_terrain_view import addresses, check_planes


def compare(lib, research, installation, dosbox, demo):
    edition = "demo-1.02" if demo else "retail-2.10"
    name = "FONTS.LBM" if demo else "FONTS.PCK"
    if demo:
        with zipfile.ZipFile(research / "references/WARLRD.ZIP") as archive:
            raw = archive.read(name)
    else:
        raw = (installation / "PICTS" / name).read_bytes()
    font, canvas = Picture(), Picture()
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / name
        path.write_bytes(raw)
        if demo:
            assert lib.w1_load_ilbm_pixels(ct.byref(font), bytes(path))
        else:
            assert lib.w1_load_packed_picture(ct.byref(font), b"", bytes(path))
    assert lib.w1_create_picture(ct.byref(canvas), 640, 104)
    try:
        configure, load, allocate, *_ = addresses(demo)
        descriptor = 0x416 if demo else 0x456
        fonts = 0xa946 if demo else 0xb718
        screen, context, text_at = 0x1e00, 0x1e40, 0x1f00
        draw = (0xfb6, 0xee4e) if demo else (0x2587, 0x138)
        trace = Trace()
        trace.command(10, *configure, 2, words([1]))
        trace.write(descriptor, bytes(30))
        trace.write(text_at, b"\0" + name.encode() + b"\0")
        trace.invoke(load, (descriptor, text_at + 1) if demo else (descriptor, text_at, text_at + 1),
                     0 if demo else 1)
        trace.write(screen, bytes(30))
        trace.invoke(allocate, (screen, 640, 104), 1)
        trace.command(10, *((0, 0x7568) if demo else (0x870, 0x0c)), 0)
        trace.write(0x1baa if demo else 0x24b0, words([1]))  # The software mouse is hidden.
        trace.write(0xa0c6 if demo else 0xae2e, words([context]))
        trace.write(context, words([screen, 0, 0]))
        for plane in range(4):
            initial = bytes((i + plane * 37) % 256 for i in range(8320))
            ct.memmove(canvas.planes[plane], initial, len(initial))
            trace.write(0, initial, screen + 10 + plane * 2)
        letters = bytes(range(32, 128))
        cases = [(2, 1, letters[:64], 66), (3, 12, letters[64:], 35),
                 (75, 24, b"End turn", 10), (0, 0, b"", 80)]
        for style in range(5):
            trace.write(context + 0x3e, words([fonts + style * 24]))
            for column, y, string, cells in cases:
                printed = string[:cells].ljust(cells)[:80-column]
                trace.group = f"{edition} style {style} row {y}"
                trace.write(text_at, printed + b"\0")
                trace.invoke(draw, (column * 8, y, text_at), (column + len(printed)) * 8)
                lib.w1_draw_board_text(ct.byref(canvas), ct.byref(font), style, column, y, string, cells)
                check_planes(trace, screen, bytes_of(canvas))
        # The padding helper explicitly writes to the display. Redirect only that
        # descriptor operand to the same inspectable image as the glyph renderer.
        segment, operand = (0xfb6, 0xf0c5) if demo else (0x2587, 0x3af)
        trace.command(1, segment, operand, 2, words([screen]))
        trace.write(0x7bd8 if demo else 0x8712, words([1]))
        field = (0xfb6, 0xef24) if demo else (0x2587, 0x20e)
        for style in (0, 1):
            trace.write(context + 0x3e, words([fonts + style * 24]))
            for x, width, label in ((70, 121, b"First save"), (261, 121, b"123456789012345"),
                                    (70, 121, b""), (261, 120, b"123456789012345"),
                                    (70, 8, b"A"), (261, 9, b"A"), (70, 121, b"A" * 20)):
                trace.write(text_at, label + b"\0")
                end = lib.w1_draw_label_field(ct.byref(canvas), ct.byref(font), style,
                                              x, 17, label, width, 7)
                trace.invoke(field, (x, 17, text_at, width), end)
                check_planes(trace, screen, bytes_of(canvas))
        from compare_endgame import hook
        from compare_saves import SaveSlot, LAYOUT
        # Let the original opener draw directly into the comparison canvas. Omit
        # its outer window, button registration and input, leaving all row draws live.
        skipped = (("1000:7222", "1000:71e2", "1fb6:eca8", "1fb6:e9d2", "1000:33fa", "1000:3c8e")
                   if demo else ("17f0:04c6", "17f0:0486", "3552:02e2", "3552:000c",
                                 "1312:104e", "1312:1b0e"))
        for entry in skipped:
            hook(trace, entry, "xor ax,ax; .byte 0xcb")
        selected, labels = LAYOUT[edition][3:5]
        slots = (SaveSlot * 8)()
        for index, slot in enumerate(slots):
            slot.label = (b"not used", b"A", b"Fifteen letters", b"Illuria",
                          b"Side five", b"Side six", b"Seven", b"Last")[index]
            trace.write(labels + index * 16, slot.label + b"\0")
        trace.write(selected + 2, words([1] * 8))
        trace.write(0xa56e if demo else 0xb2e8, b"C:\0")
        for vga, selection in ((0, 0), (1, 6), (0, -1)):
            trace.write(0x7bdc if demo else 0x8716, words([vga]))
            trace.command(10, *((0, 0x7568) if demo else (0x870, 0x0c)), 0)
            trace.write(selected, words([selection]))
            trace.command(3, *((0, 0x87e8) if demo else (0x888, 0x11a8)), 2, words([1]))
            trace.checks.append(("draw slot rows", None))
            lib.w1_draw_save_slot_rows(ct.byref(canvas), ct.byref(font), slots, selection, vga, 0, 0)
            check_planes(trace, screen, bytes_of(canvas))
        trace.execute(dosbox, research / "decompilation", edition, files={name: raw})
        print(f"{edition}: all 96 glyphs, five font styles, 14 save label fields and three eight-row dialog images matched DOS")
    finally:
        lib.w1_release_picture(ct.byref(canvas))
        lib.w1_release_picture(ct.byref(font))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("research", "installation", "dosbox", "library"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for demo in (False, True):
        compare(lib, args.research, args.installation, args.dosbox, demo)
