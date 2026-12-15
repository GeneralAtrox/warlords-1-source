"""Compare a board order after a numbered-slot load with the same order after a direct load."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

import win32con
import win32gui
import win32process

from check_board_window import capture, click, game_window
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
                                              ("--select-slot", True), ("--select-slot", False),
                                              ("--load-menu", True), ("--load-menu", False))):
            pick = b"7\r\n" if source == "--select-slot" else b""
            if source == "--load-menu":
                pick = b"17\r"  # Ignore the empty first slot, then accept slot seven.
            keys = work / f"K{idx}.BIN"
            keys.write_bytes(pick + (b"6" if move else b"") + b"\x1b")
            with keys.open("rb") as stream, game_window(
                    [windows, "SCEN.DAT", ".", source, f"W{idx}.SAV", "--seed", "17"],
                    cwd=work, stdin=stream) as (window, process):
                if source == "--load-menu":
                    assert win32gui.GetWindowText(window) == "Warlords - Load Game"
                    before = capture(window).tobytes()
                    click(window, 190, 60)  # Empty slot.
                    assert capture(window).tobytes() == before
                    has_buttons = any((work / name).is_file() for name in ("FANT.LBM", "FANT.PCK"))
                    click(window, 334 if has_buttons else 390, 102)  # Seventh slot.
                    assert capture(window).tobytes() != before
                    if move:
                        click(window, 152 if has_buttons else 390, 44 if has_buttons else 102)
                    else:
                        win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RETURN, 0)
                    boards = []
                    def find_board(handle, _):
                        if (win32process.GetWindowThreadProcessId(handle)[1] == process.pid
                                and win32gui.GetWindowText(handle).startswith("Warlords - Illuria")):
                            boards.append(handle)
                        return True
                    for _ in range(100):
                        win32gui.EnumWindows(find_board, None)
                        if boards or process.poll() is not None:
                            break
                        time.sleep(0.03)
                    assert boards, "Selection did not open the playable board"
                    window = boards[0]
                if move:
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
                assert process.wait(timeout=15) == 0
            batch.extend([f"play scen.dat . {source} D{idx}.SAV --seed 17 <K{idx}.BIN",
                          "if errorlevel 1 goto done"])
        if any((work / name).is_file() for name in ("FANT.LBM", "FANT.PCK")):
            with game_window([windows, "SCEN.DAT", ".", "--load-menu", "CANCEL.SAV"],
                             cwd=work) as (window, process):
                click(window, 450, 44)
                assert process.wait(timeout=10) == 0 and not (work / "CANCEL.SAV").exists()
        # Save from a live human turn, cancel an empty slot, then overwrite the
        # occupied slot with a shorter label after a real board order.
        def send_chars(window, data):
            for key in data:
                win32gui.SendMessage(window, win32con.WM_CHAR, key, 0)
        write_first = b"\x134First\r\r"
        cancel = b"\x132Discard\x1b\x1b"
        with game_window([windows, "SCEN.DAT", ".", "war7.sav", "--seed", "17"], cwd=work) as (window, process):
            screen = capture(window).tobytes()
            send_chars(window, cancel)
            assert capture(window).tobytes() == screen and not (work / "war2.sav").exists()
            send_chars(window, write_first)
            first = (work / "war4.sav").read_bytes()
            assert capture(window).tobytes() == screen
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
            send_chars(window, b"\x134")
            # Move the caret and delete inside the existing name before returning
            # home. Enter after X truncates at the same position on both systems.
            for vk, scan in ((win32con.VK_RIGHT, 0x4d), (win32con.VK_DELETE, 0x53),
                             (win32con.VK_HOME, 0x47)):
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, vk, scan << 16)
            send_chars(window, b"X\r\r")
            second = (work / "war4.sav").read_bytes()
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
            assert process.wait(timeout=10) == 0
        (work / "war4.sav").unlink()
        (work / "SAVE1.BIN").write_bytes(cancel + write_first + b"\x1b")
        (work / "SAVE2.BIN").write_bytes(b"6\x134\x00M\x00S\x00GX\r\r\x1b")
        batch.extend(["play scen.dat . war7.sav --seed 17 <SAVE1.BIN", "if errorlevel 1 goto done",
                      "copy war4.sav KEEP.SAV >nul",
                      "play scen.dat . war7.sav --seed 17 <SAVE2.BIN", "if errorlevel 1 goto done"])
        (work / "RUN.BAT").write_bytes("\r\n".join([*batch, ":done", ""]).encode())
        cfg = work / "RUN.CONF"
        cfg.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                       "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([dosbox, "-noconsole", "-conf", cfg], cwd=work, check=True,
                       timeout=45, creationflags=subprocess.CREATE_NO_WINDOW)
        baseline = (work / "W0.SAV").read_bytes()
        moved = (work / "W1.SAV").read_bytes()
        assert first[:6] == b"First\0" and first[16:] == baseline[16:]
        assert second[:6] == b"X\0rst\0" and second[16:] == moved[16:]
        verify(work / "KEEP.SAV", first)
        verify(work / "war4.sav", second)
        assert not (work / "war2.sav").exists()
        assert baseline != moved, "Fixture must allow moving the board focus right"
        for name in ("D1.SAV", "D2.SAV", "W2.SAV", "W4.SAV", "D4.SAV"):
            verify(work / name, moved)
        for name in ("D0.SAV", "D3.SAV", "W3.SAV", "W5.SAV", "D5.SAV"):
            verify(work / name, baseline)
        verify(work / "war7.sav", save.read_bytes())
        print("Windows and DOS matched direct loads, in-game slot creation, cancellation and replacement.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "dos", "dosbox", "scenario", "pictures", "save"):
        parser.add_argument(name, type=lambda p: Path(p).resolve())
    compare(**vars(parser.parse_args()))
