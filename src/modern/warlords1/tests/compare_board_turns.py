"""Replay the turn-comparison fixtures in the shipping Windows and 16-bit DOS boards."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import win32con
import win32gui
from check_board_window import click, game_window


def responses(order):
    words = order.split()
    keys = bytearray()
    commands = {"end": b"", "hire": b"y", "decline": b"n", "repeat": b"y",
                "stop": b"n", "all": b"a", "ok": b"\r"}
    while words:
        command = words.pop(0)
        if command == "name":
            keys.extend(b"Retry\x1bX\x08" + words.pop(0).encode("ascii") + b"\r")
        else:
            keys.extend(commands[command])
    return keys


def verify(path, expected):
    actual = path.read_bytes()
    if actual != expected:
        mismatch = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b),
                        min(len(expected), len(actual)))
        raise AssertionError(f"{path.name} differs at byte {mismatch} (sizes {len(actual)} / {len(expected)})")


def compare(windows, dos, pictures, checkpoints, dosbox):
    orders = (checkpoints / "orders.txt").read_text().splitlines()
    start = checkpoints / "START.SAV"
    tables = checkpoints / "SCEN.DAT"
    original = start.read_bytes()
    assert len(orders) == 18
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        shutil.copyfile(dos, work / "WARLORDS.EXE")
        shutil.copyfile(start, work / "START.SAV")
        shutil.copyfile(tables, work / "SCEN.DAT")
        ext = ".PCK" if (pictures / "FONTS.PCK").is_file() else ".LBM"
        for asset in ("MAIN", "STRAT", "SCENERY", "ARMIES", "CURS", "FONTS"):
            shutil.copyfile(pictures / (asset + ext), work / (asset + ext))
        batch = ["@echo off"]
        dos_keys = bytearray()
        total = 0
        for index, order in enumerate(orders):
            output = work / f"W{index:02}.SAV"
            with game_window([windows, tables, pictures, start, output, "--seed", "71"]) as (window, process):
                for step, choice in enumerate(orders[:index+1]):
                    if step % 2:
                        click(window, 40, 193)
                    else:
                        win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("E"), 1 << 29)
                    for position, key in enumerate(responses(choice)):
                        if position == 0 and choice.split()[0] in ("hire", "decline"):
                            click(window, 40 if key == ord("y") else 190, 193)
                        elif key == ord("a") and "all" in choice.split() and position + 1 == len(responses(choice)):
                            click(window, 344, 193)
                        elif key == 13 and step % 2:
                            click(window, 40, 193)
                        else:
                            win32gui.SendMessage(window, win32con.WM_CHAR, key, 0)
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
                assert process.wait(timeout=10) == 0, process.stderr.read().decode(errors="replace")
            expected = (checkpoints / f"H{index:02}.SAV").read_bytes()
            verify(output, expected)
            total += len(expected)
            dos_keys.extend(b"\0\x12" + responses(order))
            (work / f"K{index:02}.BIN").write_bytes(dos_keys + b"\x1b")
            batch.extend([f"warlords scen.dat . start.sav D{index:02}.SAV --seed 71 <K{index:02}.BIN",
                          "if errorlevel 1 goto done"])
        batch.extend(["echo ok>pass.txt", ":done", ""])
        (work / "RUN.BAT").write_bytes("\r\n".join(batch).encode())
        cfg = work / "dosbox.conf"
        cfg.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                       "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([dosbox, "-noconsole", "-conf", cfg], cwd=work, check=True, timeout=180,
                       env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       creationflags=subprocess.CREATE_NO_WINDOW)
        for index in range(len(orders)):
            verify(work / f"D{index:02}.SAV", (checkpoints / f"H{index:02}.SAV").read_bytes())
        assert (work / "PASS.TXT").read_text().strip() == "ok"
    assert start.read_bytes() == original
    print(f"{checkpoints.name}: both graphical builds matched {len(orders)} original saves, "
          f"{total:,} bytes per build")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "pictures", "checkpoints", "dosbox"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    compare(*(path.resolve() for path in vars(args).values()))
