"""Compare options changed through the Windows and DOS boards with the original save."""
import argparse
from pathlib import Path

import win32con
import win32gui
from check_board_window import click, capture
from compare_board_options import RETAIL, address, event, prepare_retail_panel
from compare_gameplay import words
from compare_saves import LAYOUT
from replay_board_saves import replay


def compare(windows, dos, tables, pictures, save, research, dosbox):
    trace, keyboard = prepare_retail_panel(research, dosbox)
    read, write, filename, slot, label, *_ = LAYOUT[RETAIL]
    initial = save.read_bytes()
    trace.write(filename, b"GAME.SAV\0")
    trace.invoke(read, (), 1)
    event(trace, keyboard, [ord("O"), 0])
    for command in (0x4b, 0x54, 0x53, 0x6a):
        event(trace, address("1312:11e0"), [command])
    trace.write(slot, words([0]))
    trace.write(label, initial[:16])
    trace.write(filename, b"NEXT.SAV\0")
    trace.invoke(write, (), 1)
    expected = trace.execute(dosbox, research, RETAIL, files={"GAME.SAV": initial},
                             output_files=["NEXT.SAV"])["NEXT.SAV"]
    assert expected != initial

    def windows_inputs(window, use_menu):
        if use_menu:
            before = capture(window).tobytes()
            win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("V"), 1 << 29)
            settings = capture(window).tobytes()
            assert settings != before
            def arrow(key, scan):
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, scan << 16)

            arrow(win32con.VK_RIGHT, 0x4d)
            end_turn = capture(window).tobytes()
            assert end_turn not in (before, settings)
            arrow(win32con.VK_RIGHT, 0x4d)
            assert capture(window).tobytes() == end_turn
            arrow(win32con.VK_LEFT, 0x4b)
            assert capture(window).tobytes() == settings
            headings = [settings]
            for heading in "HRCGA":
                arrow(win32con.VK_LEFT, 0x4b)
                current = capture(window).tobytes()
                assert current not in headings and current != before, heading
                headings.append(current)
            arrow(win32con.VK_LEFT, 0x4b)
            assert capture(window).tobytes() == headings[-1]
            for heading, frame in zip("AGCRHVT", headings[::-1] + [end_turn]):
                win32gui.SendMessage(window, win32con.WM_CHAR, 27, 0)
                assert capture(window).tobytes() == before
                win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord(heading), 1 << 29)
                assert capture(window).tobytes() == frame, heading
            win32gui.SendMessage(window, win32con.WM_CHAR, 27, 0)
            assert capture(window).tobytes() == before
            win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("V"), 1 << 29)
            for _ in range(3):
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_DOWN, 0x50 << 16)
            win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)
            ruins = capture(window).tobytes()
            assert ruins != before
            win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("J"), 0)
            assert capture(window).tobytes() == ruins
            win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)
            win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("V"), 1 << 29)
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_DOWN, 0x50 << 16)
            win32gui.SendMessage(window, win32con.WM_CHAR, 13, 0)
        else:
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("o"), 0)
        click(window, 205, 25)  # Player/Human
        win32gui.SendMessage(window, win32con.WM_CHAR, 27, 0)  # remains open
        click(window, 318, 25)  # Enhance
        click(window, 205, 145)  # Intense Combat
        click(window, 295, 148)  # OK

    down, right = b"\0\x50", b"\0\x4d"
    keys = b"o" + down + right + b"\r\x1b" + right + b"\r" + 8*down + b"\r" + down + b"\r"
    alt_v = b"\0\x2f"
    menu_keys = b"\0\x23" + right + 3*down + b"\r\r" + alt_v + down + b"\r" + keys[1:]
    replay(windows, dos, tables, pictures, dosbox,
           [(save, expected, 1, keys), (save, expected, 1, menu_keys)], windows_inputs)
    print("Retail options matched the complete original save through Windows clicks and DOS keys.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "tables", "pictures", "save", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    compare(**{name: path.resolve() for name, path in vars(args).items()})
