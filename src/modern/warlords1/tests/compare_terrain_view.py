"""Compare complete picture planes and map windows with both running DOS games."""
import argparse
from pathlib import Path
import os
import shutil
import struct
import subprocess
import tempfile
import zipfile

from compare_gameplay import Trace, words


def addresses(demo):
    if demo:
        return ((0x1fac, 0x16ae), (0x1fac, 0x290a), (0x1fac, 0x18ee),
                (0x1fac, 0x1f9a), (0, 0x96b4), 0x4e8, 0x4ca, 0x878c, 0xa940, 0x9ffe)
    return ((0x2845, 0x64), (0x2ea, 0x0a), (0x2845, 0x29e),
            (0x2845, 0x94e), (0xa12, 0x9a4), 0x528, 0x50a, 0x92b6, 0xb712, 0xad60)


def check_planes(trace, descriptor, output):
    assert len(output) % 4 == 0
    size = len(output) // 4
    for plane in range(4):
        trace.expect(0, output[plane * size:(plane + 1) * size], descriptor + 10 + plane * 2)


def boundary_picture():
    # Place the first back-reference at packed offset 1022, across the DOS
    # reader's 1024-byte refill boundary. All four planes expand to 1280 bytes.
    packed = bytearray(struct.pack("<3H", 0, 640, 16))
    expected = bytearray()
    for plane, distance in enumerate((1, 3, 256, 500)):
        data = bytes((i * 37 + plane * 61) % 251 for i in range(1014))
        for start in range(0, len(data), 128):
            literal = data[start:start+128]
            packed.append(len(literal) - 1)
            packed.extend(literal)
        if plane == 0:
            assert len(packed) - 6 == 1022
        packed.extend(((-distance >> 8) & 255, -distance & 255, 255))
        packed.extend(bytes([9]) + bytes(range(10)))
        period = data[-distance:]
        expected.extend(data + (period * (256 // distance + 1))[:256] + bytes(range(10)))
    return bytes(packed), bytes(expected)


def run(demo, cli, dos_cli, dosbox, research, installation, folder):
    edition = "demo-1.02" if demo else "retail-2.10"
    if demo:
        with zipfile.ZipFile(research / "references/WARLRD.ZIP") as archive:
            art = {n: archive.read(n) for n in archive.namelist() if n.endswith(".LBM")}
            board = archive.read("ILLURIA.MAP")
    else:
        art = {p.name.upper(): p.read_bytes() for p in (installation / "PICTS").glob("*.PCK")}
        board = (installation / "ILLURIA.MAP").read_bytes()
    assert len(art) == (9 if demo else 19)
    if not demo:
        art['BOUNDARY.PCK'], expected_boundary = boundary_picture()
    for name, image in art.items():
        (folder / name).write_bytes(image)
    boards = {"ILLURIA.MAP": board}
    boards["IDS.MAP"] = b"".join(struct.pack(">H", (i % 128) | (0xff80 if i % 2 else 0))
                                for i in range(109 * 156))
    for name, data in boards.items():
        (folder / name).write_bytes(data)
    trace = Trace()
    configure, load, allocate, release, draw, atlas, view, map_seg, left, top = addresses(demo)
    # Run the original 640 by 200 EGA setup, which installs the authentic blit callback.
    trace.command(10, *configure, 2, words([1]))
    trace.write(atlas, bytes(30))
    trace.write(view, bytes(30))
    fmt = "LBM" if demo else "PCK"
    commands = []

    def compiled(name, coordinates=()):
        index = len(commands)
        argv = [fmt, name, f"N{index}.BIN", *map(str, coordinates)]
        subprocess.run([str(cli), *argv], cwd=folder, check=True)
        commands.append([fmt, name, f"D{index}.BIN", *map(str, coordinates)])
        return (folder / argv[2]).read_bytes()

    def load_original(name):
        trace.write(0x1e80, b"\0" + name.encode("ascii") + b"\0")
        trace.invoke(load, (atlas, 0x1e81) if demo else (atlas, 0x1e80, 0x1e81), 0 if demo else 1)

    if demo:
        # Ruin order 122 reads the high byte of this descriptor's parent.
        # The release contains no raze picture. Exercise the original failed
        # lookup and a successful load/free cycle with each available image.
        raze_picture = 0x6a34
        parent = raze_picture + 28
        trace.expect(parent, words([0]))
        trace.write(0x1e81, b"ERAZE.LBM\0")
        trace.invoke(load, (raze_picture, 0x1e81), -9)
        trace.expect(parent, words([0]))
        for name in sorted(art):
            trace.group = "raze descriptor with " + name
            trace.write(0x1e81, name.encode("ascii") + b"\0")
            trace.invoke(load, (raze_picture, 0x1e81), 0)
            trace.expect(parent, words([0]))
            trace.command(10, 0x1fac, 0x2a68, 2, words([raze_picture]))
            trace.expect(parent, words([0]))

    for name in sorted(art):
        trace.group = name
        load_original(name)
        pixels = compiled(name)
        if name == 'BOUNDARY.PCK':
            assert pixels == expected_boundary
        check_planes(trace, atlas, pixels)
        trace.invoke(release, (atlas,), 1)
    scenery = "SCENERY." + fmt
    load_original(scenery)
    trace.invoke(allocate, (view, 360, 160), 1)
    for plane in range(4):
        trace.write(0, bytes(46 * 160), view + 10 + 2 * plane)
    windows = [(0, 0), (100, 0), (0, 148), (100, 148), (50, 74), (67, 41)]
    for name, data in boards.items():
        cells = struct.unpack(">17004H", data)
        trace.write(0x42, struct.pack("<17004H", *cells), map_seg)
        seen = set()
        for x, y in windows:
            trace.group = f"{edition} {name} at {x},{y}"
            for row in range(y, y + 8):
                seen.update(value & 127 for value in cells[row * 109 + x:row * 109 + x + 9])
            trace.write(left, words([x]))
            trace.write(top, words([y]))
            trace.invoke(draw, (), 1)
            check_planes(trace, view, compiled(scenery, (name, x, y)))
        if name == "IDS.MAP":
            assert len(seen) == 128
    trace.execute(dosbox, research / "decompilation", edition, files=art)
    if dos_cli:
        shutil.copyfile(dos_cli, folder / "W1VTEST.EXE")
        (folder / "RUN.BAT").write_text("\n".join("w1vtest " + " ".join(cmd) for cmd in commands) + "\n")
        config = folder / "dosbox.conf"
        config.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                          "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
        subprocess.run([str(dosbox), "-noconsole", "-conf", str(config)], cwd=folder, check=True, timeout=120,
                       env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), stdout=subprocess.DEVNULL)
        for i, cmd in enumerate(commands):
            assert (folder / cmd[2]).read_bytes() == (folder / f"N{i}.BIN").read_bytes(), cmd
    print(f"{edition}: {len(art)} full pictures, {len(windows) * len(boards)} complete terrain windows")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path, help="local Warlords 1 research directory")
    parser.add_argument("installation", type=Path, help="local retail game directory")
    parser.add_argument("dosbox", type=Path)
    parser.add_argument("native_probe", type=Path)
    parser.add_argument("--dos-probe", type=Path)
    args = parser.parse_args()
    for demo in (False, True):
        with tempfile.TemporaryDirectory() as temp:
            run(demo, args.native_probe.resolve(), args.dos_probe.resolve() if args.dos_probe else None,
                args.dosbox.resolve(), args.research.resolve(), args.installation.resolve(), Path(temp))
