"""Run the actual 16-bit board entry with a save and scripted navigation keys."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def check(game, tables, pictures, save, dosbox):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        shutil.copyfile(game, folder / "WARLORDS.EXE")
        shutil.copyfile(tables, folder / "SCENARIO.DAT")
        shutil.copyfile(save, folder / "GAME.SAV")
        ext = ".LBM" if (pictures / "SCENERY.LBM").is_file() else ".PCK"
        for stem in ("MAIN", "STRAT", "SCENERY", "ARMIES"):
            shutil.copyfile(pictures / (stem + ext), folder / (stem + ext))
        # DOS getch consumes an extended key as zero followed by its scan code.
        (folder / "KEYS.BIN").write_bytes(bytes([0, 77, 0, 80, 0, 71, 27]))
        (folder / "RUN.BAT").write_bytes(b"@echo off\r\nwarlords scenario.dat . missing.sav <keys.bin\r\n"
                                          b"if not errorlevel 1 goto done\r\n"
                                          b"warlords scenario.dat . game.sav <keys.bin\r\n"
                                          b"if errorlevel 1 goto done\r\necho ok>pass.txt\r\n:done\r\n")
        config = folder / "dosbox.conf"
        config.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                          "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([str(dosbox), "-noconsole", "-conf", str(config)], cwd=folder, check=True,
                       timeout=45, env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), stdout=subprocess.DEVNULL)
        assert (folder / "PASS.TXT").read_text().strip().lower() == "ok"
        assert (folder / "GAME.SAV").read_bytes() == save.read_bytes()
        print(f"16-bit DOS board opened {ext} files and save, accepted navigation and exited")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("game", "tables", "pictures", "save", "dosbox"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    check(args.game, args.tables, args.pictures, args.save, args.dosbox.resolve())
