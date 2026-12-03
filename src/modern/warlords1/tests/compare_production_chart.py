"""Compare the original P report, including the local cities and numbered vectors."""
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
from compare_war_report import ReportText


def compare(lib, research, installation, dosbox, edition, enhanced):
    demo = edition == "demo-1.02"
    stem_prefix = "E" if enhanced else ""
    extension = ".LBM" if demo else ".PCK"
    images = [stem_prefix + stem + extension for stem in ("STRAT", "ARMIES")] + ["FANT"+extension]
    if demo:
        with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
            files = {name: archive.read(name) for name in images}
    else:
        files = {name: (installation/"PICTS"/name).read_bytes() for name in images}

    executable = (research/"decompilation"/edition/EDITIONS[edition][0]).read_bytes()
    data = LAYOUT[edition][-1]
    widths = 0x1d62 if demo else 0x2668
    text = ReportText()
    text.widths[:] = executable[data+widths:data+widths+96]
    trace = Trace()
    config, load, allocate, *_ = addresses(demo)
    event(trace, config, [1])
    screen, scratch = (0x7cd4, 0x4ca) if demo else (0x880e, 0x50a)
    ctx = 0x1e40
    bases = (0x2ea, 0x3bc, 0x434) if demo else (0x32a, 0x3fc, 0x474)
    maps = []
    with tempfile.TemporaryDirectory() as tmp:
        for desc, name in zip(bases, images):
            path = Path(tmp)/name
            path.write_bytes(files[name])
            raw = Picture()
            maps.append(raw)
            if demo:
                assert lib.w1_load_ilbm_pixels(ct.byref(raw), bytes(path))
            else:
                assert lib.w1_load_packed_picture(ct.byref(raw), b"", bytes(path))
            trace.write(desc, bytes(30))
            trace.write(0x1f00, b"\0"+name.encode()+b"\0")
            trace.invoke(load, (desc, 0x1f01) if demo else (desc, 0x1f00, 0x1f01), 0 if demo else 1)
        map_, sprites, font = maps
        result = Picture()
        assert lib.w1_create_picture(ct.byref(result), 640, 200)
        for desc, width, height in ((screen, 640, 200), (scratch, 224, 160)):
            trace.write(desc, bytes(30))
            trace.invoke(allocate, [desc, width, height], 1)
        trace.write(0x1baa if demo else 0x24b0, words([1]))
        trace.write(0xa0c6 if demo else 0xae2e, words([ctx]))
        trace.write(0xa014 if demo else 0xad76, words([ctx]))
        trace.write(ctx, words([screen, 0, 0])+bytes(80))
        trace.write(0x7bd8 if demo else 0x8712, words([1]))
        trace.write(0x958 if demo else 0xb8c, words([1]))
        trace.write(0x960 if demo else 0xb94, bytes(2))
        # Leave the report visible instead of waiting, redrawing and restoring
        # the regular strategic focus sprite on the probe's synthetic screen.
        for entry in (("1000:5c1c", "1000:4086", "1fb6:6c00", "1000:aa90") if demo else
                      ("16c7:0150", "1312:2016", "2d3c:00b8", "1b90:0caa")):
            trace.command(1, *address(entry), 4, bytes.fromhex("b8 01 00 cb"))
        game = SavedGame()
        lib.w1_draw_production_indicators.restype = ct.c_int16
        city_base = 0x3a90 if demo else 0x4632
        cities = game.prod.cities
        for vga in (0, 1):
            trace.write(0x7bdc if demo else 0x8716, words([vga]))
            event(trace, address("1000:7568" if demo else "1870:000c"))
            for case, side in enumerate((0, 1, 7, 2)):
                trace.group = f"{edition} enhanced={enhanced} palette={vga} production case {case}"
                game.prod.player = side
                game.city_counts[:] = (0,)*8
                game.alive[:] = (1, 1, 1, 1, 1, 0, 1, 1)
                for i, city in enumerate(cities):
                    city.x, city.y = (i*23 + case) % 109, (i*13 + case) % 156
                    city.owner = side if i < 40 else i % 8
                    city.remaining = i % 5 - 1
                    city.vector = 0
                    game.city_counts[city.owner] += 1
                cities[0].x, cities[0].y = 0, 0
                cities[1].x, cities[1].y = 107, 154
                cities[39].x, cities[39].y = 108, 155
                for i in range(16):
                    source, target = cities[i], cities[20+i]
                    source.remaining, source.vector = 2, 1
                    source.vx, source.vy = target.x, target.y
                # Active and inactive cities with the same destination share
                # the group. Two overlapping markers expose the draw order.
                for i in (16, 17, 18):
                    source = cities[i]
                    source.remaining, source.vector = 2 if i == 16 else 0, 1
                    source.vx, source.vy = cities[20].x, cities[20].y
                cities[38].x, cities[38].y = cities[16].x, cities[16].y
                if case == 3:
                    game.city_counts[side] = 0
                trace.write(city_base, bytes(cities))
                trace.write(0x7378 if demo else 0x7ea6, words([side]))
                trace.write(0x17aa if demo else 0x20ae, bytes(game.city_counts))
                trace.write(0x1a1e if demo else 0x2322, bytes(game.alive))
                for owner in range(8):
                    percentage = lib.w1_draw_production_indicators(None, None, ct.byref(game), owner)
                    trace.invoke(address("1fb6:8452" if demo else "2e41:0856"), [owner, 0], percentage)
                for plane in range(4):
                    pixels = bytearray((i*17+plane*61+case) % 251 for i in range(16000))
                    trace.write(0, pixels, screen+10+2*plane)
                    for y in range(160):
                        start = (y+5)*80+51
                        pixels[start:start+28] = ct.string_at(
                            ct.addressof(map_.planes[plane].contents) + y*map_.stride, 28)
                    ct.memmove(result.planes[plane], bytes(pixels), len(pixels))
                event(trace, address("1000:29c6" if demo else "1312:0540"), [ord("p"), 0])
                trace.expect(0xbc12, words([0x24]), 0x878e if demo else 0x92b8)
                trace.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                lib.w1_draw_production_report(ct.byref(result), ct.byref(font), ct.byref(sprites),
                                              ct.byref(text), ct.byref(game), vga)
                check_planes(trace, screen, bytes_of(result))
        trace.execute(dosbox, research/"decompilation", edition, files=files)
        for raw in [*maps, result]:
            lib.w1_release_picture(ct.byref(raw))
    print(f"{edition} {'enhanced' if enhanced else 'standard'}: eight complete Production reports matched DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "installation", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition, enhanced in (("demo-1.02", False), ("retail-2.10", False), ("retail-2.10", True)):
        compare(library, args.research, args.installation, args.dosbox, edition, enhanced)
