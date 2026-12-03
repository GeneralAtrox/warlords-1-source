"""Play inventory orders on the Windows and DOS boards using an Illuria first-turn fixture."""
import argparse
import ctypes as ct
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import win32con
import win32gui
from check_board_window import capture, click, game_window
from compare_armies import Army
from compare_board_turns import verify
from compare_gameplay import Trace, words
from compare_hero_items import original_menus
from compare_player_orders import hardware
from compare_saves import SavedGame, LAYOUT
from compare_world_start import Setup


def compare(args, folder):
    demo = int(args.edition == "demo-1.02")
    tables = args.fixture / "SCEN.DAT"
    lib = ct.CDLL(str(args.library))
    game, setup, edition_id = SavedGame(), Setup(), ct.c_int()
    armies, tiles = (Army * 2000)(), (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles = armies, tiles
    assert lib.w1_test_read_tables(bytes(tables), ct.byref(edition_id), ct.byref(game), ct.byref(setup))
    assert lib.w1_test_load(bytes(args.fixture / "BASE.SAV"), demo, ct.byref(game))
    hero = armies[0]
    assert hero.type == 15 and hero.owner == game.prod.player
    for index, item in enumerate(game.inv.items):
        item.x, item.y = hero.x, hero.y
        item.location = 1 if index % 2 == 0 else 3
        item.carrier = 0
    initial = folder / "START.SAV"
    assert lib.w1_test_save(bytes(initial), demo, ct.byref(game))
    before = initial.read_bytes()
    trace = Trace()
    hardware(trace, demo)
    menu = original_menus(trace, args.edition)
    load, save, filename, slot, label, *_ = LAYOUT[args.edition]
    # Each pair gives the original dialog mode and zero-based list selection.
    paths = (((3, 1),), ((4, 2),), ((5, 1),), ((3, 1), (4, 1)), ((4, 0), (3, 1)))
    expected = []
    batch = ["@echo off"]
    for index, path in enumerate(paths):
        trace.write(filename, b"START.SAV\0")
        trace.invoke(load, (), 1)
        if not demo:
            trace.write(0x4516, words([-1, -1]))
        trace.invoke((0xfb6, 0x559a) if demo else (0x1b32, 0x36a), (0,), 1)
        keys = bytearray(b"c\r")  # center on capital and select its hero
        keys.extend(b"g\rs\r")  # viewing Gold keeps the field selection
        for mode, row in path:
            trace.invoke(menu["open"][mode - 3], (), 1)
            trace.command(10, *menu["dispatch"], 2, words([row]))
            keys.extend(b"tdi"[mode-3:mode-2] + b"]" * row + b"\r")
        name = f"R{index}.SAV"
        expected.append(name)
        trace.write(slot, words([0]))
        trace.write(label, before[:16])
        trace.write(filename, name.encode() + b"\0")
        trace.invoke(save, (), 1)
        (folder / f"K{index}.BIN").write_bytes(keys + b"\x1b")
        batch.extend([f"warlords scen.dat . start.sav D{index}.SAV <K{index}.BIN", "if errorlevel 1 goto done"])
    outputs = trace.execute(args.dosbox, args.research, args.edition, files={"START.SAV": before},
                            output_files=expected)
    for index, path in enumerate(paths):
        result = folder / f"W{index}.SAV"
        with game_window([args.windows, tables, args.pictures, initial, result]) as (window, process):
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("c"), 0)
            click(window, 188, 95)
            def panel():
                win32gui.UpdateWindow(window)
                image = capture(window)
                return image.crop((0, image.height*166//200, image.width, image.height)).tobytes()
            field = panel()
            for key, x in (("g",460), ("s",362)):
                if index % 2:
                    click(window, x, 182)
                else:
                    win32gui.SendMessage(window, win32con.WM_CHAR, ord(key), 0)
                assert panel() != field, f"{key} report did not open"
                win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)
                assert panel() == field, f"{key} report did not restore the field panel"
            for mode, row in path:
                click(window, 359, 193)  # hero's carried items
                if mode == 3:
                    click(window, 30, 193)
                if mode == 4:
                    click(window, 176, 193)
                click(window, 80, 28 + 9 * row)
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
            assert process.wait(timeout=10) == 0, process.stderr.read()
        verify(result, outputs[expected[index]])
    suffix = ".LBM" if demo else ".PCK"
    for stem in ("MAIN", "STRAT", "SCENERY", "ARMIES", "CURS", "FONTS"):
        shutil.copyfile(args.pictures / (stem + suffix), folder / (stem + suffix))
    shutil.copyfile(args.dos, folder / "WARLORDS.EXE")
    shutil.copyfile(tables, folder / "SCEN.DAT")
    batch.extend(["echo ok>pass.txt", ":done", ""])
    (folder / "RUN.BAT").write_bytes("\r\n".join(batch).encode())
    config = folder / "RUN.CONF"
    config.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                      "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
    subprocess.run([args.dosbox, "-noconsole", "-conf", config], cwd=folder, check=True, timeout=90,
                   env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                   creationflags=subprocess.CREATE_NO_WINDOW)
    assert (folder / "PASS.TXT").is_file()
    for index, name in enumerate(expected):
        verify(folder / f"D{index}.SAV", outputs[name])
    assert initial.read_bytes() == before
    print(f"{args.edition}: {len(paths)} original hero inventory saves matched both graphical boards.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=LAYOUT)
    for key in ("library", "windows", "dos", "fixture", "pictures", "research", "dosbox"):
        parser.add_argument(key, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        compare(args, Path(temp))
