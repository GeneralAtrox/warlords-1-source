"""Compare the complete retail Heroes minimap against the original rasterizer."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_armies import Army
from compare_board_overlays import Picture, bytes_of
from compare_city_orders import event, address
from compare_gameplay import Trace, words
from compare_hero_report import HeroReport
from compare_terrain_view import addresses, check_planes


def compare(library, research, dosbox, pictures):
    lib = ct.CDLL(str(library))
    for suffix in ("", "E"):
        trace, files = Trace(), {}
        configure, load, allocate, *_ = addresses(False)
        event(trace, configure, [1])
        native_assets = []
        for descriptor, stem in ((0x32a, "STRAT"), (0x3fc, "ARMIES")):
            filename = suffix+stem+".PCK"
            path = pictures/filename
            files[filename] = path.read_bytes()
            image = Picture()
            assert lib.w1_load_packed_picture(ct.byref(image), b"", bytes(path))
            native_assets.append(image)
            trace.write(descriptor, bytes(30))
            trace.write(0x1e80, b"\0"+filename.encode()+b"\0")
            trace.invoke(load, [descriptor, 0x1e80, 0x1e81], 1)
        for descriptor, size in ((0x50a, (224,160)), (0x880e, (640,200))):
            trace.write(descriptor, bytes(30))
            trace.invoke(allocate, [descriptor, *size], 1)
        map_, sprites = native_assets
        output = Picture()
        assert lib.w1_create_picture(ct.byref(output), 224, 160)
        units = (Army * 12)()
        report = HeroReport()
        report.count = 12
        for i in range(12):
            report.slots[i] = i
            units[i].x, units[i].y = (i*19)%109, (i*27)%156
        units[10].x,units[10].y=units[1].x,units[1].y
        units[11].x,units[11].y=108,155
        trace.write(0, bytes(units), 0x9358)
        trace.write(0xa0d2, bytes(report.slots))
        for selected in range(12):
            report.selected = selected
            lib.w1_draw_hero_report_map(ct.byref(report), units, ct.byref(map_), ct.byref(sprites), ct.byref(output), 0, 0)
            trace.group = f"{suffix} selected hero {selected}"
            trace.write(0xa0cc, words([selected]))
            event(trace, address("200c:1e64"))
            check_planes(trace, 0x50a, bytes_of(output))
        trace.execute(dosbox, research, "retail-2.10", files=files)
        for image in (map_, sprites, output):
            lib.w1_release_picture(ct.byref(image))
    print("All four planes of 24 complete Heroes minimaps matched DOS, across both retail artwork sets.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox", "pictures"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    compare(**vars(parser.parse_args()))
