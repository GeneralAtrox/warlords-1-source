"""Build warlords1_compare.dll, the library tools/check_function.py calls, with MSVC cl and link (no CMake).

Usage: python tools/build_compare_dll.py [OUTPUT_DIR] [--vcvars PATH_TO_vcvars64.bat] [--extra FILE.c ...]
Default OUTPUT_DIR: .work/checker/dll. Compiles the warlords1_core sources CMakeLists.txt lists, plus every
src/modern/warlords1/blocks/*.c (block-form rebuilds and the compare shims), with W1C_COMPARE defined, and exports
every defined external function (a .def file made from dumpbin /symbols). --extra adds scratch sources, e.g. a
deliberately broken variant for a negative check; never commit those. Runs on laptop2 (MSVC).
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src/modern/warlords1"
VSWHERE = r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"


def sources():
    text = (SOURCE / "CMakeLists.txt").read_text(encoding="utf-8")
    names = re.search(r"add_library\(warlords1_core STATIC ([^)]*)\)", text).group(1).split()
    for listed in re.findall(r"target_sources\(warlords1_core PRIVATE ([^)]*)\)", text):
        names += listed.split()
    stack = ROOT / "tools/dos_check/dos_check/check_stack.c"
    return [SOURCE / n for n in names] + sorted((SOURCE / "blocks").glob("*.c")) + [stack]


def find_vcvars():
    path = subprocess.run([VSWHERE, "-latest", "-products", "*", "-property", "installationPath"],
                          capture_output=True, text=True, timeout=60).stdout.strip()
    return str(Path(path) / "VC/Auxiliary/Build/vcvars64.bat")


def msvc(command, out, vcvars):
    """Run one command inside the vcvars environment, bounded, and fail loudly."""
    env = dict(os.environ, TEMP=str(out), TMP=str(out))
    env["PATH"] = str(Path(VSWHERE).parent) + os.pathsep + os.environ["PATH"]
    result = subprocess.run(f'call "{vcvars}" >nul && {command}', shell=True, cwd=out, timeout=600,
                            capture_output=True, text=True, env=env)
    if result.returncode:
        sys.exit(result.stdout + result.stderr)
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path, nargs="?", default=ROOT / ".work/checker/dll")
    parser.add_argument("--vcvars")
    parser.add_argument("--extra", type=Path, nargs="*", default=[])
    args = parser.parse_args()
    out, vcvars = args.out.resolve(), args.vcvars or find_vcvars()
    out.mkdir(parents=True, exist_ok=True)
    files = " ".join(f'"{s}"' for s in sources() + [e.resolve() for e in args.extra])
    includes = " ".join(f'/I"{SOURCE / d}"' for d in ("", "graphics", "computer", "blocks"))
    # A response file: the source list outgrows cmd's 8191-character line in a deep clone.
    (out / "sources.rsp").write_text(f"{includes} {files}\n", encoding="utf-8")
    msvc("cl /nologo /c /O2 /MD /W4 /WX /MP4 /std:c11 /D_CRT_SECURE_NO_WARNINGS /DW1C_COMPARE @sources.rsp", out, vcvars)
    objects = sorted(out.glob("*.obj"))
    # Response files for every tool: the object list too outgrows the command line as blocks/ grows.
    (out / "objects.rsp").write_text(" ".join(f'"{o.name}"' for o in objects) + "\n", encoding="utf-8")
    listing = msvc("dumpbin /nologo /symbols @objects.rsp", out, vcvars)
    exports = sorted({m.group(1) for m in re.finditer(r"SECT\w+\s+notype \(\)\s+External\s+\|\s+([A-Za-z]\w*)",
                                                      listing)} - {"main"})
    (out / "warlords1_compare.def").write_text("EXPORTS\n" + "".join(f"    {e}\n" for e in exports))
    msvc("link /nologo /DLL /DEF:warlords1_compare.def /OUT:warlords1_compare.dll @objects.rsp", out, vcvars)
    for o in objects:
        o.unlink()
    print(f"{out / 'warlords1_compare.dll'}: {len(exports)} functions exported")


if __name__ == "__main__":
    main()
