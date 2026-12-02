"""Run a DOS test executable and propagate its success or failure to CTest."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(executable, fixtures):
    dosbox = os.environ.get("DOSBOX") or shutil.which("dosbox")
    if not dosbox:
        raise SystemExit("Set DOSBOX to the path of the DOSBox executable.")
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        shutil.copyfile(executable, work / "TEST.EXE")
        arguments = []
        for index, source in enumerate(fixtures, 1):
            name = f"DATA{index}.TXT"
            shutil.copyfile(source, work / name)
            arguments.append(name)
        command = " ".join(["TEST.EXE", *arguments])
        (work / "RUN.BAT").write_bytes(
            f"@echo off\r\n{command} > OUTPUT.TXT\r\n".encode("ascii") +
            b"if errorlevel 1 goto failed\r\necho PASS>STATUS.TXT\r\ngoto done\r\n"
            b":failed\r\necho FAIL>STATUS.TXT\r\n:done\r\n"
        )
        config = work / "dosbox.conf"
        config.write_text(
            "[sdl]\nfullscreen=false\n[dosbox]\nmemsize=8\n[cpu]\ncycles=max\n"
            "[mixer]\nnosound=true\n[autoexec]\nmount c .\nc:\ncall RUN.BAT\nexit\n",
            encoding="ascii",
        )
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        result = subprocess.run(
            [dosbox, "-noconsole", "-conf", str(config)], cwd=work, env=env,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            capture_output=True, timeout=120,
        )
        if (work / "OUTPUT.TXT").exists():
            print((work / "OUTPUT.TXT").read_text(encoding="cp437"), end="")
        status = work / "STATUS.TXT"
        if result.returncode or not status.exists() or status.read_text().strip() != "PASS":
            print(result.stderr.decode(errors="replace"), file=sys.stderr)
            return 1
        return 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Usage: run_dos_test.py TEST.EXE [input-file ...]")
    sys.exit(run(Path(sys.argv[1]), [Path(arg) for arg in sys.argv[2:]]))
