"""Replay recorded orders through each graphical board and compare the complete DOS save files."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import win32con
import win32gui
from check_board_window import game_window
from compare_board_turns import verify


def replay(windows, dos, tables, pictures, dosbox, cases, windows_inputs, slot_files=None, saved_slots=None, dos_mouse=None):
    # A case supplies the input save, expected save bytes, session seed, and DOS keystrokes.
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        windows_slots = folder / "windows"
        if slot_files:
            windows_slots.mkdir()
        for name, content in (slot_files or {}).items():
            (folder / name).write_bytes(content)
            (windows_slots / name).write_bytes(content)
        shutil.copyfile(tables, folder / "SCEN.DAT")
        shutil.copyfile(dos, folder / "WARLORDS.EXE")
        suffix = ".PCK" if (pictures / "MAIN.PCK").is_file() else ".LBM"
        for stem in ("MAIN", "STRAT", "SCENERY", "ARMIES", "CURS", "FONTS"):
            shutil.copyfile(pictures / (stem + suffix), folder / (stem + suffix))
        if (pictures / ("FANT"+suffix)).is_file():
            shutil.copyfile(pictures / ("FANT"+suffix), folder / ("FANT"+suffix))
        batch = ["@echo off"]
        for i, (initial, expected, seed, keys) in enumerate(cases):
            before = initial.read_bytes()
            output = folder / f"W{i}.SAV"
            with game_window([windows, tables, pictures, initial, output, "--seed", str(seed)],
                             cwd=windows_slots if slot_files else None) as (window, process):
                windows_inputs(window, i)
                if expected is not None:
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
                assert process.wait(timeout=15) == 0, process.stderr.read().decode(errors="replace")
            if expected is None: assert not output.exists(), "The game wrote a save after extinction"
            else: verify(output, expected)
            assert before == initial.read_bytes()
            (folder / f"S{i}.SAV").write_bytes(before)
            (folder / f"K{i}.BIN").write_bytes(keys + (b"\x1b" if expected is not None else b""))
            redirect = f" <K{i}.BIN"
            if dos_mouse and i in dos_mouse:
                (folder / f"I{i}.COM").write_bytes(dos_mouse[i])
                batch.append(f"I{i}.COM")
                redirect = ""
            batch.extend([f"warlords scen.dat . S{i}.SAV D{i}.SAV --seed {seed}{redirect}",
                          "if errorlevel 1 goto done"])
        for name, content in (saved_slots or {}).items():
            verify(windows_slots / name, content)
        batch.extend(["echo ok>pass.txt", ":done", ""])
        (folder / "RUN.BAT").write_bytes("\r\n".join(batch).encode())
        cfg = folder / "RUN.CONF"
        cfg.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                       "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([dosbox, "-noconsole", "-conf", cfg], cwd=folder, check=True, timeout=180,
                       env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       creationflags=subprocess.CREATE_NO_WINDOW)
        assert (folder / "PASS.TXT").is_file()
        for name, content in (saved_slots or {}).items():
            verify(folder / name, content)
        for i, (_, expected, _, _) in enumerate(cases):
            output=folder / f"D{i}.SAV"
            if expected is None: assert not output.exists(), "The game wrote a save after extinction"
            else: verify(output,expected)
