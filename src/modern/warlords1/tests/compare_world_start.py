"""Generate fresh Illuria saves and compare the complete files to the DOS games."""
import argparse
import ctypes as ct
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

from compare_armies import Army, AP, I
from compare_dos import EDITIONS
from compare_gameplay import FarPointerBlock, Trace, words
from compare_saves import LAYOUT as SAVES, SavedGame, mirror


sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
from prepare_scenario import extract

B = ct.c_uint8
class Setup(ct.Structure):
    _fields_ = [("memory", B * 4992), ("initial", B * 9), ("symbols", B * 9),
                ("used", B * 41), ("following", B * 2), ("cursor", AP), ("selection", AP)]


# Addresses are relative to the DOS load segment. Each edition has its own data segment.
STARTS = {
    "retail-2.10": ((0x9f, 0xf9c), (0x6c7, 0xc), (0x1de9, 4), (0xb90, 6), (0xb90, 0x1c),
                    0xb8e6, 0xb8c6, 0x9388, 0x833e, 0xb2e2, 0xaa60),
    "demo-1.02": ((0, 0x173d), (0, 0x5ad8), (0xfb6, 0x7680), (0, 0x9f38), (0, 0x9f4e),
                  0xab12, 0xaaf2, 0x884e, 0x7810, 0xa56a, 0x9d52),
}
MAP_HASH = "33c76e5653392f66280963a251199edd3119508ee622cb46940c46cea83fde0e"
SEEDS = (0, 1, 2, 1990, 30091, 32638, 65535)


def compare_case(version, seed, lib, executable, research, dosbox, folder, data, map_file):
    demo = int(version == "demo-1.02")
    load_map, reset, ruins, start, prepare, memory, symbols, used, spill, selected, cursor = STARTS[version]
    load, save, filename, slot, label, army_segment, map_segment, _, _ = SAVES[version]
    state, transient = SavedGame(), Setup()
    pool, tiles = (Army * 2000)(), (ct.c_uint16 * (109 * 156))()
    state.prod.pool, state.prod.tiles = pool, tiles
    edition = ct.c_int()
    assert lib.w1_test_read_tables(bytes(data), ct.byref(edition), ct.byref(state), ct.byref(transient))
    assert edition.value == demo and lib.w1_test_read_map(bytes(map_file), tiles)
    assert bytes(tiles) == struct.pack("<17004H", *struct.unpack(">17004H", map_file.read_bytes()))
    trace = Trace()
    trace.group = f"{version} new game, seed {seed}"
    trace.invoke(load_map, (), 1)
    trace.expect(0x42, bytes(tiles), map_segment)
    if demo:
        state.dip.human[:] = (0, 0, 0, 0, 1, 0, 0, 0)
        state.difficulty[:] = (1, 0, 3, 1, 3, 3, 3, 3)
        trace.write(0x7358, bytes(state.dip.human))
        trace.write(0x7368, bytes(state.difficulty))
    rng = ct.c_uint32(seed)
    trace.write(EDITIONS[version][-1], bytes(rng))
    trace.write(memory, bytes([0x99]) * 4992)
    transient.memory[:] = bytes([0x99]) * 4992
    if seed % 3 == 0:
        trace.command(10, *start, 0)
    else:
        trace.invoke(reset if seed % 3 == 1 else prepare, (), 1)
        trace.invoke(ruins, (), 1)
    lib.w1_start_new_game(edition, ct.byref(state), ct.byref(transient), ct.byref(rng))
    assert ct.addressof(transient.cursor.contents) == ct.addressof(pool) and not transient.selection
    trace.expect(selected, bytes(4))
    trace.command(2, 0xffff, army_segment, 2)
    trace.command(2, 0xffff, cursor, 4)
    trace.checks.append(("army cursor and relocated segment", FarPointerBlock([0])))
    trace.expect(EDITIONS[version][-1], bytes(rng))
    trace.expect(memory, bytes(transient.memory))
    trace.expect(symbols, bytes(transient.symbols))
    trace.expect(0, bytes(transient.used), used)
    trace.expect(spill, bytes(transient.following))
    mirror(trace.expect, state, pool, tiles, version)

    out = folder / f"{seed}.sav"
    subprocess.run([str(executable), str(data), str(map_file), str(seed), str(out)],
                   check=True, stdout=subprocess.DEVNULL)
    actual = out.read_bytes()
    trace.write(filename, b"DOS.SAV\0")
    trace.write(slot, words([0]))
    trace.write(label, b"Illuria".ljust(16, b"\0"))
    trace.invoke(save, (), 1)
    # Ask the original loader to open the native program's file as well.
    trace.write(filename, b"NATIVE.SAV\0")
    trace.invoke(load, (), 1)
    mirror(trace.expect, state, pool, tiles, version)
    original = trace.execute(dosbox, research, version,
                             files={"ILLURIA.MAP": map_file.read_bytes(), "NATIVE.SAV": actual},
                             output_files=("DOS.SAV",))["DOS.SAV"]
    if original != actual:
        diff = next((i for i, (a, b) in enumerate(zip(original, actual)) if a != b), min(len(actual), len(original)))
        raise ValueError(f"{version} seed {seed}: save differs at {diff}, lengths {len(original)}/{len(actual)}")
    return len(trace.checks)


def compare_dos_build(executable, dosbox, folder):
    shutil.copyfile(executable, folder / "W1NEW.EXE")
    commands = ["@echo off"]
    for seed in SEEDS:
        commands += [f"W1NEW SCENARIO.DAT ILLURIA.MAP {seed} D{seed}.SAV", "if errorlevel 1 goto done"]
    # Creating a second save at the same path must fail and leave the first one intact.
    commands += ["W1NEW SCENARIO.DAT ILLURIA.MAP 1 D0.SAV", "if not errorlevel 1 goto done",
                 "echo pass>PASS.TXT", ":done"]
    (folder / "RUN.BAT").write_bytes(("\r\n".join(commands) + "\r\n").encode("ascii"))
    config = folder / "dosbox.conf"
    config.write_text("[cpu]\ncycles=max\n[mixer]\nnosound=true\n[autoexec]\nmount c .\nc:\ncall RUN.BAT\nexit\n")
    subprocess.run([str(dosbox), "-noconsole", "-conf", str(config)], cwd=folder, timeout=120, check=True,
                   env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), stdout=subprocess.DEVNULL)
    assert (folder / "PASS.TXT").read_text().strip() == "pass"
    for seed in SEEDS:
        assert (folder / f"D{seed}.SAV").read_bytes() == (folder / f"{seed}.sav").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--research", type=Path, required=True)
    parser.add_argument("--dosbox", type=Path, required=True)
    parser.add_argument("--deark", required=True)
    parser.add_argument("--dos-build", type=Path, help="also run the reconstructed DOS w1new")
    options = parser.parse_args()
    lib = ct.CDLL(str(options.library.resolve()))
    state, setup, uint32 = ct.POINTER(SavedGame), ct.POINTER(Setup), ct.POINTER(ct.c_uint32)
    lib.w1_test_read_tables.argtypes = (ct.c_char_p, ct.POINTER(ct.c_int), state, setup)
    lib.w1_test_read_map.argtypes = (ct.c_char_p, ct.POINTER(ct.c_uint16))
    lib.w1_start_new_game.argtypes, lib.w1_start_new_game.restype = (ct.c_int, state, setup, uint32), None
    research = options.research.resolve()
    refs = research.parent / "references"
    for version in STARTS:
        demo = version == "demo-1.02"
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            if demo:
                original = refs / "local-builds/demo-dos-1.02/WARDEMO.EXE"
                with zipfile.ZipFile(refs / "WARLRD.ZIP") as archive:
                    raw_map = archive.read("ILLURIA.MAP")
            else:
                original = refs / "local-builds/retail-dos-2.10/WARLORDS.EXE"
                raw_map = original.with_name("ILLURIA.MAP").read_bytes()
            assert hashlib.sha256(raw_map).hexdigest() == MAP_HASH
            map_file, data = folder / "ILLURIA.MAP", folder / "SCENARIO.DAT"
            map_file.write_bytes(raw_map)
            _, records = extract(original, options.deark)
            assert extract(research / version / EDITIONS[version][0])[1] == records
            data.write_bytes(records)
            checks = sum(compare_case(version, seed, lib, options.executable.resolve(), research,
                                      options.dosbox.resolve(), folder, data, map_file)
                         for seed in SEEDS)
            print(f"{version}: 7 complete new games, saves identical and reloaded in DOS; {checks} comparisons.")
            if options.dos_build:
                compare_dos_build(options.dos_build.resolve(), options.dosbox.resolve(), folder)
                print(f"{version}: reconstructed DOS program wrote all seven saves byte for byte.")


if __name__ == "__main__":
    main()
