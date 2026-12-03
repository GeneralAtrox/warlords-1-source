"""Exercise Ctrl+Q in the playable Windows and DOS boards and the original game."""
import argparse
from pathlib import Path

import win32con
import win32gui
from check_board_window import capture, click
from compare_board_quit import compare as original
from replay_board_saves import replay


def compare(edition, windows, dos, tables, pictures, save, research, dosbox):
    before = save.read_bytes()
    original(research, dosbox, edition, before)

    def windows_input(window, case):
        def key(value):
            win32gui.SendMessage(window, win32con.WM_CHAR, value, 0)

        board = capture(window).tobytes()
        key(17)
        dialog = capture(window).tobytes()
        assert dialog != board
        for ignored in (27, ord("y"), ord("n")):
            key(ignored)
            assert capture(window).tobytes() == dialog
        if case == 0:
            click(window, 259, 100)
            assert capture(window).tobytes() == board
        else:
            click(window, 79, 100)

    cases = [(save, before, 1, b"\x11\x1byn\t\r"), (save, None, 1, b"\x11\r")]
    replay(windows, dos, tables, pictures, dosbox, cases, windows_input)
    print(f"{edition}: Cancel preserved the campaign, and Exit closed both playable boards.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=("demo-1.02", "retail-2.10"))
    for name in ("windows", "dos", "tables", "pictures", "save", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    args = vars(parser.parse_args())
    compare(**{name: path.resolve() if isinstance(path, Path) else path for name, path in args.items()})
