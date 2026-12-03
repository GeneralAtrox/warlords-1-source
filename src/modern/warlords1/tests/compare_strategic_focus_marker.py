"""Replay the original strategic focus sprite, background save and erase."""

import argparse
import ctypes as ct
from pathlib import Path
from zipfile import ZipFile

from compare_board_overlays import B, Picture
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_terrain_view import addresses
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


def planes(trace, label, picture, offset, count, plane_count=4):
    for plane in range(plane_count):
        trace.capture(f"{label} {plane}", offset, count, picture + 10 + plane * 2)


def pixels(trace, label, width, plane_count=4):
    return [
        sum(((trace.captures[f"{label} {plane}"][x // 8] >> (7 - x % 8)) & 1) << plane
            for plane in range(plane_count))
        for x in range(width)
    ]


def compare_raster(lib, research, dosbox, installation, edition, key):
    demo = edition == "demo-1.02"
    anchors = ((7, 8), (46, 62), (108, 152))
    file = "ARMIES.LBM" if demo else ("ARMIES.PCK" if key == 0 else "EARMIES.PCK")
    if demo:
        with ZipFile(research.parent / "references/WARLRD.ZIP") as archive:
            asset = archive.read(file)
        sheet, mask, mask_flag, frame, backing, context, focus = (
            0x3BC, 0x3DA, 0x2CA, 0x7CD4, 0x2B10, 0xA0C6, 0xA0BE)
        mask_build, draw, erase = "1000:73be", "1000:aac2", "1000:aa90"
        hide, show, planar = "1000:7222", "1000:71e2", 0x7BD8
    else:
        asset = (installation / "PICTS" / file).read_bytes()
        sheet, mask, mask_flag, frame, backing, context, focus = (
            0x3FC, 0x41A, 0x2EC, 0x880E, 0x340C, 0xAE2E, 0xAE26)
        mask_build, draw, erase = "17f0:0662", "1b90:0cdc", "1b90:0caa"
        hide, show, planar = "17f0:04c6", "17f0:0486", 0x8712
    configure, load, allocate, *_ = addresses(demo)
    trace = Trace()
    trace.group = "load original strategic focus bitmap and build its transparency mask"
    trace.command(10, *configure, 2, words([1]))
    trace.write(planar, words([1]))
    for picture in (sheet, mask, frame, backing):
        trace.write(picture, bytes(30))
    trace.write(mask_flag, words([0]))
    trace.write(0x1E80, b"\0" + file.encode("ascii") + b"\0")
    trace.invoke(load, (sheet, 0x1E81) if demo else (sheet, 0x1E80, 0x1E81), 0 if demo else 1)
    trace.expect(sheet + 4, words([640, 200, 40]))
    event(trace, address(mask_build), [mask_flag, sheet, mask, key])
    trace.invoke(allocate, [frame, 640, 200], 1)
    trace.invoke(allocate, [backing, 19, 9], 1)
    # The graphics context targets the planar picture and has zero client origin.
    trace.write(context, words([0x1EC0]))
    trace.write(0x1EC0, words([frame, 0, 0]))
    for target in (hide, show):
        trace.write(address(target)[1], b"\xcb", address(target)[0])
    for row in range(9):
        source = (128 + row) * 80 + 96 // 8
        planes(trace, f"source {row}", sheet, source, 3)
        planes(trace, f"mask {row}", mask, source, 3, 1)

    for x, y in anchors:
        trace.group = f"draw and erase focus marker at strategic anchor {x},{y}"
        trace.write(focus, words([x, y, 19, 9]))
        x_pixel, y_pixel = 411 + 2 * x, 7 + y
        aligned = x_pixel // 8
        for plane in range(4):
            trace.write(0, bytes(16000), frame + 10 + 2 * plane)
        for row in range(9):
            target = (y_pixel + row) * 80 + aligned
            for plane in range(4):
                pattern = bytes((0xA5 + row * 11 + plane * 31 + byte * 7) & 255 for byte in range(4))
                trace.write(target, pattern, frame + 10 + 2 * plane)
            planes(trace, f"before {x} {row}", frame, target, 4)
        trace.invoke(address(draw), [], 1)
        planes(trace, f"frame {x}", frame, 0, 16000)
        for row in range(9):
            target = (y_pixel + row) * 80 + aligned
            planes(trace, f"drawn {x} {row}", frame, target, 4)
        event(trace, address(erase), [])
        for row in range(9):
            target = (y_pixel + row) * 80 + aligned
            planes(trace, f"erased {x} {row}", frame, target, 4)

    trace.execute(dosbox, research, edition, files={file: asset})
    sprite_planes = [(B * 16000)() for _ in range(4)]
    sprite = Picture(640, 200, 80, (ct.POINTER(B) * 4)(*sprite_planes))
    opaque_colors = set()
    for row in range(9):
        source = pixels(trace, f"source {row}", 19)
        mask_bits = pixels(trace, f"mask {row}", 19, 1)
        assert mask_bits == [int(color == key) for color in source]
        opaque_colors.update(color for color in source if color != key)
        sprite_offset = (128 + row) * 80 + 96 // 8
        for plane in range(4):
            sprite_planes[plane][sprite_offset:sprite_offset + 3] = trace.captures[f"source {row} {plane}"]
        for x, _ in anchors:
            before = pixels(trace, f"before {x} {row}", 32)
            expected = before.copy()
            shift = (411 + 2 * x) % 8
            for column, color in enumerate(source, shift):
                if color != key:
                    expected[column] = color
            assert pixels(trace, f"drawn {x} {row}", 32) == expected, (edition, key, x, row)
            assert pixels(trace, f"erased {x} {row}", 32) == before, (edition, key, x, row)
    assert opaque_colors == ({1, 5} if key == 0 else {8, 15}), (edition, key, opaque_colors)

    for x, y in anchors:
        frame_planes = [(B * 16000)() for _ in range(4)]
        frame = Picture(640, 200, 80, (ct.POINTER(B) * 4)(*frame_planes))
        for row in range(9):
            target = (7 + y + row) * 80 + (411 + 2 * x) // 8
            for plane in range(4):
                frame_planes[plane][target:target + 4] = trace.captures[f"before {x} {row} {plane}"]
        lib.w1_draw_focus_marker(ct.byref(sprite), ct.byref(frame), x, y, key)
        for plane in range(4):
            native = bytes(frame_planes[plane])
            original = trace.captures[f"frame {x} {plane}"]
            assert native == original, (edition, key, x, plane,
                                        next(i for i, pair in enumerate(zip(native, original)) if pair[0] != pair[1]))
    print(f"{edition}: complete native and DOS focus planes match at three anchors, transparent color {key}.")


def compare_visibility(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        frame, copy, city_layer, army_count, faction = 0x7CD4, 0x99C0, 0x1B8A, 0x9F6A, 0x7378
        redraw, present, draw, erase, wait, overlay = (
            "1000:5c1c", "1000:5cb8", "1000:aac2", "1000:aa90", "1000:4086", "1fb6:7e92")
        reports = ("1fb6:7f6e", "1fb6:80e4", "1fb6:7bfe", "1fb6:5e5a",
                   "1fb6:6062", "1fb6:8014", "1fb6:8190")
        finish, close, repeat, cancel, arrivals, notices = (
            "1fb6:91a8", "1fb6:8c76", "1fb6:9784", "1fb6:9810", "1fb6:22c8", "1fb6:91ea")
        city, production_city, gold = 0x3A90, 0x954A, 0x17DC
        stubs = ("1000:7222", "1000:71e2", "1fb6:6b48", "1fb6:8744",
                 "1fb6:87f2", "1fb6:6c00", "1fb6:e396", "1fb6:e3b4",
                 "1000:ab42", "1fb6:8298", "1fb6:8452")
    else:
        frame, copy, city_layer, army_count, faction = 0x880E, 0xA6B0, 0x2490, 0xACC8, 0x7EA6
        redraw, present, draw, erase, wait, overlay = (
            "16c7:0150", "16c7:01ec", "1b90:0cdc", "1b90:0caa", "1312:2016", "2e41:0296")
        reports = ("2e41:0372", "2e41:04e8", "2e41:0002", "2c6f:0008",
                   "2c6f:0210", "2e41:0418", "2e41:0594", "200c:22b6")
        finish, close, repeat, cancel, arrivals, notices = (
            "2f0e:091a", "2f0e:03f8", "2f0e:0f26", "2f0e:0fe6", "277d:0286", "2f0e:095c")
        city, production_city, gold = 0x4632, 0xA352, 0x20E0
        stubs = ("17f0:04c6", "17f0:0486", "2d3c:0000", "2e41:0b48",
                 "2e41:0bf6", "2d3c:00b8", "34ef:0000", "34ef:001e",
                 "1c65:000c", "2e41:069c", "2e41:0856")
    trace = Trace()
    for target in stubs:
        hook(trace, target, "xor ax,ax; .byte 0xcb")
    hook(trace, arrivals, "xor ax,ax; .byte 0xcb")
    hook(trace, notices, "mov ax,[0x548]; .byte 0xcb")
    hook(trace, draw, "mov word ptr [0x540],1; inc word ptr [0x542]; .byte 0xcb")
    hook(trace, erase, "mov word ptr [0x540],0; .byte 0xcb")
    hook(trace, wait, "mov ax,[0x540]; mov [0x544],ax; .byte 0xcb")
    hook(trace, overlay, "inc word ptr [0x546]; .byte 0xcb")
    copy_callback = f"""
        push bp; mov bp,sp; cmp word ptr [bp+16],{frame:#x}; jne done;
        cmp word ptr [bp+12],224; jne done; cmp word ptr [bp+18],408; jne done;
        mov word ptr [0x540],0; done: pop bp; .byte 0xcb
    """
    trace.pointer(copy, 0x580)
    trace.write(0x580, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(copy_callback)[0]))
    trace.write(army_count, words([0]))
    trace.write(faction, words([0]))

    trace.group = "normal map and scratch presenter restore the marker after the full copy"
    trace.write(0x540, words([1, 0, 255]))
    trace.write(city_layer, words([0]))
    trace.invoke(address(redraw), [1, 1], 1)
    trace.expect(0x540, words([1, 1]))
    event(trace, address(present), [])
    trace.expect(0x540, words([1, 2]))
    trace.expect(city_layer, words([1]))

    trace.group = "strategic redraw caches only the normal map with city marks"
    trace.write(0x540, words([1, 0, 255, 0]))
    trace.write(city_layer, words([0]))
    for cities, force, result, builds, city_builds in (
        (1, 0, 1, 1, 1),
        (1, 0, 0, 1, 1),
        (1, 1, 1, 2, 2),
        (0, 0, 1, 3, 2),
        (0, 0, 1, 4, 2),
        (1, 0, 1, 5, 3),
    ):
        trace.invoke(address(redraw), [cities, force], result)
        trace.expect(0x540, words([1, builds, 255, city_builds]))
        trace.expect(city_layer, words([cities]))

    trace.group = "finish setup refreshes the city map once production notices have drained"
    trace.write(0x540, words([1, 0, 255, 0, 1]))
    trace.invoke(address(finish), [], 1)
    trace.expect(0x540, words([1, 0, 255, 0]))
    trace.write(0x548, words([0]))
    trace.invoke(address(finish), [], 0)
    trace.expect(0x540, words([1, 1, 255, 1]))
    trace.expect(city_layer, words([1]))

    trace.group = "city order repeats and vector cancellation clear city marks until the panel closes"
    trace.write(production_city, words([0]))
    trace.write(city + 0x4C, words([0]))
    trace.write(city + 0x42, b"\x01")
    trace.write(gold, words([100]))
    event(trace, address(repeat), [])
    trace.expect(0x540, words([1, 2, 255, 1]))
    trace.expect(city_layer, words([0]))
    event(trace, address(cancel), [])
    trace.expect(0x540, words([1, 3, 255, 1]))
    trace.expect(city_layer, words([0]))
    event(trace, address(present), [])
    trace.expect(city_layer, words([0]))
    event(trace, address(close), [])
    trace.expect(0x540, words([1, 5, 255, 2]))
    trace.expect(city_layer, words([1]))

    report_names = ("Cities", "Gold", "Winning", "Army Info", "Find Heroes",
                    "Armies", "Production", "Special Locations")
    for index, entry in enumerate(reports):
        trace.group = f"marker while the original {report_names[index]} report is visible"
        trace.write(0x540, words([1, 0, 255]))
        trace.write(city_layer, words([1]))
        trace.invoke(address(entry), [], 1)
        trace.expect(0x540, words([1]))
        trace.expect(0x544, words([int(index < 3)]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: strategic marker visibility matched normal redraw and {len(reports)} reports.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument("--installation", required=True, type=Path, help="retail DOS installation with PICTS")
    parser.add_argument("--library", required=True, type=Path, help="compiled gameplay probe library")
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    lib.w1_draw_focus_marker.argtypes = (ct.POINTER(Picture), ct.POINTER(Picture), ct.c_int, ct.c_int, ct.c_uint)
    lib.w1_draw_focus_marker.restype = None
    for edition in EDITIONS:
        compare_raster(lib, args.research, args.dosbox, args.installation, edition, 0)
        compare_visibility(args.research, args.dosbox, edition)
    compare_raster(lib, args.research, args.dosbox, args.installation, "retail-2.10", 13)


if __name__ == "__main__":
    main()
