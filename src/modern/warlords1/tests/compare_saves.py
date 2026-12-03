"""Execute original game load/save code and compare its files and gameplay state with C."""
import argparse
import ctypes as ct
import hashlib
from pathlib import Path
import os
import random
import struct
import tempfile

from compare_armies import Army, I, View
from compare_dos import EDITIONS
from compare_gameplay import Diplomacy, Trace, words
from compare_inventory import World as Inventory
from compare_production import Production, LAYOUT as PRODUCTION


B = ct.c_uint8
class SavedGame(ct.Structure):
    _fields_ = [("name", B * 16), ("prod", Production), ("inv", Inventory), ("dip", Diplomacy),
                ("view", View), ("income", I * 8), ("city_counts", I * 8), ("alive", I * 8),
                ("players", B * 160), ("army_offset", ct.c_uint16), ("aa60", I), ("turn", I),
                ("moves", I), ("costs", I * 12), ("group_count", I), ("hero_names", B * 800),
                ("word7ea8", I), ("seer", I), ("oracle", I), ("surrender", I), ("difficulty", I * 8),
                ("war_over", I), ("observe", I * 8), ("enhance", I * 8), ("used_names", B * 100),
                ("suffix", I), ("intense", I)]


# DGROUP destinations of the distinct fread/fwrite instructions in the two DOS programs.
FIELDS = (
    ("inv.sites", 0x7ec6, 0x7398), ("prod.upkeep", 0x20be, 0x17ba), ("income", 0x20ce, 0x17ca),
    ("city_counts", 0x20ae, 0x17aa), ("players", 0x20de, 0x17da), ("inv.items", 0x217e, 0x187a),
    ("prod.serials", 0x6cc0, 0x612a), ("alive", 0x2322, 0x1a1e), ("army_offset", 0xb2e2, 0xa56a),
    ("aa60", 0xaa60, 0x9d52), ("turn", 0xb6d4, 0xa8f6), ("moves", 0xb716, 0xa944),
    ("costs", 0xcfa8, 0xc184), ("group_count", 0xad5e, 0x9ffc), ("hero_names", 0xcc88, 0xbeb4),
    ("inv.active", 0x65be, 0x5a28), ("view.top", 0xad60, 0x9ffe), ("view.left", 0xb712, 0xa940),
    ("view.bottom", 0xd1ca, 0xc3a8), ("view.right", 0xb6f6, 0xa920), ("view.x", 0xaf00, 0xa194),
    ("view.y", 0xaf04, 0xa198), ("dip.human", 0x7e86, 0x7358), ("prod.player", 0x7ea6, 0x7378),
    ("word7ea8", 0x7ea8, 0x737a), ("dip.hostility", 0xb804, 0xaa2e), ("dip.target", 0xcc74, 0xbea0),
    ("seer", 0x2478, 0x1b72), ("oracle", 0x247a, 0x1b74), ("surrender", 0x2474, 0x1b6e),
    ("difficulty", 0x7e96, 0x7368), ("war_over", 0x2476, 0x1b70), ("observe", 0x208e, None),
    ("enhance", 0x209e, None), ("used_names", 0xb32e, None), ("suffix", 0xae24, None),
    ("intense", 0x2088, None))

LAYOUT = {
    "retail-2.10": ((0x9f,0x1a5), (0x9f,0x7b4), 0x9dfc, 0xa6b8, 0xa6da, 0x92b4, 0x92b6, 0xacc8, 0x47c00),
    "demo-1.02": ((0,0x0ae6), (0,0x1041), 0x92c2, 0x99c8, 0x99da, 0x878a, 0x878c, 0x9f6a, 0x410f0),
}
FIXTURE_HASH = "1a1ea7f13fbcccc2199996de578f3ea8f3b41e71d03621ae18e9479b10d3884f"


def mirror(operation, state, pool, tiles, version):
    _, _, _, _, _, army_seg, map_seg, high, _ = LAYOUT[version]
    demo = int(version == "demo-1.02")
    operation(0, bytes(pool), army_seg)
    operation(0x42, bytes(tiles), map_seg)
    operation(high, words([state.prod.high]))
    operation(PRODUCTION[version][2], bytes(state.prod.cities))
    for label, retail_addr, demo_addr in FIELDS:
        address = demo_addr if demo else retail_addr
        if address is None:
            continue
        data = state
        path = label.split(".")
        for part in path[:-1]:
            data = getattr(data, part)
        field = getattr(type(data), path[-1])
        length = 720 if demo and label == "hero_names" else field.size
        operation(address, ct.string_at(ct.addressof(data) + field.offset, length))


def fresh_state(rng, version, code):
    state = SavedGame()
    pool = (Army * 2000).from_buffer_copy(rng.randbytes(48000))
    tiles = (ct.c_uint16 * (109*156)).from_buffer_copy(rng.randbytes(109*156*2))
    state.prod.pool, state.prod.tiles = pool, tiles
    _, _, city_addr, _, port_seg, corners, _, _ = PRODUCTION[version]
    ds = LAYOUT[version][-1]
    hdr = 16 * struct.unpack_from("<H", code, 8)[0]
    port_table = hdr + 16 * struct.unpack_from("<H", code, ds + port_seg)[0]
    ct.memmove(ct.addressof(state.prod.cities), code[ds+city_addr:ds+city_addr+8000], 8000)
    state.prod.dx[:], state.prod.dy[:] = struct.unpack_from("<13h", code, port_table), struct.unpack_from("<13h", code, port_table+26)
    state.prod.tx[:], state.prod.ty[:] = struct.unpack_from("<4h", code, ds+corners), struct.unpack_from("<4h", code, ds+corners+8)
    return state, pool, tiles


class SaveSlot(ct.Structure):
    _fields_ = [("label", ct.c_char * 17), ("occupied", ct.c_int), ("compatible", ct.c_int)]


def compare_frame_pixels(version, lib, research, dosbox):
    from compare_board_overlays import Picture, bytes_of
    from compare_terrain_view import addresses, check_planes

    demo = version == "demo-1.02"
    t = Trace()
    configure, _, allocate, *_ = addresses(demo)
    screen, context, rect = 0x1e00, 0x1e40, 0x1f00
    t.command(10, *configure, 2, words([1]))
    t.write(screen, bytes(30))
    t.invoke(allocate, (screen, 640, 200), 1)
    t.command(10, *((0, 0x7568) if demo else (0x870, 0x0c)), 0)
    t.write(0x7bd8 if demo else 0x8712, words([1]))  # Four-plane destination.
    t.write(0x1baa if demo else 0x24b0, words([1]))
    t.write(0xa0c6 if demo else 0xae2e, words([context]))
    t.write(context, words([screen, 0, 0]))
    picture = Picture()
    assert lib.w1_create_picture(ct.byref(picture), 640, 200)
    try:
        for plane in range(4):
            pixels = random.Random(536 + plane).randbytes(picture.stride * picture.height)
            ct.memmove(picture.planes[plane], pixels, len(pixels))
            t.write(0, pixels, screen + 10 + 2 * plane)
        for top, bottom in ((8, 15), (5, 2), (6, 6)):
            for x in (67, 258):
                for y in (26, 46, 66, 86):
                    t.write(rect, words([x, y, 125, 11]))
                    t.command(3, *((0xfb6, 0xe5d0) if demo else (0x24ef, 0x23a)),
                              6, words([rect, top, bottom]))
                    t.checks.append(("draw frame", None))
                    lib.w1_draw_beveled_frame(ct.byref(picture), x, y, 125, 11, top, bottom)
            check_planes(t, screen, bytes_of(picture))
        from compare_endgame import hook
        hook(t, "1fb6:e22e" if demo else "34b7:0218", ".byte 0xcb")
        hook(t, "1fb6:e268" if demo else "34b7:0252", ".byte 0xcb")
        for width, height in ((402, 100), (265, 86)):
            client = (I * 4)()
            lib.w1_position_dialog(client, 640, 200, width, height, 0)
            # Paint the original style into the offscreen image using its outer origin.
            t.write(context + 2, words([client[0] - 14, client[1] - 7]))
            t.write(0x5146, words([width + 28, height + 14]))
            for vga in (0, 1):
                t.write(0x7bdc if demo else 0x8716, words([vga]))
                t.command(3, *((0xfb6, 0xf2ca) if demo else (0x25c5, 0x1d4)),
                          8, words([0x5100, 0, 2, 0]))
                t.checks.append(("paint window border", None))
                lib.w1_draw_dialog_border(ct.byref(picture), client, vga)
                check_planes(t, screen, bytes_of(picture))
        t.execute(dosbox, research, version)
        print(f"{version}: all four pixel planes matched after 24 bevel draws and four window border draws.")
    finally:
        lib.w1_release_picture(ct.byref(picture))


class SlotEditor(ct.Structure):
    _fields_ = [("text", ct.c_ubyte * 20), ("cursor", I), ("end", I), ("alert", I)]


def compare_slot_editor(version, lib, research, dosbox):
    from compare_endgame import hook

    demo = version == "demo-1.02"
    t = Trace()
    ignored = (("1000:7222", "1000:71e2", "1fb6:e386", "1fb6:edb8", "1fb6:ef24", "2fac:7f2e")
               if demo else ("17f0:04c6", "17f0:0486", "34b7:0370", "3587:00a2", "3587:020e", "39e5:2ef2"))
    for target in ignored:
        hook(t, target, "xor ax,ax; .byte 0xcb")
    hook(t, "1000:1ddc" if demo else "1224:0004", "inc word ptr [0x5102]; .byte 0xcb")
    hook(t, "1fb6:da24" if demo else "3457:000e",
         "push bp; mov bp,sp; push bx; push si; mov bx,[bp+10]; mov si,[0x5100]; "
         "mov ax,[si]; mov word ptr [bx],7; mov [bx+2],ax; add word ptr [0x5100],2; "
         "pop si; pop bx; pop bp; .byte 0xcb")
    cases = [(13,), (8, 13), (ord('X'), 13), (0x14f, ord('!'), 13),
             (0x14d, 0x153, 0x14f, 13), (0x14d, 0x14b, 0x14b, 13),
             (*b"0123456789abcd", 13), (*b"0123456789abcdefgh", 13),
             (ord('{'), ord('z'), 13), (0x147, 0x153, 0x147, 13)]
    cases.extend((ord('X'), k) for k in (9, 27, 0x10f, 0x148, 0x150))
    for width in ((15,) if demo else (15, 19)):
        for label in (b"", b"Old save", b"abcdefghijklmnopqrs"[:width]):
            for keys in cases:
                initial = (label + b"\0").ljust(width + 1, b"X")
                editor = SlotEditor()
                editor.text[:len(label)] = label
                alerts = 0
                for key in keys:
                    exit_key = lib.w1_edit_board_text(ct.byref(editor), width, key)
                    alerts += editor.alert
                assert exit_key == keys[-1]
                t.write(0x5100, words([0x5140, 0]))
                t.write(0x5140, words(keys))
                t.write(0x5200, initial)
                t.invoke((0, 0x61e0) if demo else (0x6e8, 0x0504), (0x5200, 0, 0, width, 8 * width + 1, 0, 0), exit_key)
                t.expect(0x5102, words([alerts]))
                t.expect(0x5200, bytes(editor.text[:width]) + initial[width:] if exit_key == 13 else initial)
    t.execute(dosbox, research, version)
    print(f"{version}: {45 if demo else 90} original save and hero editing sessions matched, including exit keys and alerts.")


class SaveControls(ct.Structure):
    _fields_ = [(name, I) for name in ("selected", "rows", "button", "enabled", "button32")]


def compare_dialog_placement(version, lib, research, dosbox):
    from compare_endgame import hook

    demo = version == "demo-1.02"
    screen_size = 0x9f72 if demo else 0xacd4
    bounds = 0x9714 if demo else 0xa4fe
    client = (I * 4)()
    window = 0x5100
    t = Trace()
    # The style callback pushes and pops a drawing context even for a layout query.
    hook(t, "1fb6:e22e" if demo else "34b7:0218", ".byte 0xcb")
    hook(t, "1fb6:e268" if demo else "34b7:0252", ".byte 0xcb")
    for width, height in ((402, 100), (401, 101), (643, 207)):
        for placement in range(16):
            t.write(screen_size, words([640, 200]))
            lib.w1_position_dialog(client, 640, 200, width, height, placement)
            t.invoke((0xfb6, 0xeca8) if demo else (0x2552, 0x2e2),
                     (placement, width, height), bounds)
            t.expect(bounds, bytes(client))
            # Resolve the window style exactly as the save dialog opener does.
            # The callback address below is checked against the on-disk style pointer.
            t.command(3, *((0xfb6, 0xf2ca) if demo else (0x25c5, 0x1d4)),
                      8, words([window, 0, 4, bounds]))
            t.checks.append(("measure frame", None))
            t.expect(window + 0x80, words([0, 0, width, height]))
            t.expect(bounds, words([client[0] - 14, client[1] - 7, width + 28, height + 14]))
    image = (research / version / EDITIONS[version][0]).read_bytes()
    ds = LAYOUT[version][-1]
    style, = struct.unpack_from("<H", image, ds + (0x7bba if demo else 0x86ec))
    assert struct.unpack_from("<HH", image, ds + style + 2) == (
        (0xf2ca, 0xfb6) if demo else (0x1d4, 0x25c5))
    t.execute(dosbox, research, version)
    print(f"{version}: 48 original dialog placements and outer frame bounds matched.")


def compare_slot_frames(version, research, dosbox):
    from compare_endgame import hook

    demo = version == "demo-1.02"
    t = Trace()
    # Leave the original dialog, rectangle construction and bevel renderer running.
    # Record device-level line draws and peripheral requests in a private scratch area.
    bypass = (("1000:7222", "1000:71e2", "1fb6:eca8", "1fb6:e9d2", "1000:33fa") if demo
              else ("17f0:04c6", "17f0:0486", "3552:02e2", "3552:000c", "1312:104e"))
    for target in bypass:
        hook(t, target, "xor ax,ax; .byte 0xcb")
    color, horizontal, vertical = (("1fb6:e396", "1fb6:de0e", "1fb6:de40") if demo
                                   else ("34ef:0000", "3486:0108", "3486:013a"))
    hook(t, color, "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x5002],ax; pop bp; .byte 0xcb")
    for kind, target in enumerate((horizontal, vertical)):
        hook(t, target, f"push bp; mov bp,sp; push bx; mov bx,[0x5000]; mov word ptr [bx],{kind};"
             "mov ax,[bp+6]; mov [bx+2],ax; mov ax,[bp+8]; mov [bx+4],ax;"
             "mov ax,[bp+10]; mov [bx+6],ax; mov ax,[0x5002]; mov [bx+8],ax;"
             "add bx,10; mov [0x5000],bx; pop bx; pop bp; .byte 0xcb")
    prompt, refresh = (("1000:4086", "1000:0454") if demo else ("1312:2016", "1000:048e"))
    for target, scratch in ((prompt, 0x5004), (refresh, 0x5008)):
        hook(t, target, f"push bp; mov bp,sp; mov ax,[bp+6]; mov [{scratch}],ax; pop bp; .byte 0xcb")
    hook(t, "1000:008e", "inc word ptr [0x5006]; .byte 0xcb")
    for vga in (0, 1):
        for mode, drive in enumerate(("A", "B", "C")):
            t.write(0x5000, words([0x5010, 0, 0, 0, 0xffff]))
            t.write(0x7bdc if demo else 0x8716, words([vga]))
            t.write(0xa56e if demo else 0xb2e8, drive.encode() + b":\0")
            t.command(3, *((0, 0x87e8) if demo else (0x888, 0x11a8)), 2, words([mode]))
            t.checks.append(("dialog open", None))
            t.expect(0x5000, words([0x5010 + 32 * 10]))
            message = (0x2644 if demo else 0x2f96) if drive in ("A", "B") else 0
            t.expect(0x5004, words([message, int(bool(message)), mode]))
            edges = []
            for x in (67, 258):
                for y in (26, 46, 66, 86):
                    top = [0, x, y, 125, 5 if vga else 8, 1, x, y, 11, 5 if vga else 8]
                    bottom = [1, x + 124, y, 11, 2 if vga else 15,
                              0, x, y + 10, 125, 2 if vga else 15]
                    edges.extend(bottom + top if vga else top + bottom)
            t.expect(0x5010, words(edges))
    t.execute(dosbox, research, version)
    print(f"{version}: 192 dialog edge draws matched, including both palette modes and disk prompts.")


def compare_controls(version, lib, research, dosbox):
    from compare_endgame import hook

    demo = int(version == "demo-1.02")
    selected, labels = LAYOUT[version][3:5]
    slots = (SaveSlot * 8)()
    for index, slot in enumerate(slots):
        slot.occupied = index % 3 != 0
        slot.compatible = index % 2 == 0
    t = Trace()
    t.write(selected + 2, words(s.occupied for s in slots))
    if not demo:
        t.write(selected + 18, words(s.compatible for s in slots))
    color = 0x1cd2 if demo else 0x25d8
    t.write(color, words([3, 7]))
    # Capture ten ordered control updates followed by the eight label draws.
    # DS:5000 is scratch inside the private probe, separate from the slot tables.
    def recorder(target, arguments):
        body = "push bp; mov bp,sp; push bx; mov bx,word ptr [0x5000];"
        for pos, arg in enumerate(arguments):
            body += f"mov ax,word ptr {arg}; mov word ptr [bx+{2*pos}],ax;"
        body += f"add bx,{2*len(arguments)}; mov word ptr [0x5000],bx; pop bx; pop bp; .byte 0xcb"
        hook(t, target, body)

    recorder("1000:3c8e" if demo else "1312:1b0e", ("[bp+6]", "[bp+8]"))
    hook(t, "1fb6:e386" if demo else "34b7:0370",
         "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x5002],ax; pop bp; .byte 0xcb")
    recorder("1fb6:ef24" if demo else "3587:020e",
             ("[bp+6]", "[bp+8]", "[bp+10]", "[bp+12]", "[0x5002]"))
    for mode in range(3):
        for initial in range(-1, 8):
            controls = SaveControls(initial)
            lib.w1_refresh_save_controls(ct.byref(controls), demo, mode, slots)
            t.write(0x5000, words([0x5010]))
            t.write(selected, words([initial]))
            t.command(3, 0, 0x454 if demo else 0x48e, 2, words([mode]))
            t.checks.append(("refresh return", None))
            t.expect(selected, words([controls.selected]))
            calls = []
            for row in reversed(range(8)):
                calls.extend([36 + row, (controls.rows >> row) & 1])
            for row in reversed(range(8)):
                calls.extend([70 if row < 4 else 261, 28 + 20 * (row % 4), labels + row * 16,
                              121, 3 if row == controls.selected else 7])
            calls.extend([controls.button, controls.enabled, 32, controls.button32])
            t.expect(0x5010, words(calls))
    t.execute(dosbox, research, version)
    print(f"{version}: matched all control updates and label draws for 27 dialog states.")


def compare_slots(version, lib, research, dosbox):
    demo = int(version == "demo-1.02")
    selected, labels = LAYOUT[version][3:5]
    occupied = selected + 2
    files = {}
    for index, marker in ((0, 2000), (2, 1999), (3, 2001), (7, 2000)):
        filename = f"war{index + 1}.sav"
        files[filename] = struct.pack("<16sH", f"Game {index + 1}".encode(), marker)
    slots = (SaveSlot * 8)()
    slots[3].compatible = 1  # An occupied wrong-version slot on a rescan.
    trace = Trace()
    # Trace.execute mounts C: as the current drive. Reuse the first slot label
    # before scanning and check both ends of the caller's output buffer.
    drive = (0x1fac, 0x7f5c) if demo else (0x29e5, 0x2f20)
    trace.write(labels, b"!!!!!")
    trace.invoke(drive, [labels + 1], 0)
    trace.expect(labels, b"!\x03\x00!!")
    trace.command(3, 0, 0x01aa if demo else 0x01e4, 2, words([labels + 1]))
    trace.checks.append(("format drive prefix", None))
    trace.expect(labels, b"!c:\x00!")
    trace.write(0xa56e if demo else 0xb2e8, b"\0")
    if not demo:
        trace.write(occupied + 16, words(slot.compatible for slot in slots))
    with tempfile.TemporaryDirectory() as directory:
        old = Path.cwd()
        try:
            os.chdir(directory)
            for filename, data in files.items():
                Path(filename).write_bytes(data)
            lib.w1_scan_saved_game_slots(demo, slots)
        finally:
            os.chdir(old)
    trace.command(3, 0, 0x8e, 0)
    trace.checks.append(("scan return", None))
    trace.expect(selected, words([-1]))
    trace.expect(occupied, words(slot.occupied for slot in slots))
    if not demo:
        trace.expect(occupied + 16, words(slot.compatible for slot in slots))
    for index, slot in enumerate(slots):
        trace.expect(labels + index * 16, slot.label + b"\0")
    trace.execute(dosbox, research, version, files=files)
    print(f"{version}: eight original slot labels and availability flags matched.")


def compare(version, lib, research, dosbox, fixture):
    demo = int(version == "demo-1.02")
    read, write, filename, slot, slot_name, _, _, _, _ = LAYOUT[version]
    rng = random.Random(75035)
    code = (research/version/EDITIONS[version][0]).read_bytes()
    files, expected_files, trace = {}, {}, Trace()
    observed_recruits = 0
    with tempfile.TemporaryDirectory() as temp:
        scratch = Path(temp)
        for case, slots in enumerate((0, 1, 2000, 10)):
            trace.group = f"{version} save case {case}"
            source, pool, tiles = fresh_state(rng, version, code)
            source.prod.high = slots
            # Every slot is distinguishable, including the edition-only tail and unused bytes.
            for label, _, _ in FIELDS:
                data = source
                parts = label.split(".")
                for part in parts[:-1]:
                    data = getattr(data, part)
                field = getattr(type(data), parts[-1])
                ct.memmove(ct.addressof(data) + field.offset, rng.randbytes(field.size), field.size)
            source.name[:] = rng.randbytes(16)
            for city in source.prod.cities:
                ct.memmove(ct.addressof(city), rng.randbytes(100), 100)
            file = scratch / "NATIVE.SAV"
            assert lib.w1_test_save(bytes(file), demo, ct.byref(source)) == 1
            synthetic = file.read_bytes()
            mirror(trace.write, source, pool, tiles, version)
            trace.write(slot, words([0]))
            trace.write(slot_name, bytes(source.name))
            output = f"S{case}.SAV"
            trace.write(filename, output.encode() + b"\0")
            trace.invoke(write, (), 1)
            expected_files[output] = synthetic

            real_case = case == 3 and not demo
            sample = fixture if real_case else synthetic
            files[f"L{case}.SAV"] = sample
            file.write_bytes(sample)
            loaded, pool, tiles = fresh_state(rng, version, code)
            mirror(trace.write, loaded, pool, tiles, version)
            trace.write(filename, f"L{case}.SAV".encode() + b"\0")
            assert lib.w1_test_load(bytes(file), demo, ct.byref(loaded)) == 1
            trace.invoke(read, (), 1)
            mirror(trace.expect, loaded, pool, tiles, version)
            # Exercise the actual board loaders above the file reader. The default
            # loader must replace a prior selection with zero before opening war1.sav.
            default = case == 0
            selected = 0 if default else 7 - case
            slot_file = f"war{selected + 1}.sav"
            files[slot_file] = sample
            trace.write(0xa56e if demo else 0xb2e8, b"\0")
            trace.write(slot, words([6 if default else selected]))
            if default:
                entry = (0, 0x09ae) if demo else (0x9f, 0x000e)
            else:
                entry = (0, 0x09cc) if demo else (0x9f, 0x004a)
            trace.invoke(entry, (), 1)
            trace.expect(slot, words([selected]))
            trace.expect(filename, slot_file.encode() + b"\0")
            mirror(trace.expect, loaded, pool, tiles, version)
            assert bytes(loaded.name) == sample[:16]
            trace.write(slot, words([0]))
            trace.write(slot_name, bytes(loaded.name))
            output = f"R{case}.SAV"
            trace.write(filename, output.encode() + b"\0")
            trace.invoke(write, (), 1)
            assert lib.w1_test_save(bytes(file), demo, ct.byref(loaded)) == 1
            assert file.read_bytes() == sample
            expected_files[output] = sample
            if real_case:
                _, advance, _, _, port_seg, corners, dialog, group = PRODUCTION[version]
                trace.expect(0, bytes(loaded.prod.dx) + bytes(loaded.prod.dy), port_seg)
                trace.expect(corners, bytes(loaded.prod.tx) + bytes(loaded.prod.ty))
                trace.write(dialog, words([0]))
                trace.write(group, bytes(32))
                original_count = sum(unit.owner != -1 for unit in pool)
                for step in range(6):
                    trace.group = f"original turn-one save, production step {step}"
                    if step in (0, 3):
                        city, unit_type = 79, (1 if step == 0 else 2)
                        assert loaded.prod.cities[city].owner == loaded.prod.player == 0
                        gold = ct.cast(ct.byref(loaded.players, 2), ct.POINTER(I))
                        lib.w1_set_production_order(ct.byref(loaded.prod), city, unit_type, -1, gold)
                        trace.write(0xa07c, words([city]))
                        trace.write(0xa07a, words([0]))
                        trace.write(0xa06a, words([unit_type]))
                        trace.command(3, 0x100c, 0x13f4, 2, words([-1]))
                        trace.checks.append((trace.group + " production order", None))
                    answer = lib.w1_advance_city_production(ct.byref(loaded.prod))
                    trace.invoke(advance, (), answer)
                    mirror(trace.expect, loaded, pool, tiles, version)
                    output = f"P{step}.SAV"
                    trace.write(filename, output.encode() + b"\0")
                    trace.invoke(write, (), 1)
                    assert lib.w1_test_save(bytes(file), demo, ct.byref(loaded)) == 1
                    expected_files[output] = file.read_bytes()
                observed_recruits = sum(unit.owner != -1 for unit in pool) - original_count
                assert observed_recruits == 2, f"Expected two newly occupied slots, got {observed_recruits}"

        # Run the original row editor and writer together. Only the keyboard
        # editor and redraw are substituted; selection and disk I/O are original.
        occupied = slot + 2
        mode = 0x8ac0 if demo else 0x95fa
        edit = (0, 0x61e0) if demo else (0x6e8, 0x0504)
        select = (0, 0x0382) if demo else (0, 0x03bc)
        refresh = (0, 0x0454) if demo else (0, 0x048e)
        save_selected = (0, 0x0a49) if demo else (0x9f, 0x0108)
        edit_buffer = 0x8aac if demo else 0x95e6
        trace.write(mode, words([1]))
        trace.command(1, *refresh, 1, b"\xcb")
        for index, used, confirm in ((1, False, False), (2, True, False), (7, False, True),
                                     (0, True, True)):
            old_label = b"Previous label\0X" if used else b"not used\0XXXXXXX"
            trace.write(slot_name + 16 * index, old_label)
            trace.write(occupied + 2 * index, words([used]))
            # The text editor enters a one-character label, including its NUL,
            # then returns the same key as accepting or cancelling the dialog.
            stub = b"\xc7\x06" + words([edit_buffer, ord("A")]) + b"\xb8" + words([13 if confirm else 27]) + b"\xcb"
            trace.command(1, *edit, len(stub), stub)
            trace.command(3, *select, 2, words([index]))
            trace.checks.append(("row selected", None))
            trace.expect(slot, words([index if used or confirm else -1]))
            label = b"A\0" + old_label[2:] if confirm else old_label
            trace.expect(slot_name + 16 * index, label)
            if confirm:
                trace.invoke(save_selected, (), 1)
                trace.expect(occupied + 2 * index, words([1]))
                loaded.name[:] = label
                assert lib.w1_test_save(bytes(file), demo, ct.byref(loaded)) == 1
                expected_files[f"war{index + 1}.sav"] = file.read_bytes()

        trace.write(filename, b"ABSENT.SAV\0")
        trace.invoke(read, (), 0)
        if not demo:
            files["VERSION.SAV"] = bytes(16) + words([1999])
            trace.write(filename, b"VERSION.SAV\0")
            trace.invoke(read, (), 2)
        # The menu always reports the command handled. Capture its separate draw
        # callback to distinguish an absent save from a retail version mismatch.
        present = ((0, 0x1ddc), (0xfb6, 0xe386), (0, 0x4086)) if demo else (
            (0x224, 0x0004), (0x24b7, 0x0370), (0x312, 0x2016))
        for entry in present:
            trace.command(1, *entry, 1, b"\xcb")
        draw = (0xfb6, 0xee4e) if demo else (0x2587, 0x0138)
        # Far-call frame: [BP+10] is the third argument, the DOS text pointer.
        record = bytes.fromhex("55 89 e5 8b 46 0a a3") + words([slot_name]) + bytes.fromhex("5d cb")
        trace.command(1, *draw, len(record), record)
        failures = [(1, 0x23c if demo else 0x244)]
        if not demo:
            files["war3.sav"] = bytes(16) + words([1999])
            failures.append((2, 0x25d))
        for index, message in failures:
            trace.write(slot, words([index]))
            trace.write(slot_name, words([0]))
            trace.invoke((0, 0x09cc) if demo else (0x9f, 0x004a), (), 1)
            trace.expect(slot_name, words([message]))
        captured = trace.execute(dosbox, research, version, files=files, output_files=expected_files)
        for name, expected in expected_files.items():
            actual = captured[name]
            if actual != expected:
                offset = next((i for i, pair in enumerate(zip(actual, expected)) if pair[0] != pair[1]), min(len(actual), len(expected)))
                raise ValueError(f"{version} {name}: first difference at {offset}, sizes {len(actual)} / {len(expected)}")
        print(f"{version}: {len(captured)} files identical, {len(trace.checks)} DOS memory and return comparisons.")
        if not demo:
            print(f"Original turn-one fixture: two Marthos production orders, six production updates, {observed_recruits} armies recruited.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", type=Path, required=True)
    parser.add_argument("--research", type=Path, required=True, help="Warlords 1/decompilation")
    options = parser.parse_args()
    research = options.research.resolve()
    fixture = (research.parent / "references/fixtures/retail-2.10-turn-1/WAR1.SAV").read_bytes()
    if hashlib.sha256(fixture).hexdigest() != FIXTURE_HASH:
        raise ValueError("Unexpected original turn-one fixture")
    lib = ct.CDLL(str(options.library.resolve()))
    lib.w1_test_saved_game_size.restype = ct.c_size_t
    if ct.sizeof(SavedGame) != lib.w1_test_saved_game_size():
        raise ValueError("Native save state layout differs")
    for name in ("w1_test_load", "w1_test_save"):
        fn = getattr(lib, name)
        fn.argtypes, fn.restype = (ct.c_char_p, ct.c_int, ct.POINTER(SavedGame)), I
    lib.w1_advance_city_production.argtypes = (ct.POINTER(Production),)
    lib.w1_advance_city_production.restype = I
    lib.w1_set_production_order.argtypes = (ct.POINTER(Production), I, I, I, ct.POINTER(I))
    lib.w1_set_production_order.restype = None
    for edition in LAYOUT:
        compare_slot_editor(edition, lib, research, options.dosbox.resolve())
        compare_frame_pixels(edition, lib, research, options.dosbox.resolve())
        compare_dialog_placement(edition, lib, research, options.dosbox.resolve())
        compare_slot_frames(edition, research, options.dosbox.resolve())
        compare_controls(edition, lib, research, options.dosbox.resolve())
        compare_slots(edition, lib, research, options.dosbox.resolve())
        compare(edition, lib, research, options.dosbox.resolve(), fixture)
