"""Replay a human turn with two incoming armies through both boards and the original DOS turn code."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile

import win32con
import win32gui
from check_board_window import capture, click
from compare_armies import Army, VERSIONS
from compare_board_vector_review import save_board
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT, SavedGame
from compare_turns import enter, setup_trace
from replay_board_saves import replay


def compare(library, windows, dos, checkpoints, pictures, research, dosbox):
    edition = checkpoints.name
    demo = edition == "demo-1.02"
    lib = ct.CDLL(str(library))
    game = SavedGame()
    pool = (Army * 2000)()
    tiles = (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles = pool, tiles
    assert lib.w1_test_load(bytes(checkpoints / "H07.SAV"), demo, ct.byref(game))
    assert game.turn == 2 and game.prod.player == 0
    for city in game.prod.cities:
        city.remaining = 0
    dest = next(i for i, c in enumerate(game.prod.cities) if c.owner == 1)
    for serial, timer in enumerate((101, 101, 100), 11):
        unit = pool[game.prod.high]
        game.prod.high += 1
        unit.x, unit.y, unit.type, unit.owner = -1, -1, 0, 1
        unit.serial, unit.home_city, unit.destination_x, unit.destination_y = serial, dest, dest, timer

    image = (research / edition / EDITIONS[edition][0]).read_bytes()
    army_pointer = VERSIONS[edition][5]
    trace = Trace()
    trace.capture("army", army_pointer, 2)
    trace.execute(dosbox, research, edition)
    base = int.from_bytes(trace.captures["army"], "little") - struct.unpack_from("<H", image, LAYOUT[edition][-1] + army_pointer)[0]
    with tempfile.TemporaryDirectory() as temporary:
        initial = Path(temporary) / "START.SAV"
        assert lib.w1_test_save(bytes(initial), demo, ct.byref(game))
        cases = []
        for stop in (False, True):
            t = Trace()
            seg, main, start, signal, reports, key = setup_trace(t, edition, base, image)
            graphics = ("1000:5c1c", "1fb6:7f28", "1000:5cb8", "1fb6:6b48", "1fb6:e386",
                        "1fb6:eff6", "1fb6:ee4e", "1fb6:26ec") if demo else (
                        "16c7:0150", "2e41:032c", "16c7:01ec", "2d3c:0000", "34b7:0370",
                        "3587:02e0", "3587:0138", "277d:06aa")
            for target in graphics:
                hook(t, target, ".byte 0xcb")
            enabled = 0x3816 if demo else 0x434a
            hook(t, "1fb6:25ac" if demo else "277d:056a",
                 f"inc word ptr [0x534]; mov ax,{int(not stop)}; mov [{enabled}],ax; .byte 0xcb")
            load, _, filename, *_ = LAYOUT[edition]
            t.write(filename, b"START.SAV\0")
            t.invoke(load, [], 1)
            t.write(0x534, words([0]))
            t.write(0x958 if demo else 0xb8c, words([1]))
            t.write(0x20c8 if demo else 0x2a04, bytes(2))
            t.write(0x960 if demo else 0xb94, bytes(2))
            t.write(EDITIONS[edition][-1], struct.pack("<I", 71))
            t.command(10, *key, 4, words([0x112, 0]))
            enter(t, seg, main, start, signal)
            enter(t, seg, main, start, reports)
            t.expect(0x534, words([1 if stop else 2]))
            save_board(t, edition, bytes(game.name), "END.SAV")
            results = t.execute(dosbox, research, edition, files={"START.SAV": initial.read_bytes()},
                                output_files=["END.SAV"])
            cases.append((initial, results["END.SAV"], 71, b"\0\x12" + (b"e" if stop else b"\r\r")))

        def windows_inputs(window, stop):
            win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("E"), 1 << 29)
            first = capture(window).tobytes()
            click(window, 96, 195)
            assert capture(window).tobytes() == first
            if stop:
                click(window, 520, 183)
            else:
                click(window, 48, 183)
                assert capture(window).tobytes() != first
                win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)

        replay(windows, dos, checkpoints / "SCEN.DAT", pictures, dosbox, cases, windows_inputs)
        print(f"{edition}: both boards matched both original post-arrival saves.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("library", "windows", "dos", "checkpoints", "pictures", "research", "dosbox"):
        parser.add_argument(arg, type=Path)
    compare(*(p.resolve() for p in vars(parser.parse_args()).values()))
