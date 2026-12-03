"""Exercise the retail Heroes report through the original board, Windows and DOS."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile

from compare_armies import Army
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT, SavedGame
from compare_stack_report import install
from compare_world_start import extract


def compare(library, research, dosbox, base, windows, dos, pictures):
    from replay_board_saves import replay
    from check_board_window import click, capture
    import win32con
    import win32gui

    edition = "retail-2.10"
    binary = research / edition / EDITIONS[edition][0]
    image = binary.read_bytes()
    load, save, filename, index, label, segment, _, _, ds = LAYOUT[edition]
    trace = Trace()
    trace.capture("segment", segment, 2)
    trace.execute(dosbox, research, edition)
    relocated = int.from_bytes(trace.captures["segment"], "little") - struct.unpack_from("<H", image, ds+segment)[0]
    lib = ct.CDLL(str(library))
    game = SavedGame()
    units = (Army * 2000)()
    tiles = (ct.c_uint16 * 17004)()
    game.prod.pool, game.prod.tiles = units, tiles
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        tables = work / "SCEN.DAT"
        tables.write_bytes(extract(binary)[1])
        assert lib.w1_test_load(bytes(base), 0, ct.byref(game))
        # Two distant heroes, with distinct names and two items on the starting hero.
        x, y = game.view.x, game.view.y
        game.prod.high = 2
        for i in range(2):
            hero = units[i]
            hero.type, hero.owner, hero.serial = 15, game.prod.player, i
            hero.x, hero.y = (x, y) if i == 0 else ((x+45) % 109, (y+50) % 156)
            hero.strength, hero.moves = 5+i, 14-i
            for j, char in enumerate((b"North" if i == 0 else b"South") + bytes(15)):
                game.hero_names[20*i+j] = char
        for i, item in enumerate(game.inv.items):
            item.location, item.carrier = (3 if i < 2 else 0), 0
            item.name = b"Sword" if i == 0 else b"Crown"
            item.effect, item.value = (1, 4) if i == 0 else (2, 3)
        initial = work / "HEROES.SAV"
        assert lib.w1_test_save(bytes(initial), 0, ct.byref(game))
        t = Trace()
        install(t, image, relocated)
        for entry in ("1888:14da", "1312:104e", "1312:1d36", "3435:0020", "34ef:023a",
                      "34ef:0000", "3486:0108", "34ef:0070", "200c:0d7c", "200c:1e64",
                      "3587:0138", "3587:020e", "3587:01a4", "3435:01e6"):
            t.command(1, *address(entry), 4, bytes.fromhex("b8 01 00 cb"))
        t.write(filename, b"HEROES.SAV\0")
        t.invoke(load, [], 1)
        event(t, address("1312:0540"), [ord("k"), 0])
        t.expect(0xb94, words([1]))
        t.expect(0xa0d0, words([2]))
        t.expect(0xa86a, words([2]))
        for button, pos in ((108, 1), (107, 0)):
            event(t, address("1312:11e0"), [button])
            t.expect(0xa0ce, words([pos]))
        event(t, address("1312:11e0"), [110])
        t.expect(0xa86a, words([0]))
        event(t, address("1312:11e0"), [109])
        t.expect(0xa86a, words([2]))
        event(t, address("1312:11e0"), [106])
        t.expect(0xb94, words([0]))
        t.write(label, initial.read_bytes()[:16])
        t.write(index, words([0]))
        t.write(filename, b"AFTER.SAV\0")
        t.invoke(save, [], 1)
        # An empty roster leaves the field modal state clear and accepts no Heroes dialog.
        t.write(0xacc8, words([0]))
        event(t, address("1312:0540"), [ord("k"), 0])
        t.expect(0xb94, words([0]))
        t.expect(0xa0d0, words([0]))
        result = t.execute(dosbox, research, edition, files={initial.name:initial.read_bytes()},
                           output_files=["AFTER.SAV"])["AFTER.SAV"]
        def drive(window, _):
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("k"), 0)
            def frame():
                win32gui.UpdateWindow(window)
                return capture(window).tobytes()
            first = frame()
            click(window, 25, 106)
            assert first != frame(), "Down did not change the displayed item"
            click(window, 28, 78)
            assert first == frame(), "Up did not restore the first item"
            click(window, 85, 120)
            assert first != frame(), "Next did not change the displayed hero"
            click(window, 158, 120)
            assert first == frame(), "Prev did not restore the first hero"
            click(window, 411+2*units[1].x, 7+units[1].y)
            assert first != frame(), "Minimap selection did not show the second hero"
            click(window, 411+2*x, 7+y)
            assert first == frame(), "Minimap selection did not restore the first hero"
            click(window, 228, 120)
            assert first != frame(), "OK did not close the report"
        replay(windows, dos, tables, pictures, dosbox, [(initial,result,71,b"kdunp\r")], drive)
        print("Original K, item buttons, hero buttons and OK matched; Windows screen changes and both complete saves checked.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for parameter in ("library", "research", "dosbox", "base", "windows", "dos", "pictures"):
        parser.add_argument(parameter, type=lambda value: Path(value).resolve())
    compare(**vars(parser.parse_args()))
