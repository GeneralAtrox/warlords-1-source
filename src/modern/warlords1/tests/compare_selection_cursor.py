"""Compare the active VGA cursor path with all four screen planes in both DOS games."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_board_overlays import Picture
from compare_gameplay import Trace, words
from compare_terrain_view import addresses


def transfer_plane(trace, scratch_segment_word, plane, to_screen):
    # Use a relocated game buffer for the DOS trace's ordinary file reads.
    # Access the VGA the same way as an EGA application: one plane per copy.
    if to_screen:
        select = f"mov dx, 0x3c4; mov ax, {(1 << plane) * 256 + 2}; out dx, ax"
        segments = f"mov ax, 0xa000; mov es, ax; mov ds, word ptr [{scratch_segment_word}]"
    else:
        select = f"mov dx, 0x3ce; mov ax, {plane * 256 + 4}; out dx, ax"
        segments = f"mov es, word ptr [{scratch_segment_word}]; mov ax, 0xa000; mov ds, ax"
    assembly = f"push ds; {select}; {segments}; xor di, di; xor si, si; mov cx, 8000; cld; rep movsw; pop ds; .byte 0xcb"
    machine_code, _ = Ks(KS_ARCH_X86, KS_MODE_16).asm(assembly)
    trace.write(0x1e00, bytes(machine_code))
    trace.command(10, 0xffff, 0x1e00, 0)


def compare(lib, research, installation, dosbox, demo):
    edition = "demo-1.02" if demo else "retail-2.10"
    name = "CURS.LBM" if demo else "CURS.PCK"
    if demo:
        with zipfile.ZipFile(research / "references/WARLRD.ZIP") as archive:
            raw = archive.read(name)
    else:
        raw = (installation / "PICTS" / name).read_bytes()
    configure, load, *_, left, top = addresses(demo)
    sheet_at, mask_at, flag_at = (0x308, 0x326, 0x1e50) if demo else (0x348, 0x366, 0x2e6)
    scratch = 0x878a if demo else 0x92b4
    make_mask = (0, 0x73be) if demo else (0x7f0, 0x662)
    draw = (0, 0x8bd0) if demo else (0x9d8, 0x1bc)
    sheet, screen = Picture(), Picture()
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / name
        path.write_bytes(raw)
        if demo:
            assert lib.w1_load_ilbm_pixels(ct.byref(sheet), bytes(path))
        else:
            assert lib.w1_load_packed_picture(ct.byref(sheet), b"", bytes(path))
    assert lib.w1_create_picture(ct.byref(screen), 640, 200)
    try:
        trace = Trace()
        trace.command(10, *configure, 2, words([1]))
        trace.write(0x7bd8 if demo else 0x8712, words([1]))
        trace.write(0x2688 if demo else 0x2ff2, words([0]))
        if not demo:
            trace.write(0x24a8, words([620, 190]))
        trace.write(left, words([13]))
        trace.write(top, words([29]))
        trace.write(sheet_at, bytes(30))
        trace.write(mask_at, bytes(30))
        trace.write(flag_at, bytes(2))
        trace.write(0x1e80, b"\0" + name.encode() + b"\0")
        trace.invoke(load, (sheet_at, 0x1e81) if demo else (sheet_at, 0x1e80, 0x1e81), 0 if demo else 1)
        trace.command(10, *make_mask, 8, words([flag_at, sheet_at, mask_at, 13]))
        for plane in range(4):
            initial = bytes((i * 17 + plane * 37) % 256 for i in range(16000))
            ct.memmove(screen.planes[plane], initial, len(initial))
            trace.write(0, initial, scratch)
            transfer_plane(trace, scratch, plane, True)
        bounds = (0, 0x8d0e) if demo else (0x9d8, 0x372)
        for row in range(-1, 9):
            for column in range(-1, 10):
                trace.invoke(bounds, [13 + column, 29 + row], int(0 <= column < 9 and 0 <= row < 8))
        checks = 0
        for side, color in enumerate((1, 15, 14, 13, 12, 9, 8, 2)):
            for cell in range(8):
                x, y = (side + cell) % 9, (side + 2 * cell) % 8
                lib.w1_draw_selection_cursor(ct.byref(sheet), ct.byref(screen), x, y, cell, color)
                trace.group = f"{edition} side {side} cell {cell} at ({x}, {y})"
                trace.command(10, *draw, 10, words([13 + x, 29 + y, cell, 0, color]))
                for plane in range(4):
                    transfer_plane(trace, scratch, plane, False)
                    trace.expect(0, ct.string_at(screen.planes[plane], 16000), scratch)
                checks += 1
        for x, y in ((-1, 2), (9, 2), (4, -1), (4, 8)):
            trace.group = f"{edition} cursor outside the view at {x},{y}"
            lib.w1_draw_selection_cursor(ct.byref(sheet), ct.byref(screen), x, y, 3, 15)
            trace.command(10, *draw, 10, words([13 + x, 29 + y, 3, 0, 15]))
            for plane in range(4):
                transfer_plane(trace, scratch, plane, False)
                trace.expect(0, ct.string_at(screen.planes[plane], 16000), scratch)
        transparent = 0
        for cell in range(8):
            for line in range(20):
                start = (cell // 4 * 20 + line) * sheet.stride + cell % 4 * 8
                for pos in range(start, start + 6):
                    a, b, c, d = (plane[pos] for plane in sheet.planes)
                    transparent += (a & ~b & c & d) == 255
        assert transparent > 0
        trace.execute(dosbox, research / "decompilation", edition, files={name: raw})
        print(f"{edition}: {checks} visible and 4 clipped cursor draws matched all VGA planes; {transparent}/960 sprite bytes fully transparent")
    finally:
        lib.w1_release_picture(ct.byref(screen))
        lib.w1_release_picture(ct.byref(sheet))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("research", "installation", "dosbox", "library"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    library = ct.CDLL(str(args.library.resolve()))
    for demo in (False, True):
        compare(library, args.research, args.installation, args.dosbox, demo)
