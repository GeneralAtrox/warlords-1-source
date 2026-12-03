"""Compare a board order after a numbered-slot load with the same order after a direct load."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

import win32con
import win32gui

from check_board_window import game_window
from compare_board_turns import verify


def compare(windows, dos, dosbox, scenario, pictures, save):
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        shutil.copyfile(scenario, work / "SCEN.DAT")
        shutil.copyfile(dos, work / "PLAY.EXE")
        shutil.copyfile(save, work / "war7.sav")
        for picture in pictures.iterdir():
            if picture.suffix.upper() in (".LBM", ".PCK"):
                shutil.copyfile(picture, work / picture.name)
        failures = [("missing.sav", b"Could not load")]
        if (work / "MAIN.PCK").exists():
            (work / "old.sav").write_bytes(bytes(16) + b"\xcf\x07")
            failures.append(("old.sav", b"Not a Version 2 save file"))
        for filename, diagnostic in failures:
            result = subprocess.run([windows, "SCEN.DAT", ".", filename], cwd=work,
                                    capture_output=True, timeout=10,
                                    creationflags=subprocess.CREATE_NO_WINDOW)
            assert result.returncode == 1 and diagnostic in result.stderr, result.stderr
        batch = ["@echo off"]
        for idx, (source, move) in enumerate((("war7.sav", False), ("war7.sav", True),
                                              ("--select-slot", True), ("--select-slot", False))):
            pick = b"7\r\n" if source == "--select-slot" else b""
            keys = work / f"K{idx}.BIN"
            keys.write_bytes(pick + (b"6" if move else b"") + b"\x1b")
            with keys.open("rb") as stream, game_window(
                    [windows, "SCEN.DAT", ".", source, f"W{idx}.SAV", "--seed", "17"],
                    cwd=work, stdin=stream) as (window, process):
                if move:
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
                assert process.wait(timeout=15) == 0
            batch.extend([f"play scen.dat . {source} D{idx}.SAV --seed 17 <K{idx}.BIN",
                          "if errorlevel 1 goto done"])
        (work / "RUN.BAT").write_bytes("\r\n".join([*batch, ":done", ""]).encode())
        cfg = work / "RUN.CONF"
        cfg.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                       "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([dosbox, "-noconsole", "-conf", cfg], cwd=work, check=True,
                       timeout=45, creationflags=subprocess.CREATE_NO_WINDOW)
        baseline = (work / "W0.SAV").read_bytes()
        moved = (work / "W1.SAV").read_bytes()
        assert baseline != moved, "Fixture must allow moving the board focus right"
        for name in ("D1.SAV", "D2.SAV", "W2.SAV"):
            verify(work / name, moved)
        for name in ("D0.SAV", "D3.SAV", "W3.SAV"):
            verify(work / name, baseline)
        verify(work / "war7.sav", save.read_bytes())
        print("Slot and direct loads matched on both platforms before and after a board order.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "dosbox", "scenario", "pictures", "save"):
        parser.add_argument(name, type=lambda p: Path(p).resolve())
    compare(**vars(parser.parse_args()))
