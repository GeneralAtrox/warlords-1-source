"""Run the DOS item/army drawing calls with their original mask and EGA callbacks."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile
import zipfile

from compare_armies import Army, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT, SavedGame
from compare_terrain_view import addresses, check_planes

B = ct.c_uint8


class Picture(ct.Structure):
    _fields_ = [("width", ct.c_uint16), ("height", ct.c_uint16), ("stride", ct.c_uint16),
                ("planes", ct.POINTER(B) * 4)]


class Sprites(ct.Structure):
    _fields_ = [("army_sheet", ct.POINTER(Picture)), ("viewport", ct.POINTER(Picture)), ("key", B)]


def bytes_of(picture):
    return b"".join(ct.string_at(plane, picture.stride * picture.height) for plane in picture.planes)


def compare(lib, demo, key, research, installation, dosbox, folder):
    version = "demo-1.02" if demo else "retail-2.10"
    file = "ARMIES.LBM" if demo else ("EARMIES.PCK" if key == 13 else "ARMIES.PCK")
    if demo:
        with zipfile.ZipFile(research / "references/WARLRD.ZIP") as archive:
            raw = archive.read(file)
    else:
        raw = (installation / "PICTS" / file).read_bytes()
    local = folder / file
    local.write_bytes(raw)
    sheet, view, extra = Picture(), Picture(), Picture()
    reader = lib.w1_load_ilbm_pixels if demo else lib.w1_load_packed_picture
    assert reader(ct.byref(sheet), *(() if demo else (b"",)), bytes(local))
    assert lib.w1_create_picture(ct.byref(view), 360, 160)
    assert lib.w1_create_picture(ct.byref(extra), 360, 160)
    sprites = Sprites(ct.pointer(sheet), ct.pointer(view), key)
    configure, load, allocate, _, _, _, viewport, map_seg, left, top = addresses(demo)
    _, _, _, _, _, army_seg, _, high, _ = LAYOUT[version]
    _, _, _, _, _, _, _, _, _, group, _, selected, _, view_words = VERSIONS[version]
    units, mask, maskflag = (0x3bc, 0x3da, 0x2ca) if demo else (0x3fc, 0x41a, 0x2ec)
    make_mask = (0, 0x73be) if demo else (0x7f0, 0x662)
    items = (0, 0x95ea) if demo else (0xa12, 0x8da)
    armies = (0, 0x9246) if demo else (0xa12, 0x536)
    draw_stack = (0, 0x94b0) if demo else (0xa12, 0x7a0)
    extra_descriptor = 0x1e20
    item_records = 0x187a if demo else 0x217e
    segment = Trace()
    segment.capture("pool", army_seg, 2)
    segment.execute(dosbox, research / "decompilation", version)
    trace = Trace()
    trace.expect(army_seg, segment.captures["pool"])
    trace.command(10, *configure, 2, words([1]))
    # EGA setup installs the masked rectangle callback used by the city roster.
    image = (research / "decompilation" / version / EDITIONS[version][0]).read_bytes()
    relocation = int.from_bytes(segment.captures["pool"], "little") - struct.unpack_from(
        "<H", image, LAYOUT[version][-1] + army_seg)[0]
    slot, paragraph, offset = (0xaa06, 0x1fac, 0x14fc) if demo else (0xb7d8, 0x27bd, 0x0732)
    trace.expect(slot, words([offset, relocation + paragraph]))
    trace.write(units, bytes(30))
    trace.write(mask, bytes(30))
    trace.write(maskflag, bytes(2))
    trace.write(viewport, bytes(30))
    trace.write(0x1e80, b"\0" + file.encode() + b"\0")
    trace.invoke(load, (units, 0x1e81) if demo else (units, 0x1e80, 0x1e81), 0 if demo else 1)
    trace.command(10, *make_mask, 8, words([maskflag, units, mask, key]))
    trace.invoke(allocate, (viewport, 360, 160), 1)
    trace.write(extra_descriptor, bytes(30))
    trace.invoke(allocate, (extra_descriptor, 360, 160), 1)
    for plane in range(4):
        trace.write(0, bytes(7360), extra_descriptor + 10 + 2 * plane)
    changed_items, changed_armies = 0, 0
    for trial in range(18):
        game = SavedGame()
        troops, tiles = (Army * 120)(), (ct.c_uint16 * (109 * 156))()
        game.prod.pool, game.prod.tiles = troops, tiles
        game.view.left, game.view.top = x, y = (trial * 13 % 101, trial * 17 % 149)
        game.view.right, game.view.bottom = x + 8, y + 7
        for i, value in enumerate((x + 4, y + 4, x, x + 8, y, y + 7)):
            trace.write(view_words[i], words([value]))
        n = 0
        for col in range(9):
            row = (col + trial) % 8
            px, py = x + col, y + row
            for index in range(1 + (col + trial) % 12):
                unit = troops[n]
                unit.x, unit.y, unit.type, unit.owner = px, py, (index + 2 * col + trial) % 16, col % 8
                n += 1
            tiles[py * 109 + px] = ((col + trial) % 9) << 7
        troops[n].x, troops[n].y, troops[n].owner = x - 1, y, 1
        troops[n + 1].x, troops[n + 1].y, troops[n + 1].owner = x, y, -1
        game.prod.high = n + 2
        trace.write(high, words([game.prod.high]))
        trace.write(0, bytes(troops), army_seg)
        trace.write(0x42, bytes(tiles), map_seg)
        index = trial % 3
        focus = ct.pointer(troops[index]) if index != 0 else None
        trace.write(selected, (words([24 * index]) + segment.captures["pool"]) if focus else bytes(4))
        trace.write(group, words([trial % 2]))
        for i, item in enumerate(game.inv.items):
            item.x, item.y = x + (i % 9), y + (i * 3 % 8)
            item.location = (1, 1, 3, 0)[i % 4]
        game.inv.items[0].x, game.inv.items[0].y = x + 8, y + 7
        trace.write(item_records, bytes(game.inv.items))
        for plane in range(4):
            initial = bytes((i * 11 + plane * 73 + trial) % 256 for i in range(7360))
            ct.memmove(view.planes[plane], initial, len(initial))
            trace.write(0, initial, viewport + 10 + plane * 2)
        # Also draw into the map rectangle of a patterned 640x200 board. Its visible
        # bytes must equal the original scratch picture, including right-edge wrap.
        background = bytearray([0x76])*(16000*4)
        def composite(packed):
            frame = background.copy()
            for plane in range(4):
                for row in range(160):
                    src = plane*7360 + row*46
                    dst = plane*16000 + (row+5)*80 + 1
                    frame[dst:dst+45] = packed[src:src+45]
            return frame
        frame = composite(bytes_of(view))
        storage = (B*len(frame)).from_buffer(frame)
        inset = Picture(360,160,80)
        for plane in range(4):
            inset.planes[plane] = ct.cast(ct.byref(storage,16000*plane+401),ct.POINTER(B))
        direct = Sprites(ct.pointer(sheet),ct.pointer(inset),key)
        query = (-1, -1) if trial % 3 == 0 else ((x + 8, y + 7) if trial % 3 == 1 else (x, y + trial % 8))
        trace.group = f"{version} key {key} items {trial}"
        before = bytes_of(view)
        assert lib.w1_draw_ground_items(ct.byref(game), ct.byref(sprites), *query)
        assert lib.w1_draw_ground_items(ct.byref(game),ct.byref(direct),*query)
        item_pixels = bytes_of(view)
        assert frame == composite(item_pixels)
        changed_items += item_pixels != before
        trace.invoke(items, query, 1)
        check_planes(trace, viewport, item_pixels)
        trace.group = f"{version} key {key} armies {trial}"
        assert lib.w1_draw_visible_armies(ct.byref(game), ct.byref(sprites), focus, not (trial % 2), *query)
        assert lib.w1_draw_visible_armies(ct.byref(game),ct.byref(direct),focus,not (trial%2),*query)
        assert frame == composite(bytes_of(view))
        changed_armies += bytes_of(view) != item_pixels
        trace.invoke(armies, query, 1)
        check_planes(trace, viewport, bytes_of(view))
        args = (trial % 9, trial % 16, trial % 13, trial % 9, trial % 8)
        lib.w1_draw_army_stack(ct.byref(sprites), ct.byref(extra), *args)
        trace.command(10, *draw_stack, 12, words((extra_descriptor, *args)))
        check_planes(trace, extra_descriptor, bytes_of(extra))
        check_planes(trace, viewport, bytes_of(view))
    icon = (0xfb6, 0x99c0) if demo else (0x1f0e, 0x1196)
    for i in range(32):
        side, unit, x, y = i % 9, i % 16, 16 + i, 2 + 4*i
        trace.group = f"{version} city production icon {i}, mask {key}"
        trace.command(10, *icon, 10, words([extra_descriptor, side, unit, x, y]))
        lib.w1_draw_city_production_unit_icon(ct.byref(sprites), ct.byref(extra), side, unit, x, y)
        check_planes(trace, extra_descriptor, bytes_of(extra))
    if not demo:
        # The report renderer takes its drawing origin from the active window.
        trace.write(0xae2e, words([0x1e40]))
        trace.write(0x1e40, words([extra_descriptor, 22, 12]))
        trace.write(0x8712, words([1]))
        trace.write(0x24b0, words([1]))
        for index in range(32):
            side, unit = index % 8, index % 16
            x, y = 20 + index, 24 + index * 3
            trace.group = f"retail report icon {index}, mask {key}"
            trace.command(10, 0x100c, 0x0d7c, 8, words([side, unit, x, y]))
            lib.w1_draw_report_army_icon(ct.byref(extra), ct.byref(sheet), side, unit, x+22, y+12, key)
            check_planes(trace, extra_descriptor, bytes_of(extra))
    trace.execute(dosbox, research / "decompilation", version, files={file: raw})
    assert changed_items >= 12 and changed_armies >= 12, (changed_items, changed_armies)
    lib.w1_release_picture(ct.byref(view))
    lib.w1_release_picture(ct.byref(sheet))
    lib.w1_release_picture(ct.byref(extra))
    print(f"{version} {file} key {key}: 18 item, 18 army and 18 two-surface stack and 32 city icon draws matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    parser.add_argument("installation", type=Path)
    parser.add_argument("dosbox", type=Path)
    parser.add_argument("library", type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for demo, key in ((False, 0), (False, 13), (True, 0)):
        with tempfile.TemporaryDirectory() as temp:
            compare(lib, demo, key, args.research, args.installation, args.dosbox, Path(temp))
