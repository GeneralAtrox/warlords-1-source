"""Compare the strategic map shown in City production review and destination selection."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import Production
from compare_terrain_view import addresses, check_planes
from compare_turns import branch


def compare(lib, research, installation, dosbox, edition, enhanced):
    demo = edition == "demo-1.02"
    ext = ".LBM" if demo else ".PCK"
    prefix = "E" if enhanced else ""
    names = [prefix+stem+ext for stem in ("STRAT", "ARMIES")]
    if demo:
        with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
            files = {name: archive.read(name) for name in names}
    else:
        files = {name: (installation/"PICTS"/name).read_bytes() for name in names}
    trace = Trace()
    configure, load, allocate, *_ = addresses(demo)
    event(trace, configure, [1])
    screen, scratch = (0x7cd4, 0x4ca) if demo else (0x880e, 0x50a)
    for desc, width, height in ((screen, 640, 200), (scratch, 224, 160)):
        trace.write(desc, bytes(30))
        trace.invoke(allocate, [desc, width, height], 1)
    trace.write(0x7bd8 if demo else 0x8712, words([1]))
    trace.write(0x7bdc if demo else 0x8716, words([not enhanced]))
    trace.write(0x1baa if demo else 0x24b0, words([1]))
    # Omit the viewport cursor and the unrelated city-details drawing that
    # follows the complete strategic map copy.
    for entry in (("1000:aa90", "1000:aac2") if demo else ("1b90:0caa", "1b90:0cdc")):
        trace.command(1, *address(entry), 1, b"\xcb")
    branch(trace, 0xfb6 if demo else 0x1f0e, 0x8e25 if demo else 0x5a7, 0x8ede if demo else 0x660)

    pictures = []
    descriptors = (0x2ea, 0x3bc) if demo else (0x32a, 0x3fc)
    with tempfile.TemporaryDirectory() as work:
        for desc, filename in zip(descriptors, names):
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
        map_, sprites = pictures
        canvas = Picture()
        assert lib.w1_create_picture(ct.byref(canvas), 640, 200)
        world = Production()
        city_base = 0x3a90 if demo else 0x4632
        for case in range(8):
            source_city, target_city = (0, 1) if case%2 == 0 else (79, 78)
            world.player = (case+2) % 8
            for i, city in enumerate(world.cities):
                city.x, city.y = (i*23+4)%109, (i*13+5)%156
                city.owner = world.player if i < 40 else (world.player+1) % 8
                city.vector = city.remaining = 0
            origin, destination = world.cities[source_city], world.cities[target_city]
            origin.x, origin.y = 106, 155
            destination.x, destination.y = 108, 155
            origin.owner = destination.owner = world.player
            origin.remaining = (0, 1, -1, 2)[case%4]
            origin.vector = case not in (3, 4)
            origin.vx, origin.vy = destination.x, destination.y
            world.cities[30].x, world.cities[30].y = 0, 0
            # A fourth domestic sender changes the destination marker.
            # Rival senders and idle domestic senders exercise the literal filters.
            for i in range(2, 2+case):
                city = world.cities[i]
                city.vector = 1
                city.vx, city.vy = destination.x, destination.y
            world.cities[12].owner = (world.player+1)%8
            world.cities[12].vector = 1
            world.cities[12].vx, world.cities[12].vy = destination.x, destination.y
            # Test senders to the reviewed city and a receiver whose only sender is foreign.
            world.cities[13].vector = 1
            world.cities[13].vx, world.cities[13].vy = origin.x, origin.y
            world.cities[41].vector = 1
            world.cities[41].vx, world.cities[41].vy = world.cities[30].x, world.cities[30].y
            world.cities[13].remaining = -1
            trace.write(city_base, bytes(world.cities))
            trace.write(0x7378 if demo else 0x7ea6, words([world.player]))
            for selecting in (False, True):
                trace.group = f"{edition} enhanced={enhanced}, case={case}, selecting={selecting}"
                for p in range(4):
                    pixels = bytearray((i*17+p*61+case) % 251 for i in range(16000))
                    trace.write(0, pixels, screen+10+2*p)
                    for y in range(160):
                        start = (y+5)*80+51
                        pixels[start:start+28] = ct.string_at(
                            ct.addressof(map_.planes[p].contents) + y*map_.stride, 28)
                    ct.memmove(canvas.planes[p], bytes(pixels), len(pixels))
                if selecting:
                    event(trace, address("1000:358a" if demo else "1312:11e0"), [0x1b])
                    trace.expect(0xbc14, words([0]), 0x878e if demo else 0x92ba)
                    lib.w1_draw_city_vector_targets(ct.byref(world), ct.byref(sprites),
                                                    ct.byref(canvas), 408, 5, source_city)
                else:
                    trace.invoke(address("1fb6:8c9c" if demo else "2f0e:041e"),
                                 [city_base + 100*source_city], 1)
                    lib.w1_draw_city_vector_route(ct.byref(world), ct.byref(sprites),
                                                  ct.byref(canvas), 408, 5, source_city)
                check_planes(trace, screen, bytes_of(canvas))
            if not demo:
                trace.group = f"retail Production overview, enhanced={enhanced}, case={case}"
                # A city occupies two rows. Keep route borders in the 160-line
                # scratch surface, including a right-edge wrap on alternate cases.
                for city in world.cities:
                    if city.y == 155: city.y = 154
                    if city.vy == 155: city.vy = 154
                destination.x = 107 + case%2
                for city in world.cities:
                    if city.vx == 108 and city.vy == destination.y: city.vx = destination.x
                trace.write(city_base, bytes(world.cities))
                trace.write(0xa07c, words([source_city]))
                event(trace, address("200c:0be4"))
                for p in range(4):
                    for y in range(160):
                        ct.memmove(ct.addressof(canvas.planes[p].contents)+(y+5)*80+51,
                                   ct.addressof(map_.planes[p].contents)+y*28, 28)
                lib.w1_draw_vector_review_map(ct.byref(canvas), ct.byref(sprites), ct.byref(world), source_city)
                output = b"".join(ct.string_at(ct.addressof(canvas.planes[p].contents)+(y+5)*80+51, 28)
                                  for p in range(4) for y in range(160))
                check_planes(trace, scratch, output)
        trace.execute(dosbox, research/"decompilation", edition, files=files)
        for picture in [*pictures, canvas]:
            lib.w1_release_picture(ct.byref(picture))
    print(f"{edition} {'enhanced' if enhanced else 'standard'}: {16 if demo else 24} full city vector maps matched DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "installation", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        for enhanced in ((False,) if edition == "demo-1.02" else (False, True)):
            compare(library, args.research, args.installation, args.dosbox, edition, enhanced)
