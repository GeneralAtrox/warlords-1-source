"""MSVC compare builds. Only generated translation units change between batches."""
from functools import cached_property, cache
import hashlib
import os
from pathlib import Path
import re
import subprocess
import shutil


@cache
def environment():
    if os.getenv("VCToolsInstallDir"):
        return {k.upper(): v for k, v in os.environ.items()}
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
                                  "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                  "-property", "installationPath"], text=True, timeout=30).strip()
    vcvars = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    env = dict(os.environ, PATH=str(vswhere.parent) + os.pathsep + os.environ["PATH"])
    listing = subprocess.check_output(f'call "{vcvars}" >nul && set', env=env, shell=True, timeout=60, text=True)
    pairs = (line.split("=", 1) for line in listing.splitlines() if "=" in line and not line.startswith("="))
    return {k.upper(): v for k, v in pairs}


def digest(paths):
    h = hashlib.sha256()
    for path in sorted(set(paths)):
        h.update(str(path).encode() + b"\0")
        h.update(hashlib.sha256(path.read_bytes()).digest())
    return h.hexdigest()


def compare_lanes(source, family):
    """Read the literal compare sources and definitions used by both non-CMake builds."""
    targets = ("warlords2_deluxe_(?:objects|compare)" if family == "warlords2-deluxe"
               else "warlords2_classic_compare")
    private = rf"\s*{targets}\s+PRIVATE\s+"
    fragments = sorted(source.glob("lane*.cmake"))
    names, definitions = [], []
    for path in fragments:
        text = re.sub(r"#.*", "", path.read_text(encoding="utf8")).replace('"', '')
        for files in re.findall(r"target_sources\(" + private + r"([^)]*)\)", text):
            names.extend(files.replace("${CMAKE_CURRENT_SOURCE_DIR}/", "").split())
        for flags in re.findall(r"(?:add_compile_definitions\(|target_compile_definitions\("
                                + private + r")([^)]*)\)", text):
            definitions.extend("/D" + flag for flag in flags.split())
    return fragments, list(dict.fromkeys(names)), list(dict.fromkeys(definitions))


def classic_lanes(source):
    # Also imported by Warlords II's standalone MSVC build.
    return compare_lanes(source, "warlords2-classic")


class Build:
    def __init__(self, family):
        from .config import EDITION, KIT, ROOT, WORK

        self.family = family
        self.source = ROOT / "src/modern" / family
        self.msc = family == "warlords1"
        cmake = self.source / "CMakeLists.txt"
        text = cmake.read_text(encoding="utf8")
        target = {"warlords1": "warlords1_core STATIC",
                  "warlords2-classic": "warlords2_classic_compare SHARED EXCLUDE_FROM_ALL",
                  "warlords2-deluxe": "warlords2_deluxe_objects OBJECT"}[family]
        names = re.search(r"add_library\(" + target + r"\s+([^)]*)\)", text)[1].split()
        for more in re.findall(r"target_sources\(" + target.split()[0] + r"\s+PRIVATE\s+([^)]*)\)", text):
            names.extend(more.split())
        fragments, flags = [], []
        if not self.msc:
            fragments, extra, flags = compare_lanes(self.source, family)
            names.extend(extra)
        self.files = [(self.source / n).resolve() for n in names]
        dirs = [self.source]
        if self.msc:
            self.files.extend(sorted((self.source / "blocks").glob("*.c")))
            dirs.extend(self.source / sub for sub in ("graphics", "computer", "blocks"))
        self.stack = KIT / "check_stack.c"
        self.flags = ["/nologo", "/O2", "/MD", "/std:c11", "/D_CRT_SECURE_NO_WARNINGS",
                      "/DW1C_COMPARE" if self.msc else "/DW2C_COMPARE", *("/I" + str(d) for d in dirs)]
        self.flags.extend(flags)
        self.revision = digest([*self.files, self.stack, cmake, *fragments, KIT / "build.py",
                                *(ROOT / "src/modern").rglob("*.h")])
        if self.msc and EDITION == "demo-1.02":
            # Shared W1 wrappers contain edition-specific DOS addresses.
            # Keep preprocessing, the baseline and every mutant on the same ABI.
            self.flags.append("/DW1C_DEMO_102")
            self.revision = hashlib.sha256((self.revision + EDITION).encode()).hexdigest()
        self.out = WORK / family / self.revision[:24]
        self.out.mkdir(parents=True, exist_ok=True)
        self.objects = {p: self.out / f"{p.stem}.obj" for p in [*self.files, self.stack]}
        if len(set(self.objects.values())) != len(self.objects):
            raise ValueError("duplicate object basename")

    def run(self, tool, args, cwd=None):
        cwd = cwd or self.out
        cmd = [tool, *args]
        if len(subprocess.list2cmdline(cmd)) > 7000:
            rsp = cwd / (tool + ".rsp")
            rsp.write_text(subprocess.list2cmdline(args) + "\n")
            cmd = [tool, "@" + str(rsp)]
        cmd[0] = shutil.which(tool, path=environment()["PATH"]) or tool
        proc = subprocess.run(cmd, env=dict(environment(), TMP=str(cwd), TEMP=str(cwd)), cwd=cwd,
                              timeout=240, capture_output=True)
        if proc.returncode:
            raise RuntimeError((proc.stdout[-2400:] + proc.stderr[-1000:]).decode(errors="replace"))
        return proc.stdout

    @cache
    def preprocessed_text(self, path):
        return self.run("cl", [*self.flags, "/EP", str(path)]).decode("utf-8", errors="replace")

    @cache
    def preprocessed(self, path):
        return hashlib.sha256(self.preprocessed_text(path).encode("utf-8")).hexdigest()

    @cached_property
    def library(self):
        dll = self.out / "baseline.dll"
        if dll.exists() and all(obj.exists() for obj in self.objects.values()):
            return dll
        self.run("cl", [*self.flags, "/c", "/W4", "/WX", str(self.stack)])
        warnings = ["/W4", "/WX"] if self.family == "warlords2-deluxe" else ["/W3"]
        self.run("cl", [*self.flags, "/c", *warnings, "/MP4", *map(str, self.files)])
        objects = list(map(str, self.objects.values()))
        listing = self.run("dumpbin", ["/nologo", "/symbols", *objects])
        names = set(re.findall(rb"SECT\w+\s+notype \(\)\s+External\s+\|\s+([A-Za-z]\w*)", listing))
        exports = sorted(n for n in names if n != b"main" and (self.msc or n.startswith((b"w2c_", b"w2d_", b"dos_"))))
        (self.out / "exports.def").write_bytes(b"EXPORTS\n" + b"\n".join(exports) + b"\n")
        self.link(self.out, dll, objects)
        return dll

    def link(self, cwd, dll, objects):
        self.run("link", ["/nologo", "/DLL", "/INCREMENTAL:NO", "/DEF:" + str(self.out / "exports.def"),
                          "/OUT:" + str(dll), *objects], cwd)

    def batch(self, cwd, sources, replaced):
        c_files = []
        objs = []
        for name, text in sources.items():
            generated = cwd / name
            generated.write_text(text, encoding="utf8")
            c_files.append(str(generated))
            objs.append(generated.with_suffix(".obj").name)
        self.run("cl", [*self.flags, "/c", "/W3", *c_files], cwd)
        dll = cwd / "mutants.dll"
        self.link(cwd, dll, [*objs, *(str(obj) for p, obj in self.objects.items() if p not in replaced)])
        return dll
