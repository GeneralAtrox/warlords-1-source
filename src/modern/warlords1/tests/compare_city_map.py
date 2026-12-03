"""Compare city ownership markers on the strategic map in both original executables."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_city_orders import address, event
from compare_gameplay import Trace, words
from compare_production import Production
from compare_terrain_view import addresses, check_planes


def compare(lib, demo, research, installation, dosbox):
    edition = "demo-1.02" if demo else "retail-2.10"
    artwork_sets = ("",) if demo else ("", "E")
    for artwork in artwork_sets:
        trace, files = Trace(), {}
        configure, load, _, _, _, _, target, map_segment, _, _ = addresses(demo)
        event(trace, configure, [1])
        sheets = 0x3bc if demo else 0x3fc
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            pictures = []
            for descriptor, stem in ((target, "STRAT"), (sheets, "ARMIES")):
                name = artwork+stem+(".LBM" if demo else ".PCK")
                if demo:
                    with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
                        data = archive.read(name)
                else:
                    data = (installation/"PICTS"/name).read_bytes()
                files[name] = data
                (work/name).write_bytes(data)
                picture = Picture()
                path = bytes(work/name)
                assert (lib.w1_load_ilbm_pixels(ct.byref(picture),path) if demo else
                        lib.w1_load_packed_picture(ct.byref(picture),b"",path))
                pictures.append(picture)
                trace.write(descriptor, bytes(30))
                trace.write(0x1f00, b"\0"+name.encode()+b"\0")
                trace.invoke(load, [descriptor,0x1f01] if demo else [descriptor,0x1f00,0x1f01], 0 if demo else 1)
            map_, sprites = pictures
            original = bytes_of(map_)
            world = Production()
            tiles = (ct.c_uint16 * 17004)()
            world.tiles = tiles
            for trial in range(3):
                for i, city in enumerate(world.cities):
                    city.x, city.y = (i*29+trial)%109, (i*31+trial)%156
                    city.owner = (i+trial)%9
                    if i%9 == 8:
                        city.owner = 15
                    tiles[city.y*109+city.x] = (12 if i%2 else 11) | 0x280
                world.cities[0].x, world.cities[0].y = 0, 0
                world.cities[1].x, world.cities[1].y = 108,155
                world.cities[79].x, world.cities[79].y = 0,0
                for plane in range(4):
                    size = len(original)//4
                    data = original[size*plane:size*(plane+1)]
                    ct.memmove(map_.planes[plane],data,size)
                    trace.write(0,data,target+10+2*plane)
                trace.write(0x3a90 if demo else 0x4632, bytes(world.cities))
                trace.write(0x42, bytes(tiles), map_segment)
                event(trace,address("1fb6:7e92" if demo else "2e41:0296"))
                lib.w1_draw_strategic_cities(ct.byref(world),ct.byref(sprites),ct.byref(map_),0,0)
                trace.group = f"{edition} {artwork} city layout {trial}"
                check_planes(trace, target, bytes_of(map_))
            trace.execute(dosbox,research/"decompilation",edition,files=files)
            for picture in pictures:
                lib.w1_release_picture(ct.byref(picture))
    print(f"{edition}: all four planes of each 80-city ownership map matched DOS.")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("research","installation","dosbox","library"):
        parser.add_argument(name,type=lambda value: Path(value).resolve())
    a=parser.parse_args()
    lib=ct.CDLL(str(a.library))
    for demo in (False,True):
        compare(lib,demo,a.research,a.installation,a.dosbox)
