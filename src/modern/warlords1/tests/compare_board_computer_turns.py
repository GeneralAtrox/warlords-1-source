"""Replay original mixed human/computer turns on the graphical Windows and DOS boards."""
import argparse
import csv
from pathlib import Path

import win32con
import win32gui
from check_board_window import click
from replay_board_saves import replay


def end_turn(window, index):
    if index % 2:
        click(window, 48, 193)
    else:
        win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("E"), 1 << 29)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "pictures", "checkpoints", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    cases = []
    with (args.checkpoints / "orders.tsv").open(encoding="utf-8", newline="") as manifest:
        for row in csv.DictReader(manifest, delimiter="\t"):
            assert row["inputs"] == "Alt+E", row
            cases.append((args.checkpoints / row["start"], (args.checkpoints / row["dos"]).read_bytes(),
                          int(row["seed"]), b"\0\x12"))
    assert cases
    replay(args.windows, args.dos, args.checkpoints / "SCEN.DAT", args.pictures, args.dosbox, cases, end_turn)
    print(f"{args.checkpoints.name}: both boards returned control to a human and matched {len(cases)} original saves.")


if __name__ == "__main__":
    main()
