"""Exercise the source build's About panel in the Windows and DOS boards."""

import argparse
from pathlib import Path
import tempfile

import win32con
import win32gui

from check_board_window import capture, click, game_window
from replay_board_saves import replay


def compare(windows, dos, tables, pictures, save, dosbox):
    with tempfile.TemporaryDirectory() as directory:
        baseline = Path(directory) / "BASE.SAV"
        with game_window([windows, tables, pictures, save, baseline, "--seed", "71"]) as (window, process):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_NEXT, 0)
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
            assert process.wait(timeout=15) == 0, process.stderr.read().decode(errors="replace")
        expected = baseline.read_bytes()
        assert expected != save.read_bytes(), "The fixture needs a page key that changes the saved camera"

        def windows_input(window, case):
            def key(value):
                win32gui.SendMessage(window, win32con.WM_CHAR, value, 0)

            board = capture(window).tobytes()
            if case == 1:
                win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("A"), 1 << 29)
                key(13)
            else:
                key(ord("/" if case == 2 else "?"))
            about = capture(window).tobytes()
            assert about != board
            for ignored in (27, ord("c"), ord("b")):
                key(ignored)
                assert capture(window).tobytes() == about
            click(window, 455, 95)
            assert capture(window).tobytes() == about
            if case:
                click(window, 288, 144)
            else:
                key(13)
            assert capture(window).tobytes() == board
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_NEXT, 0)

        # The saved page change occurs after the modal. Exiting early when the
        # first Escape arrives, or staying modal after Enter, loses that change.
        cases = [(save, expected, 71, entry + b"\x1b\r\0\x51") for entry in (b"?", b"\0\x1e\r", b"/")]
        replay(windows, dos, tables, pictures, dosbox, cases, windows_input)
    print("About displayed and dismissed in Windows and DOS, followed by matching board navigation saves.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "tables", "pictures", "save", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    compare(**vars(parser.parse_args()))


if __name__ == "__main__":
    main()
