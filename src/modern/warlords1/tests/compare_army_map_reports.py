"""Compare the original Find and Info strategic maps and captions."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from compare_armies import Army
from compare_board_overlays import Picture, bytes_of
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import Production
from compare_saves import LAYOUT
from compare_terrain_view import addresses, check_planes
from compare_turns import branch
from compare_war_report import ReportText


def compare(lib, research, installation, dosbox, edition, entry):
    movement = entry != "Find"
    demo = edition == "demo-1.02"
    ext = ".LBM" if demo else ".PCK"
    names = ["FANT"+ext, "STRAT"+ext]
    if demo:
        with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
            files = {name: archive.read(name) for name in names}
    else:
        files = {name: (installation/"PICTS"/name).read_bytes() for name in names}
    executable = (research/"decompilation"/edition/EDITIONS[edition][0]).read_bytes()
    ds = LAYOUT[edition][-1]
    widths = 0x1d62 if demo else 0x2668
    info = ReportText()
    info.widths[:] = executable[ds+widths:ds+widths+96]
    caption_offsets = (0x59e0, 0x59ef) if demo else (0x6582, 0x6591)
    if movement:
        caption_offsets = (0x59d0,) if demo else (0x6572,)
    captions = tuple(executable[ds+p:ds+p+24].split(b"\0")[0] for p in caption_offsets)
    trace = Trace()
    configure, load, allocate, *_ = addresses(demo)
    event(trace, configure, [1])
    screen, scratch = (0x7cd4, 0x4ca) if demo else (0x880e, 0x50a)
    base_context = 0x9f6c if demo else 0xacce
    for desc, width, height in ((screen, 640, 200), (scratch, 224, 160)):
        trace.write(desc, bytes(30))
        trace.invoke(allocate, [desc, width, height], 1)
    trace.write(0x7bd8 if demo else 0x8712, words([1]))
    trace.write(0x1baa if demo else 0x24b0, words([1]))
    trace.write(0xa014 if demo else 0xad76, words([base_context]))
    # Compare the displayed report before waiting and restoring the regular
    # map. The synthetic frame has no movable strategic focus sprite.
    for focus_draw in (("1000:aa90", "1000:aac2") if demo else ("1b90:0caa", "1b90:0cdc")):
        trace.command(1, *address(focus_draw), 1, b"\xcb")
    branch(trace, 0 if demo else 0x312, 0x40e0 if demo else 0x207a, 0x4139 if demo else 0x20d3)
    if movement:
        branch(trace, 0xfb6 if demo else 0x1c6f, 0x6041 if demo else 0x1ef, 0x6058 if demo else 0x206)
    else:
        branch(trace, 0xfb6 if demo else 0x1c6f, 0x6218 if demo else 0x3c6, 0x622f if demo else 0x3dd)
    if entry == "Info button":
        menu = 0x1282 if demo else 0x1a8a
        trace.invoke(address("1000:4514" if demo else "155c:000e"), [], menu)
        trace.write(0x9330 if demo else 0x9e74, words([menu]))
        trace.write((0xb36 if demo else 0xda4)+3*22+6, words([1]))
        trace.command(1, *address("1000:3c8e" if demo else "1312:1b0e"), 4, bytes.fromhex("b8 01 00 cb"))
        trace.command(1, *address("1000:6d62" if demo else "16e8:1086"), 4, bytes.fromhex("b8 01 00 cb"))
    pictures = []
    slots = (0x434, 0x2ea) if demo else (0x474, 0x32a)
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
        font, map_ = pictures
        canvas = Picture()
        assert lib.w1_create_picture(ct.byref(canvas), 640, 200)
        world = Production()
        armies = (Army * 40)()
        world.pool = armies
        lib.w1_draw_find_heroes.restype = ct.c_char_p
        lib.w1_draw_army_info.restype = ct.c_char_p
        for vga in (0, 1):
            trace.write(0x7bdc if demo else 0x8716, words([vga]))
            event(trace, address("1000:7568" if demo else "1870:000c"))
            for case, side in enumerate((3, 7, 3, 7)):
                trace.group = f"{edition} {entry}, palette={vga}, case={case}"
                event(trace, address("1fb6:e024" if demo else "34b7:000e"))
                trace.write(base_context+0x3e, words([0xa9ee if demo else 0xb7c0]))
                if entry == "Info button" and case == 0:
                    hit = address("1000:3d78" if demo else "1312:1bf8")
                    for x, y, expected in ((370, 84, 3), (405, 100, 3), (369, 84, 0),
                                           (406, 100, 0), (388, 83, 0), (388, 101, 0)):
                        trace.write(0x1ba2 if demo else 0x24a8, words([x, y]))
                        trace.invoke(hit, [], expected)
                trace.write(0x958 if demo else 0xb8c, words([1]))
                trace.write(0x960 if demo else 0xb94, bytes(2))
                trace.write(0x1b8a if demo else 0x2490, words([1]))
                world.player = side
                world.high = (0, 40, 40, 39)[case]
                for i, unit in enumerate(armies):
                    unit.owner = (side + i) % 8
                    unit.x, unit.y = (i*23) % 109, (i*13) % 156
                    unit.type = 15 if i % 3 == 0 else 4
                    unit.moves = (0, 5, -1, 3, 127)[(i//8+case) % 5]
                    unit.flags = (1, 0x41, 0, 3, 0x40)[(i//8+case*2) % 5]
                armies[8].type = 15
                armies[0].x, armies[0].y = 108, 155
                armies[8].x, armies[8].y = 107, 155
                armies[16].x, armies[16].y, armies[16].type = 107, 155, 15
                if case == 2:
                    for unit in armies:
                        if unit.owner == side:
                            unit.type = 4
                if movement and case == 3:
                    armies[16].x = -1
                trace.write(0x7378 if demo else 0x7ea6, words([side]))
                trace.write(0x9f6a if demo else 0xacc8, words([world.high]))
                trace.write(0, bytes(armies), 0x8844 if demo else 0x937e)
                for plane in range(4):
                    pixels = bytearray((i*17+plane*61+case) % 251 for i in range(16000))
                    trace.write(0, pixels, screen+10+2*plane)
                    for y in range(160):
                        start = (y+5)*80+51
                        pixels[start:start+28] = ct.string_at(
                            ct.addressof(map_.planes[plane].contents) + y*map_.stride, 28)
                    ct.memmove(canvas.planes[plane], bytes(pixels), len(pixels))
                if movement:
                    if entry == "Info button":
                        event(trace, address("1000:358a" if demo else "1312:11e0"), [3])
                    else:
                        trace.write(0xbc12, words([0x0f]), 0x878e if demo else 0x92b8)
                        trace.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                    caption = lib.w1_draw_army_info(ct.byref(canvas), ct.byref(world), vga)
                    assert caption == captions[0]
                else:
                    event(trace, address("1000:29c6" if demo else "1312:0540"), [ord("F" if case == 3 else "f"), 0])
                    trace.expect(0xbc12, words([0x1f]), 0x878e if demo else 0x92b8)
                    trace.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                    caption = lib.w1_draw_find_heroes(ct.byref(canvas), ct.byref(world), vga)
                    assert caption == captions[case in (0, 2)]
                lib.w1_draw_war_notice(ct.byref(canvas), ct.byref(font), ct.byref(info), caption, vga)
                check_planes(trace, screen, bytes_of(canvas))
        trace.execute(dosbox, research/"decompilation", edition, files=files)
        for picture in [*pictures, canvas]:
            lib.w1_release_picture(ct.byref(picture))
    print(f"{edition}: all four planes of eight reports matched DOS via {entry}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "installation", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        for entry in ("Find", "Info button", "Info action"):
            compare(library, args.research, args.installation, args.dosbox, edition, entry)
