"""Load a different occupied retail slot through the running Windows and DOS boards."""
import argparse
from pathlib import Path

import win32con
import win32gui
from replay_board_saves import replay
from compare_board_file_shortcuts import compare_retail


def compare(windows, dos, tables, pictures, initial, other, research, dosbox):
    saved = other.read_bytes()
    assert initial.read_bytes() != saved

    def keys(window, case):
        def shortcut(letter):
            win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord(letter), 1 << 29)

        shortcut("L")
        if case == 1:
            for key in (ord("4"), 13, ord("C")):
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, 0)
            return
        for key in (27, ord("2"), 13, ord("1"), 13):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, 0)
        shortcut("S")
        for key in b"3NEW\r\r":
            win32gui.SendMessage(window, win32con.WM_CHAR, key, 0)
        shortcut("L")
        for key in (ord("1"), ord("C")):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, 0)

    expected = compare_retail(research, dosbox, saved)
    commands = b"\0\x26\x1b2\r1\r\0\x1f3NEW\r\r\0\x261c"
    cases = [(initial, expected, 1, commands), (initial, initial.read_bytes(), 1, b"\0\x264\rc")]
    replay(windows, dos, tables, pictures, dosbox, cases, keys,
           slot_files={"war1.sav": saved, "war2.sav": bytes(32), "war4.sav": saved[:-4]},
           saved_slots={"war3.sav": expected})
    print("Windows and DOS loaded the occupied slot, saved to a new slot and returned to the campaign.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "tables", "pictures", "initial", "other", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    compare(**{name: path.resolve() for name, path in vars(args).items()})
