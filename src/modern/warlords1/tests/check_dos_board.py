"""Run the actual 16-bit board entry with a save and scripted navigation keys."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def check(game, tables, pictures, save, dosbox, issue_order=False):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        shutil.copyfile(game, folder / "WARLORDS.EXE")
        shutil.copyfile(tables, folder / "SCENARIO.DAT")
        shutil.copyfile(save, folder / "GAME.SAV")
        ext = ".LBM" if (pictures / "SCENERY.LBM").is_file() else ".PCK"
        stems = ["MAIN", "STRAT", "SCENERY", "ARMIES"]
        if b"W1MOVE1\0" in tables.read_bytes():
            stems.append("CURS")
        for stem in stems:
            shutil.copyfile(pictures / (stem + ext), folder / (stem + ext))
        # DOS getch consumes an extended key as zero followed by its scan code.
        keys = [0, 77, 0, 80, 0, 71]
        if issue_order:
            keys.extend([13, 0, 77])  # select the capital's hero, then move east
        (folder / "KEYS.BIN").write_bytes(bytes([*keys, 27]))
        command = "warlords scenario.dat . game.sav" + (" next.sav" if issue_order else "") + " <keys.bin"
        lines = ["@echo off", "warlords scenario.dat . missing.sav <keys.bin", "if not errorlevel 1 goto done",
                 command, "if errorlevel 1 goto done"]
        if issue_order:
            lines.extend(["copy next.sav first.sav >nul", command, "if not errorlevel 1 goto done"])
        lines.extend(["echo ok>pass.txt", ":done", ""])
        (folder / "RUN.BAT").write_bytes("\r\n".join(lines).encode())
        config = folder / "dosbox.conf"
        config.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                          "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([str(dosbox), "-noconsole", "-conf", str(config)], cwd=folder, check=True,
                       timeout=45, env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), stdout=subprocess.DEVNULL)
        assert (folder / "PASS.TXT").read_text().strip().lower() == "ok"
        assert (folder / "GAME.SAV").read_bytes() == save.read_bytes()
        print(f"16-bit DOS board opened {ext} files and save, accepted navigation and exited")
        if issue_order:
            result = (folder / "NEXT.SAV").read_bytes()
            assert result == (folder / "FIRST.SAV").read_bytes()
            return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("game", "tables", "pictures", "save", "dosbox"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    check(args.game, args.tables, args.pictures, args.save, args.dosbox.resolve())
