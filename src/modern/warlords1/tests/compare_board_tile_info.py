"""Replay Inspect through the original keyboard, cursor and mouse dispatchers and both boards."""

import argparse
import ctypes as ct
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from compare_armies import Army, VERSIONS
from compare_army_cycle import Cycle
from compare_board_overlays import Picture
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_player_orders import mouse_hardware, Orders, Rules
from compare_saves import SavedGame, LAYOUT
from compare_tile_info import Info, Labels
from compare_turns import setup_trace
from compare_world_start import Setup, extract
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


def video_recorder():
    """Test resident: copy the final board's four EGA text strips before restoring text mode."""
    code = """
    mov ax, 0x3510; int 0x21
    mov [old],bx; mov [old+2],es
    lea dx,[handler]; mov ax,0x2510; int 0x21
    mov dx,0xa0; mov ax,0x3100; int 0x21
    handler:
    pushf; cmp ah,0; jne chain
    cmp al,0x0e; jne restoring
    mov byte ptr cs:[active],1; jmp chain
    restoring:
    cmp byte ptr cs:[active],1; jne chain
    mov byte ptr cs:[active],0
    pusha; push ds; push es; push cs; pop ds
    lea dx,[filename]; xor cx,cx; mov ah,0x3c; int 0x21
    jc finish
    mov bx,ax; xor bp,bp
    plane:
    mov dx,0x3ce; mov ax,bp; mov ah,al; mov al,4; out dx,ax
    push ds; push cs; pop es; mov ax,0xa000; mov ds,ax
    mov si,13520; mov di,0x400; mov cx,720; cld; rep movsw; pop ds
    mov dx,0x400; mov cx,1440; mov ah,0x40; int 0x21
    inc bp; cmp bp,4; jb plane
    mov ah,0x3e; int 0x21
    finish: pop es; pop ds; popa
    chain: popf; .byte 0x2e,0xff,0x2e; .word old
    old: .long 0
    active: .byte 0
    filename: .asciz "FRAME.BIN"
    """
    return bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(code, addr=0x100)[0])


def play_boards(a, table, cases, work):
    import win32con, win32gui
    from check_board_window import capture, game_window
    from compare_board_turns import verify

    dll = ct.CDLL(str(a.library))
    suffix = ".LBM" if a.edition == "demo-1.02" else ".PCK"
    font = Picture()
    path = a.pictures / ("FONTS" + suffix)
    if suffix == ".LBM":
        assert dll.w1_load_ilbm_pixels(ct.byref(font), bytes(path))
    else:
        assert dll.w1_load_packed_picture(ct.byref(font), b"", bytes(path))
    try:
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            shutil.copyfile(table, folder / "SCEN.DAT")
            shutil.copyfile(a.dos, folder / "WARLORDS.EXE")
            for name in ("MAIN", "STRAT", "SCENERY", "ARMIES", "CURS", "FONTS", "FANT"):
                shutil.copyfile(a.pictures / (name + suffix), folder / (name + suffix))
            (folder / "VIDEO.COM").write_bytes(video_recorder())
            batch = ["@echo off", "video.com"]
            for i, (desc, initial, end, keys, click_at, heading, detail) in enumerate(cases):
                shutil.copyfile(initial, folder / f"B{i}.SAV")
                path = folder / f"W{i}.SAV"
                (folder / f"K{i}.BIN").write_bytes(keys + b"\x1b")
                batch += [
                    f"warlords scen.dat . B{i}.SAV D{i}.SAV --seed 71 <K{i}.BIN",
                    "if errorlevel 1 goto done",
                    f"ren frame.bin P{i}.BIN",
                    "if errorlevel 1 goto done",
                ]
                with game_window([a.windows, table, a.pictures, initial, path, "--seed", "71"]) as (
                    window,
                    process,
                ):
                    if click_at:
                        _, _, cw, ch = win32gui.GetClientRect(window)
                        w, h = min(cw, ch * 4 // 3), min(ch, cw * 3 // 4)
                        px, py = click_at
                        x, y = (
                            (cw - w) // 2 + (px * w + 639) // 640,
                            (ch - h) // 2 + (py * h + 199) // 200,
                        )
                        if desc == "selected army":
                            win32gui.SendMessage(window, win32con.WM_CHAR, ord("n"), 0)
                        flags = 1 | (
                            win32con.MK_SHIFT if desc == "selected army" or i % 4 == 0 else 0
                        )
                        win32gui.SendMessage(window, win32con.WM_LBUTTONDOWN, flags, x | (y << 16))
                    elif keys.startswith(b"\0"):
                        key = win32con.VK_F9 if keys[1] == 67 else win32con.VK_F10
                        win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, 0)
                    else:
                        for c in keys:
                            win32gui.SendMessage(window, win32con.WM_CHAR, c, 0)
                    win32gui.UpdateWindow(window)
                    img = capture(window)
                    # Native display scales 640x200 to 4:3. Sample pixel centers
                    # and compare each glyph pattern, allowing palette colors to alias.
                    cw, ch = img.size
                    w, h = min(cw, ch * 4 // 3), min(ch, cw * 3 // 4)
                    colors = {}
                    for x, y, values in text_pixels(font, heading, detail):
                        color = img.getpixel(
                            (
                                (cw - w) // 2 + int((x + 0.5) * w / 640),
                                (ch - h) // 2 + int((y + 0.5) * h / 200),
                            )
                        )
                        if values in colors:
                            assert colors[values] == color, (
                                desc,
                                "Windows glyph",
                                x,
                                y,
                                values,
                                color,
                            )
                        else:
                            colors[values] = color
                    assert len(set(colors.values())) >= 2
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
                    assert process.wait(timeout=12) == 0
                verify(path, end.read_bytes())
            batch += ["echo ok>pass.txt", ":done", ""]
            (folder / "RUN.BAT").write_bytes("\r\n".join(batch).encode())
            cfg = folder / "RUN.CONF"
            cfg.write_text(
                "[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n"
            )
            subprocess.run(
                [a.dosbox, "-noconsole", "-conf", cfg],
                cwd=folder,
                check=True,
                timeout=180,
                env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                creationflags=subprocess.CREATE_NO_WINDOW,
            )
            assert (folder / "PASS.TXT").exists()
            for i, (desc, _, end, _, _, heading, detail) in enumerate(cases):
                verify(folder / f"D{i}.SAV", end.read_bytes())
                planes = (folder / f"P{i}.BIN").read_bytes()
                assert len(planes) == 4 * 1440
                for x, y, expected in text_pixels(font, heading, detail):
                    offset = (y - 169) * 80 + x // 8
                    got = sum(
                        ((planes[p * 1440 + offset] >> (7 - x % 8)) & 1) << p for p in range(4)
                    )
                    assert got == expected, (desc, "DOS glyph", x, y, got, expected)
                (work / f"P{i}.BIN").write_bytes(planes)
    finally:
        dll.w1_release_picture(ct.byref(font))


def text_pixels(font, heading, detail):
    for row, text in ((169, heading), (179, detail)):
        for i, char in enumerate(text.encode("ascii")):
            glyph = char - 32
            for dy in range(8):
                n = (glyph // 32 * 8 + dy) * font.stride + glyph % 32
                for dx in range(8):
                    color = sum(((font.planes[p][n] >> (7 - dx)) & 1) << p for p in range(4))
                    yield 8 + i * 8 + dx, row + dy, color


def compare(a):
    ed = a.edition
    demo = ed == "demo-1.02"
    work = a.output
    work.mkdir(parents=True, exist_ok=True)
    lib = ct.CDLL(str(a.library))
    ref = a.research / ed / EDITIONS[ed][0]
    image = ref.read_bytes()
    data = extract(ref)[1]
    table = work / "SCEN.DAT"
    table.write_bytes(data)
    labels = Labels.from_buffer_copy(data, data.index(b"W1TILTXT") + 10)
    regions = ((ct.c_char * 24) * 8).from_buffer_copy(
        data, data.index(b"W1LIBTXT") + 10 + 2 * 48 + 6 * 48 + 12 * 64
    )
    factions = ((ct.c_char * 20) * 9).from_buffer_copy(data, data.index(b"W1ADVICE") + 10 + 12 * 16)
    rules = Rules.from_buffer_copy(data, data.index(b"W1MOVE1\0") + 8)
    g, setup = SavedGame(), Setup()
    units, tiles = (Army * 2000)(), (ct.c_uint16 * 17004)()
    g.prod.pool, g.prod.tiles = units, tiles
    assert lib.w1_test_read_tables(bytes(table), ct.byref(ct.c_int()), ct.byref(g), ct.byref(setup))
    assert lib.w1_test_load(bytes(a.base), demo, ct.byref(g))
    read, save, path, slot, label, pool_seg, _, _, ds = LAYOUT[ed]
    q = Trace()
    q.capture("seg", pool_seg, 2)
    q.execute(a.dosbox, a.research, ed)
    base = (
        int.from_bytes(q.captures["seg"], "little")
        - struct.unpack_from("<H", image, ds + pool_seg)[0]
    )
    t = Trace()
    setup_trace(t, ed, base, image)
    keyboard = address("1000:29c6" if demo else "1312:0540")
    mouse = address("1fb6:b8e8" if demo else "3232:000e")
    cursor = address("1000:8fe0" if demo else "1a12:02d0")
    info_entry = address("1fb6:7420" if demo else "2d3c:088e")
    memory = 0x886E if demo else 0x93A8
    t.write(0x718, b"\xcb")
    t.pointer(0xAA06 if demo else 0xB7D8, 0x718)

    def restore(target):
        k = 16 * struct.unpack_from("<H", image, 8)[0] + target[0] * 16 + target[1]
        t.command(1, *target, 4, image[k : k + 4])

    for target in (
        ("1fb6:6b80", "1000:ac6d", "1000:ac89", "1000:ab42", "1000:ac2b")
        if demo
        else ("17f0:04c6", "17f0:0486", "2d3c:0038", "1c65:0158", "1c65:00fa")
    ):
        t.command(1, *address(target), 4, bytes.fromhex("b8 01 00 cb"))
    hook(
        t,
        "1000:ab58" if demo else "1c65:0022",
        "push bp;mov bp,sp;mov ax,[bp+8];mov [0x700],ax;pop bp;.byte 0xcb",
    )
    mouse_hardware(t, demo, ref)
    restore(info_entry)
    restore(address("1fb6:b8aa" if demo else "31e1:04e0"))
    t.write(0x958 if demo else 0xB8C, words([1]))
    t.write(0x20C8 if demo else 0x2A04, bytes(2))
    t.write(0x960 if demo else 0xB94, bytes(2))
    view = VERSIONS[ed][-1]
    original = a.base.read_bytes()

    def open_base():
        t.write(path, b"BASE.SAV\0")
        t.invoke(read, [], 1)

    def write(name):
        t.write(label, original[:16])
        t.write(slot, words([0]))
        t.write(path, name.encode() + b"\0")
        t.invoke(save, [], 1)

    positions = {}
    for i, tile in enumerate(tiles):
        x, y = i % 109, i // 109
        if tile & 0x800 and (tile >> 7) & 15 == g.prod.player:
            continue
        code = rules.terrain[tile & 127]
        if 2 <= code <= 8:
            positions.setdefault("terrain", (x, y))
    for city in g.prod.cities:
        i = city.y * 109 + city.x
        tile = tiles[i]
        if tile & 0x800 and (tile >> 7) & 15 == g.prod.player or rules.terrain[tile & 127] != 10:
            continue
        positions.setdefault("neutral" if city.owner == 15 else "enemy", (city.x, city.y))
    for site in g.inv.sites:
        tile = tiles[site.y * 109 + site.x]
        if tile & 0x800 and (tile >> 7) & 15 == g.prod.player:
            continue
        kind = (
            {1: "library", 2: "seer", 3: "healers"}.get(site.type, "ruin")
            if tile & 127 == 11
            else "ruin"
        )
        positions.setdefault(kind, (site.x, site.y))
    cases = []
    outputs = []
    for i, desc in enumerate(
        ("terrain", "neutral", "enemy", "ruin", "healers", "seer", "library", "selected army")
    ):
        t.group = desc
        open_base()
        x, y = positions["terrain" if desc == "selected army" else desc]
        sx, sy = g.view.x, g.view.y
        for k in (b"6" if x >= sx else b"4") * abs(x - sx) + (b"2" if y >= sy else b"8") * abs(
            y - sy
        ):
            event(t, keyboard, [k, 0])
        t.expect(view[0], words([x]))
        t.expect(view[1], words([y]))
        write(f"B{i}.SAV")
        # The rendering fixture skips screen blits in the viewport redraw.
        # Run the cursor classification now, retaining its actual cached ID.
        event(t, cursor)
        t.expect(0xBC2E, words([5]), memory)
        prefix = b""
        if desc == "selected army":
            event(t, keyboard, [ord("n"), 0])
            prefix = b"n"
            orders, cycle, seed = Orders(), Cycle(), ct.c_uint32(71)
            lib.w1_open_player_orders(
                ct.byref(orders), demo, ct.byref(g), ct.byref(rules), ct.byref(seed)
            )
            assert lib.w1_next_group(ct.byref(orders), ct.byref(cycle))
            x, y = orders.selection.leader.contents.x, orders.selection.leader.contents.y
            t.expect(0xBC2E, words([5]), memory)
        key = (ord("+"), ord("="), ord("*"), 0x143, 0x144, ord("+"), ord("*"), ord("+"))[i]
        event(t, keyboard, [key, 0])
        info = Info()
        oldx, oldy = g.view.x, g.view.y
        g.view.x, g.view.y = x, y
        assert lib.w1_inspect_tile(
            ct.byref(g), ct.byref(rules), ct.byref(labels), regions, factions, x, y, ct.byref(info)
        )
        left, top = max(0, min(100, x - 4)), max(0, min(148, y - 4))
        g.view.x, g.view.y = oldx, oldy
        lname = info.name.decode()
        heading = f"Info {x}',{y}' {lname}"
        if info.kind == 3:
            detail = f"{info.owner.decode()}    Defense {info.defense}    Income {info.income} gp"
        else:
            detail = info.region.decode() + ("    " + info.status.decode() if info.status else "")
        entries = (0xA000, 0xAAFC, 0xA92C, 0x9F56) if demo else (0xAD62, 0xB8D0, 0xB6FA, 0xACB4)

        def assert_fields():
            t.expect(entries[0], info.name + b"\0")
            if info.kind == 3:
                t.expect(entries[3], info.owner + b"\0")
            else:
                t.expect(entries[1], info.region + b"\0")
                if info.kind == 2:
                    t.expect(entries[2], info.status + b"\0")

        assert_fields()
        px, py = (x - left) * 40 + 20, (y - top) * 20 + 10
        t.write(0x1BA2 if demo else 0x24A8, words([px, py]))
        # BIOS keyboard status byte, exactly as set when Shift is held.
        t.command(
            1, (0x40 - base) & 0xFFFF, 0x17, 1, bytes([int(desc == "selected army" or i % 4 == 0)])
        )
        t.invoke(address("1fb6:b40c" if demo else "31e1:0042"), [], 1)
        t.expect(0xBC14, words([5]), 0x886C if demo else 0x93A6)
        for field in entries:
            t.write(field, b"\0")
        t.invoke(mouse, [1], 1)
        assert_fields()
        t.command(1, (0x40 - base) & 0xFFFF, 0x17, 1, b"\x00")
        write(f"R{i}.SAV")
        outputs.extend((f"B{i}.SAV", f"R{i}.SAV"))
        keys = prefix + (bytes([key]) if key < 256 else bytes([0, key - 256]))
        cases.append(
            (
                desc,
                work / outputs[-2],
                work / outputs[-1],
                keys,
                (px, py) if i % 2 == 0 or desc == "selected army" else None,
                heading,
                detail,
            )
        )
    result = t.execute(a.dosbox, a.research, ed, files={"BASE.SAV": original}, output_files=outputs)
    for name, data in result.items():
        (work / name).write_bytes(data)
    for desc, b, r, *_ in cases:
        if desc == "selected army":
            assert b.read_bytes() != r.read_bytes()
        else:
            assert b.read_bytes() == r.read_bytes()
    if a.windows:
        play_boards(a, table, cases, work)
    print(
        f"{ed}: original keyboard and Shift-click information matched in eight genuine positions and army selections"
        + (
            " on both graphical builds, including each displayed glyph and every saved byte"
            if a.windows
            else ""
        )
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("edition", choices=EDITIONS)
    for n in ("library", "research", "dosbox", "base", "output"):
        p.add_argument(n, type=lambda v: Path(v).resolve())
    for n in ("windows", "dos", "pictures"):
        p.add_argument("--" + n, type=lambda v: Path(v).resolve())
    a = p.parse_args()
    if any((a.windows, a.dos, a.pictures)) and not all((a.windows, a.dos, a.pictures)):
        p.error("Supply both builds and original pictures together.")
    compare(a)
