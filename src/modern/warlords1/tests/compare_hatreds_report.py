"""Run the original Hatreds keyboard action and compare its complete report frame."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT, SavedGame
from compare_terrain_view import addresses, check_planes
from compare_turns import branch
from compare_war_report import ReportText


def compare(lib, research, installation, dosbox, edition, enhanced):
    demo = edition == "demo-1.02"
    ext = ".LBM" if demo else ".PCK"
    prefix = "E" if enhanced else ""
    names = ["FANT"+ext, prefix+"ARMIES"+ext, prefix+"SCENERY"+ext]
    if demo:
        with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
            files = {name: archive.read(name) for name in names}
    else:
        files = {name: (installation/"PICTS"/name).read_bytes() for name in names}
    executable = (research/"decompilation"/edition/EDITIONS[edition][0]).read_bytes()
    ds = LAYOUT[edition][-1]
    widths, message = (0x1d62, 0x9b2) if demo else (0x2668, 0xbaa)
    text = ReportText()
    text.widths[:] = executable[ds+widths:ds+widths+96]
    prompt = executable[ds+message:ds+message+32].split(b"\0")[0]
    assert prompt == b"How the other leaders view you"
    trace = Trace()
    configure, load, allocate, *_ = addresses(demo)
    event(trace, configure, [1])
    screen = 0x7cd4 if demo else 0x880e
    base_context = 0x9f6c if demo else 0xacce
    context_slot = 0xa0c6 if demo else 0xae2e
    trace.write(screen, bytes(30))
    trace.invoke(allocate, [screen, 640, 200], 1)
    trace.write(0x7bd8 if demo else 0x8712, words([1]))
    trace.write(0x1baa if demo else 0x24b0, words([1]))
    trace.write(0xa014 if demo else 0xad76, words([base_context]))
    # Keep the dialog visible and restore the main drawing context for the
    # original report caption, then bypass its wait and normal board redraw.
    trace.command(1, *address("1000:441e" if demo else "1312:23b8"), 7,
                  b"\xc7\x06"+words([context_slot, base_context])+b"\xcb")
    branch(trace, 0 if demo else 0x312, 0x40e0 if demo else 0x207a, 0x4139 if demo else 0x20d3)
    for entry in (("1000:8f24", "1fb6:6c00") if demo else ("1a12:0214", "2d3c:00b8")):
        trace.command(1, *address(entry), 1, b"\xcb")
    pictures = []
    slots = (0x434, 0x3bc, 0x4e8) if demo else (0x474, 0x3fc, 0x528)
    with tempfile.TemporaryDirectory() as work:
        for desc, filename in zip(slots, names):
            source = Picture()
            pictures.append(source)
            path = Path(work)/filename
            path.write_bytes(files[filename])
            if demo:
                assert lib.w1_load_ilbm_pixels(ct.byref(source), bytes(path))
            else:
                assert lib.w1_load_packed_picture(ct.byref(source), b"", bytes(path))
            trace.write(desc, bytes(30))
            trace.write(0x1f00, b"\0"+filename.encode()+b"\0")
            trace.invoke(load, [desc, 0x1f01] if demo else [desc, 0x1f00, 0x1f01], 0 if demo else 1)
        font, sprites, scenery = pictures
        canvas = Picture()
        assert lib.w1_create_picture(ct.byref(canvas), 640, 200)
        game = SavedGame()
        for vga in (0, 1):
            trace.write(0x7bdc if demo else 0x8716, words([vga]))
            event(trace, address("1000:7568" if demo else "1870:000c"))
            for case, side in enumerate((3, 6, 5, 0)):
                trace.group = f"{edition} enhanced={enhanced} palette={vga} side={side}"
                event(trace, address("1fb6:e024" if demo else "34b7:000e"))
                trace.write(base_context+0x3e, words([0xa9ee if demo else 0xb7c0]))
                trace.write(0x958 if demo else 0xb8c, words([1]))
                trace.write(0x960 if demo else 0xb94, bytes(2))
                game.prod.player = side
                game.alive[:] = (1, 0, 1, 1, 0, 1, 1, 1) if case == 0 else (1,)*8
                game.dip.human[:] = tuple(int(i == side or (case == 0 and i in (4, 5))) for i in range(8))
                game.difficulty[:] = tuple((i+case) % 4 for i in range(8))
                game.city_counts[:] = (1,)*8
                game.city_counts[(side+int(case == 1)) % 8] = (10, 12, 4, 7)[case]
                game.dip.target[:] = (7, -1, side, -1, -1, -1, 5, 1)
                for other in range(8):
                    game.dip.hostility[other][:] = tuple((other*3+j+case) % 10 - 2 for j in range(8))
                if case == 3:
                    game.dip.hostility[1][side] = 32767
                trace.write(0x7378 if demo else 0x7ea6, words([side]))
                trace.write(0x1a1e if demo else 0x2322, bytes(game.alive))
                trace.write(0x7358 if demo else 0x7e86, bytes(game.dip.human))
                trace.write(0x7368 if demo else 0x7e96, bytes(game.difficulty))
                trace.write(0x17aa if demo else 0x20ae, bytes(game.city_counts))
                trace.write(0xbea0 if demo else 0xcc74, bytes(game.dip.target))
                trace.write(0xaa2e if demo else 0xb804, bytes(game.dip.hostility))
                for plane in range(4):
                    pixels = bytes((i*17+plane*61+case) % 251 for i in range(16000))
                    trace.write(0, pixels, screen+10+2*plane)
                    ct.memmove(canvas.planes[plane], pixels, len(pixels))
                event(trace, address("1000:29c6" if demo else "1312:0540"), [ord("h"), 0])
                trace.expect(0xbc12, words([0x2b]), 0x878e if demo else 0x92b8)
                trace.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                lib.w1_draw_hatreds_report(ct.byref(canvas), ct.byref(font), None, ct.byref(sprites),
                                           ct.byref(scenery), ct.byref(text), ct.byref(game), None, int(demo), vga)
                lib.w1_draw_war_notice(ct.byref(canvas), ct.byref(font), ct.byref(text), prompt, vga)
                check_planes(trace, screen, bytes_of(canvas))
        trace.execute(dosbox, research/"decompilation", edition, files=files)
        for picture in [*pictures, canvas]:
            lib.w1_release_picture(ct.byref(picture))
    print(f"{edition} {'enhanced' if enhanced else 'standard'}: eight complete Hatreds reports matched DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "installation", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition, enhanced in (("demo-1.02", False), ("retail-2.10", False), ("retail-2.10", True)):
        compare(library, args.research, args.installation, args.dosbox, edition, enhanced)
