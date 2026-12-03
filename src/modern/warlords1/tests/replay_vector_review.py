"""Compare the playable retail Production dialog with saved orders from the DOS original."""
import argparse
from pathlib import Path
import tempfile

import win32con
import win32gui

from check_board_window import capture, click
from compare_board_vector_review import (RETAIL, REVIEW_CITY, CITY_TABLE, PLAYER, MODAL,
                                         prepare_review, load_board, save_board)
from compare_city_orders import address, event
from compare_gameplay import words
from compare_saves import LAYOUT
from replay_board_saves import replay


def compare(windows, dos, tables, pictures, save, research, dosbox):
    data = save.read_bytes()
    trace, keyboard = prepare_review(research, dosbox)
    load_board(trace, RETAIL)
    trace.capture("side", PLAYER, 2)
    trace.capture("owners", CITY_TABLE, 8000)
    trace.execute(dosbox, research, RETAIL, files={"BOARD.SAV": data})
    side = int.from_bytes(trace.captures["side"], "little")
    cities = trace.captures["owners"]
    source = next(i for i in range(80) if cities[100*i+25] == side and cities[100*i+26])
    target = next(i for i in range(80) if i != source)
    trace, keyboard = prepare_review(research, dosbox)
    load_board(trace, RETAIL)
    for i in range(80):
        if i == target or i == source:
            trace.write(CITY_TABLE+100*i+25, bytes([side]))
        elif cities[100*i+25] == side:
            trace.write(CITY_TABLE+100*i+25, bytes([15]))
    trace.write(0xaf00, cities[100*source:100*source+2])
    trace.write(0xaf04, cities[100*source+2:100*source+4])
    trace.write(0x20e0+20*side, words([400]))
    trace.write(0xb8c, words([1]))
    trace.write(0x2a04, bytes(2))
    trace.write(MODAL, bytes(2))
    save_board(trace, RETAIL, data[:16], "START.SAV")

    def button(control):
        event(trace, address("1312:11e0"), [control])

    event(trace, keyboard, [ord("L"), 0])
    trace.expect(REVIEW_CITY, words([source]))
    event(trace, keyboard, [0x13f, 0])
    button(0x5d)
    save_board(trace, RETAIL, data[:16], "LOCAL.SAV")
    event(trace, keyboard, [0x13f, 0])
    button(0x5e)
    button(0x5f)
    button(0x61)
    save_board(trace, RETAIL, data[:16], "ROUTE.SAV")
    button(0x62)
    button(0x5c)
    save_board(trace, RETAIL, data[:16], "STOP.SAV")
    load, _, filename, *_ = LAYOUT[RETAIL]
    trace.write(filename, b"START.SAV\0")
    trace.invoke(load, [], 1)
    trace.write(CITY_TABLE+100*target+25, bytes([15]))
    save_board(trace, RETAIL, data[:16], "SINGLE.SAV")
    event(trace, keyboard, [ord("l"), 0])
    event(trace, keyboard, [0x13f, 0])
    button(0x63)
    button(0x64)
    button(0x5d)
    button(0x5c)
    save_board(trace, RETAIL, data[:16], "ONEORDER.SAV")
    files = trace.execute(dosbox, research, RETAIL, files={"BOARD.SAV": data},
                          output_files=["START.SAV", "LOCAL.SAV", "ROUTE.SAV", "STOP.SAV", "SINGLE.SAV", "ONEORDER.SAV"])
    assert len(set(files.values())) == 6

    def windows_input(window, case):
        def key(value):
            win32gui.SendMessage(window, win32con.WM_CHAR, value, 0)

        def arrow(virtual, scan):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, virtual, scan << 16)

        board = capture(window).tobytes()
        key(ord("l"))
        panel = capture(window).tobytes()
        assert board != panel
        key(27)
        assert capture(window).tobytes() == panel
        click(window, 65, 39)  # First roster icon in the retail panel.
        if case == 3:
            click(window, 32, 72)
            click(window, 98, 72)
        if case == 1:
            arrow(win32con.VK_DOWN, 0x50)
            key(9)
            key(9)
            key(13)
        else:
            click(window, 183, 72)
        # The current-production portrait must now show the F5 roster unit.
        # Sample each logical pixel at its center within the scaled window.
        image = capture(window)
        width, height = image.size
        w, h = min(width, height * 4 // 3), min(height, width * 3 // 4)
        def portrait(x, y):
            return [image.getpixel(((width-w)//2 + ((2*(x+dx)+1)*w)//1280,
                                    (height-h)//2 + ((2*(y+dy)+1)*h)//400))
                    for dy in range(14) for dx in range(32)]
        roster = portrait(63, 36)
        assert len(set(roster)) > 1 and roster == portrait(205, 17)
        if case in (1, 2):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_F5, 0)
            if case == 1:
                key(9)
                key(13)
                arrow(win32con.VK_LEFT, 0x4b)
                key(13)
                key(9)
                key(13)
            else:
                click(window, 248, 72)
                click(window, 183, 72)
                click(window, 248, 72)
        if case == 2:
            click(window, 304, 72)
        if case == 1:
            for _ in range(5):
                arrow(win32con.VK_DOWN, 0x50)
            key(13)
        else:
            click(window, 294, 149)

    with tempfile.TemporaryDirectory() as folder:
        start = Path(folder) / "start.sav"
        start.write_bytes(files["START.SAV"])
        local = b"l\x1b\xe0\x3f\xe0\x50\t\t\r"
        route = local + b"\xe0\x3f\t\r\xe0\x0f\r\t\r"
        cases = [(start, files[name], 1, keys+b"\xe0\x50"*5+b"\r") for name, keys in
                 [("LOCAL.SAV", local), ("ROUTE.SAV", route), ("STOP.SAV", route+b"\t\r")]]
        single = Path(folder) / "single.sav"
        single.write_bytes(files["SINGLE.SAV"])
        cases.append((single, files["ONEORDER.SAV"], 1, b"l\xe0\x3f][p\r"))
        replay(windows, dos, tables, pictures, dosbox, cases, windows_input)
    print("Windows and DOS Production review matched the complete original local, routed, stopped and single-city order saves.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "tables", "pictures", "save", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    compare(**{key: value.resolve() for key, value in vars(parser.parse_args()).items()})
