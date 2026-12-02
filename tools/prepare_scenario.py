"""Extract the starting scenario records from a local copy of Warlords I."""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


# Original DOS data segment, relative to the beginning of the load module.
EDITIONS = (
    ("retail 2.10", 0x44c00, "1b8b64ccfd5de177088307c42fdc654542f3672a1512b51a80533f195dd46679",
     "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771"),
    ("demo 1.02", 0x3f8f0, "4bb3be33cb32a6e19018e303803ee2089778caec1bb94e9198f4d576e4dca852",
     "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02"),
)
# Length and DGROUP offset in each edition. The C reader uses the same record order.
TABLES = (
    (8000, 0x4632, 0x3a90),  # city descriptions and production rules
    (1600, 0x6cc0, 0x612a),  # unit serial numbers
    (16, 0x20be, 0x17ba), (16, 0x20ce, 0x17ca), (16, 0x20ae, 0x17aa),
    (16, 0x2322, 0x1a1e), (160, 0x20de, 0x17da),  # alive, player records
    (420, 0x217e, 0x187a), (1120, 0x7ec6, 0x7398), (40, 0x65be, 0x5a28),
    (16, 0x7e86, 0x7358), (16, 0x7e96, 0x7368), (32, 0x3f42, 0x340e),
    (16, 0x4356, 0x3822),  # x and y offsets of the four city squares
    (9, 0x2077, 0x1797), (2, 0x833e, 0x7810),  # initial symbols, word following ruins
)


def load_module(image):
    if len(image) < 32 or image[:2] != b"MZ":
        raise ValueError("Expected the original DOS executable")
    return image[16 * struct.unpack_from("<H", image, 8)[0]:]


def unpack(source, edition, deark):
    if not deark:
        raise ValueError("For a packed game, install Deark and pass its executable with --deark")
    with tempfile.TemporaryDirectory() as directory:
        for module in (("lzexe", "exepack") if edition else ("lzexe",)):
            folder = Path(directory) / module
            folder.mkdir()
            subprocess.run([deark, "-q", "-m", module, "-opt", "execomp:align=512",
                            "-od", str(folder), str(source)], check=True)
            outputs = list(folder.iterdir())
            if len(outputs) != 1:
                raise ValueError(f"Expected one file from {module}")
            source = outputs[0]
        return load_module(source.read_bytes())


def extract(source, deark=None):
    data = source.read_bytes()
    image = load_module(data)
    packed = hashlib.sha256(data).hexdigest()
    digest = hashlib.sha256(image).hexdigest()
    for edition, (name, ds, packed_hash, image_hash) in enumerate(EDITIONS):
        if packed_hash == packed:
            image = unpack(source, edition, deark)
        elif digest != image_hash:
            continue
        if hashlib.sha256(image).hexdigest() != image_hash:
            raise ValueError(f"Unexpected unpacked {name} load module")
        result = bytearray(b"W1SCEN1" + bytes([edition]))
        for length, retail, demo in TABLES:
            start = ds + (demo if edition else retail)
            result.extend(image[start:start + length])
        for length, retail, demo in ((52, 0x9392, 0x8858), (41, 0x9388, 0x884e)):
            segment = struct.unpack_from("<H", image, ds + (demo if edition else retail))[0]
            result.extend(image[16 * segment:16 * segment + length])
        return name, result
    raise ValueError("Unrecognized executable. The supported releases are retail 2.10 and demo 1.02.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path, help="local scenario tables, e.g. build/SCENARIO.DAT")
    parser.add_argument("--deark", default=shutil.which("deark"))
    args = parser.parse_args()
    try:
        name, data = extract(args.executable.resolve(), args.deark)
        if args.output.resolve() == args.executable.resolve():
            raise ValueError("The output path must be different from the original executable")
        args.output.write_bytes(data)
        print(f"{name}: wrote {len(data)} bytes of scenario data to {args.output}")
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"{exc}\n")
