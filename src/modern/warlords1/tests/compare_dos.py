"""Compare the compiled native core with both original games under their DOS runtime."""
import argparse
import csv
import hashlib
import itertools
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

from keystone import Ks, KS_ARCH_X86, KS_MODE_16


HERE = Path(__file__).resolve().parent
FIELDS = "x1 y1 x2 y2 initial_state direction distance abs random next_state seeded_state".split()
INPUT = struct.Struct("<4hI")
OUTPUT = struct.Struct("<hhhHII")
# CRT entry's call to game main, original main, geometry segment and offsets,
# runtime segment and offsets (abs, rand, srand), and RNG state offset in DS.
EDITIONS = {
    "retail-2.10": ("WARLORDS.mz.exe", "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771",
                   0xa9, (0x260, 4), 0x2257, (0x1c15, 0x1b8f), 0x29e5, (0x2c6a, 0x2c92, 0x2c80), 0x8fa2),
    "demo-1.02": ("WARDEMO.mz.exe", "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02",
                 0x51d7, (0, 0x20c6), 0x0fb6, (0xd62b, 0xd5a5), 0x1fac, (0x7ca6, 0x7cce, 0x7cbc), 0x8478),
}


def make_cases():
    # The short fixture spans every compass direction, both arithmetic wraps
    # and values on either side of the signed-square boundary.
    offsets = [(0, 0), (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1),
               (3, 4), (1, 2), (127, 128), (128, 128), (181, 0), (182, 0), (255, 1), (256, 0), (257, 2)]
    points = [(0, 0, x, y) for x, y in offsets]
    points.extend([(-32768, 32767, 32767, -32768), (32767, 32767, -32768, -32768),
                   (-32768, 0, 0, 0), (-1234, 156, 107, -1), (108, 155, 0, 0)])
    sets = list(points)
    sets.extend(itertools.product((-32768, -1, 0, 1, 32767), repeat=4))
    rng = random.Random(210102)
    sets.extend(tuple(rng.randint(-32768, 32767) for _ in range(4)) for _ in range(257))
    edge_seeds = [0, 1, 0xffffffff, 0x7fffffff, 0x80000000, 0x12345678, 0x12345679, 0xffff0000]
    cases = [(*coords, edge_seeds[i] if i < len(edge_seeds) else rng.getrandbits(32))
             for i, coords in enumerate(sets)]
    return cases, len(points)


def probe_image(path, edition, program="dos_probe.s"):
    filename, expected, call_offset, main, geometry, offsets, runtime, runtime_offsets, state = edition
    file_image = bytearray((path / filename).read_bytes())
    header = struct.unpack_from("<14H", file_image)
    base = 16 * header[4]
    assert header[0] == 0x5a4d and hashlib.sha256(file_image[base:]).hexdigest() == expected
    main_linear = main[0] * 16 + main[1]
    probe_seg = (main_linear + 15) // 16
    source = (HERE / program).read_text().replace("DRIVER_SEG", hex(probe_seg))
    source = "\n".join(line.partition(";")[0] for line in source.splitlines())
    source = source.replace("RNG_LO", hex(state)).replace("RNG_HI", hex(state + 2))
    probe = bytearray(Ks(KS_ARCH_X86, KS_MODE_16).asm(source)[0])
    start = probe_seg * 16
    end = start + len(probe)
    # Keep the original MZ size and CRT initialization, including its floating
    # point interrupt handlers. Put the test driver into unused game-main code.
    old = [struct.unpack_from("<HH", file_image, header[12] + 4*i) for i in range(header[3])]
    relocs = [(off, seg) for off, seg in old if not start <= seg * 16 + off < end]
    call = header[11] * 16 + call_offset
    assert file_image[base + call:base + call + 5] == b"\x9a" + struct.pack("<HH", main[1], main[0])
    assert any(seg * 16 + off == call + 3 for off, seg in relocs)
    struct.pack_into("<HH", file_image, base + call + 1, 0, probe_seg)
    targets = [(geometry, off) for off in offsets] + [(runtime, off) for off in runtime_offsets] if program == "dos_probe.s" else []
    for i, (seg, off) in enumerate(targets):
        assert not start <= 16 * seg + off < end
        marker = b"\x9a" + struct.pack("<HH", 0, 0xf101 + i)
        assert probe.count(marker) == 1
        pos = probe.index(marker) + 1
        struct.pack_into("<HH", probe, pos, off, seg)
        relocs.append((pos + 2, probe_seg))
    file_image[base + start:base + end] = probe
    assert header[12] + len(relocs) * 4 <= base
    struct.pack_into("<H", file_image, 6, len(relocs))
    for i, reloc in enumerate(relocs):
        struct.pack_into("<HH", file_image, header[12] + 4 * i, *reloc)
    return file_image


def collect(dosbox, research, edition, cases):
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        (work / "PROBE.EXE").write_bytes(probe_image(research / edition, EDITIONS[edition]))
        (work / "CASES.BIN").write_bytes(b"".join(INPUT.pack(*row) for row in cases))
        config = work / "probe.conf"
        config.write_text('[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n'
                          f'[autoexec]\nmount c "{work}"\nc:\nprobe.exe <cases.bin >out.bin\nexit\n')
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        subprocess.run([str(dosbox), "-noconsole", "-conf", str(config)], cwd=work, env=env,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), timeout=90, check=True)
        raw = (work / "OUT.BIN").read_bytes()
        if len(raw) != len(cases) * OUTPUT.size:
            raise ValueError(f"{edition} returned {len(raw)} bytes for {len(cases)} records; first bytes {raw[:64]!r}")
        return [(*inputs, *outputs) for inputs, outputs in zip(cases, OUTPUT.iter_unpack(raw))]


def write_cases(path, rows):
    with path.open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", type=Path, required=True, help="Warlords 1/decompilation directory")
    parser.add_argument("--dosbox", type=Path, required=True, help="DOSBox executable")
    parser.add_argument("--native", type=Path, required=True, help="built warlords1_verify executable")
    parser.add_argument("--dos-build", type=Path, help="also compare the reconstructed 16-bit warlords1_verify")
    parser.add_argument("--write-fixture", action="store_true", help="replace the short portable test fixture")
    args = parser.parse_args()
    cases, short_length = make_cases()
    previous = None
    for edition in EDITIONS:
        result = collect(args.dosbox.resolve(), args.research.resolve(), edition, cases)
        with tempfile.TemporaryDirectory() as temp:
            table = Path(temp) / "cases.tsv"
            write_cases(table, result)
            subprocess.run([str(args.native.resolve()), str(table)], check=True)
            if args.dos_build:
                runner = HERE.parents[3] / "tools/run_dos_test.py"
                subprocess.run([sys.executable, str(runner), str(args.dos_build.resolve()), str(table)],
                               env=dict(os.environ, DOSBOX=str(args.dosbox.resolve())), check=True)
        if previous is not None and result != previous:
            raise ValueError("DOS editions differ on the supplied cases")
        previous = result
        print(f"{edition}: {len(result)} cases executed under DOS and compared with compiled C")
    fixture = HERE / "dos-cases.tsv"
    if args.write_fixture:
        write_cases(fixture, previous[:short_length])
    else:
        with fixture.open(newline="") as stream:
            saved = list(csv.reader(stream, delimiter="\t"))
        assert saved[0] == FIELDS and [tuple(map(int, row)) for row in saved[1:]] == previous[:short_length]


if __name__ == "__main__":
    main()
