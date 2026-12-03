"""Compare complete saves after actual strategic-map clicks in the original and rebuilt boards."""
import argparse
from pathlib import Path
import tempfile

import win32con

from board_pick_input import dos_input
from check_board_window import pointer
from compare_board_pointer_menu import original_strategic_click_save
from replay_board_saves import replay


def compare(windows, dos, tables, pictures, save, research, dosbox, edition):
    positions = [(405, 1, 1), (407, 80, 1), (622, 156, 2)]
    with tempfile.TemporaryDirectory() as tmp:
        cases = []
        mouse = {}
        for i, (x, y, button) in enumerate(positions):
            expected = original_strategic_click_save(research, dosbox, edition, save.read_bytes(), x, y, button)
            cases.append((save, expected, 71, b""))
            mouse[i] = dos_input([(15, 0, button, 0), (20, 0, 0, 0), (25, 0x011b, 0, 0)], (x, y))
        edge = Path(tmp) / "EDGE.SAV"
        edge.write_bytes(cases[-1][1])
        cases.append((edge, edge.read_bytes(), 71, b""))

        def windows_inputs(window, case):
            if case < len(positions):
                x, y, button = positions[case]
                down, up = ((win32con.WM_LBUTTONDOWN, win32con.WM_LBUTTONUP) if button == 1 else
                            (win32con.WM_RBUTTONDOWN, win32con.WM_RBUTTONUP))
                pointer(window, down, button, x, y)
                pointer(window, up, 0, x, y)

        replay(windows, dos, tables, pictures, dosbox, cases, windows_inputs, dos_mouse=mouse)
    print(f"{edition}: strategic-map click saves and resumed edge focus matched on Windows and DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "tables", "pictures", "save", "research", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    parser.add_argument("edition", choices=("demo-1.02", "retail-2.10"))
    compare(**vars(parser.parse_args()))
