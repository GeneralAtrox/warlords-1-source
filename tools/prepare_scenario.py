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


def append_extension(output, tag, payload):
    if len(tag) != 8 or len(payload) > 65535:
        raise ValueError("Expected an eight-byte extension tag and a 16-bit data length")
    output.extend(tag + struct.pack("<H", len(payload)) + payload)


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
        # Append the hero tables so existing scenario-only readers stay compatible.
        result.extend(b"W1HERO1\0")
        def padded_string(offset, width):
            text = image[ds + offset:ds + offset + width].split(b"\0", 1)[0]
            if len(text) == width:
                raise ValueError("Unterminated game text record")
            return text.ljust(width, b"\0")
        names = 0x20ca if edition else 0x2a1c
        for i in range(64):
            if edition and i == 63:
                result.extend(bytes(16))
            else:
                ptr = struct.unpack_from("<H", image, ds + names + 2*i)[0]
                result.extend(padded_string(ptr, 16))
        for i in range(11):
            if edition:
                result.extend(bytes(6))
            else:
                ptr = struct.unpack_from("<H", image, ds + 0x2a06 + 2*i)[0]
                result.extend(padded_string(ptr, 6))
        result.extend(padded_string(0x5a1b, 18) if edition else bytes(18))
        for size, offset in ((32, 0x3842 if edition else 0x4376), (16, 0x5a72 if edition else 0x6608)):
            result.extend(image[ds + offset:ds + offset + size])
        segment = struct.unpack_from("<H", image, ds + (0x8864 if edition else 0x939e))[0]
        result.extend(image[16 * segment:16 * segment + 6*24])
        # Four VGA palettes. The DOS code stores each color channel in its
        # own array of words and passes the low byte to the video BIOS.
        palette = ds + (0x7b8 if edition else 0x940)
        result.extend(b"W1VIDEO1")
        for i in range(64):
            for channel in range(3):
                result.append(image[palette + 2 * i + 128 * channel])
        result.extend(b"W1MOVE1\0")
        for length, retail, demo in ((16, 0x32ea, 0x297c), (256, 0x3934, 0x2fc6),
                                     (384, 0x37b4, 0x2e46), (32, 0x4376, 0x3842)):
            offset = ds + (demo if edition else retail)
            result.extend(image[offset:offset + length])
        for length, offset, retail, demo in ((20, 0x16, 0x9340, 0x880a), (22, 0, 0x9342, 0x880c),
                                             (384, 0x2a, 0x9344, 0x880e), (192, 0x1aa, 0x933e, 0x8808)):
            segment = struct.unpack_from("<H", image, ds + (demo if edition else retail))[0]
            start = segment * 16 + offset
            result.extend(image[start:start + length])
        offset = ds + (0x3456 if edition else 0x3f8a)
        result.extend(image[offset:offset + 80 * 6 * 2])
        cursor = ds + (0x77fa if edition else 0x8328)
        for i in range(14):
            start = cursor + 12*i + 8
            result.extend(image[start:start + 4])
        ai = bytearray()
        for length, retail, demo in ((32, 0x4396, 0x3842), (32, 0x43b6, 0x3842),
                                     (8, 0x43ec, 0x3878), (18, None, 0x38dc),
                                     (14, 0x4400, 0x388e), (2, None, 0x3a86),
                                     (8, 0x3a60, 0x30f2), (96, 0x3a68, 0x30fa)):
            offset = demo if edition else retail
            ai.extend(bytes(length) if offset is None else image[ds+offset:ds+offset+length])
        append_extension(result, b"W1AIDATA", ai)
        guardians = ds + (0x1b3e if edition else 0x2442)
        append_extension(result, b"W1MARCH1", image[guardians:guardians+24])
        if not edition:
            append_extension(result, b"W1HRSORD", image[ds+0x3ac8:ds+0x3b48])
        price_segment = struct.unpack_from("<H", image, ds + (0x8834 if edition else 0x936c))[0] * 16
        city_ai = bytearray(image[price_segment:price_segment+22])
        city_ai.extend(image[ds+0x38ac:ds+0x38c2] if edition else bytes(22))
        corners = ds + (0x3308 if edition else 0x3e28)
        city_ai.extend(image[corners:corners+16])
        priority = ds + (0x3880 if edition else 0x43f4)
        city_ai.extend(image[priority:priority+(14 if edition else 12)])
        if not edition:
            city_ai.extend(bytes(2))
        append_extension(result, b"W1CITYAI", city_ai)
        limits = ds + (0x3862 if edition else 0x43d6)
        outside_owner = image[ds+0x3a45] if edition else 0
        append_extension(result, b"W1WARAI1", image[limits:limits+22] + struct.pack("<h", outside_owner))
        units = 0x398a if edition else 0x44f2
        report = bytearray()
        for ptr in struct.unpack_from("<16H", image, ds + units):
            report.extend(padded_string(ptr, 24))
        offsets = ((0x68ca, 0x6903, 0x692b, 0x694e, 0x6926, 0x696c) if edition else
                   (0x744e, 0x7487, 0x74af, 0x74d2, 0x74aa, 0x74f0))
        for index, ptr in enumerate(offsets):
            if index < 3 and image[ds + ptr: ds + ptr + 2] != b"%s":
                raise ValueError("Unknown city name placeholder in production report")
            report.extend(padded_string(ptr + (2 if index < 3 else 0), 64))
        append_extension(result, b"W1REPORT", report)
        # Keep the two city names as arguments. Only the three literal spans
        # of the local game's transfer message go into the scenario table.
        notice = padded_string(0x6105 if edition else 0x6c9b, 64).split(b"\0", 1)[0]
        spans = notice.split(b"%s")
        if len(spans) != 3 or any(len(span) >= 40 for span in spans):
            raise ValueError("Unknown city transfer message")
        city_text = padded_string(0x67ea if edition else 0x7380, 64)
        append_extension(result, b"W1CITYUI", city_text + b"".join(span.ljust(40,b"\0") for span in spans))
        # The library stores its sayings and place names as near pointers in DGROUP.
        offsets = ((0x6f56, 0x6f73, 0x6f9c, 0x6fb9, 0x6fd0, 0x6fe5, 0x7000, 0x7012)
                   if edition else (0x7a84, 0x7aa1, 0x7aca, 0x7ae7, 0x7afe, 0x7b13, 0x7b2e, 0x7b40))
        library = bytearray().join(padded_string(offset, 48) for offset in offsets)
        for table, count, width in ((0x6cec if edition else 0x781a, 12, 64),
                                    (0x5d0e if edition else 0x68a4, 8, 24),
                                    (0x1b2a if edition else 0x242e, 10, 16)):
            for pointer in struct.unpack_from(f"<{count}H", image, ds + table):
                library.extend(padded_string(pointer, width))
        # A maximum DOS roll can select the record immediately beyond the site array.
        after_sites = (0x7398 if edition else 0x7ec6) + 40 * 28
        guardian = image[ds + after_sites + 26]
        pointer, = struct.unpack_from("<H", image, ds + (0x1b2a if edition else 0x242e) + 2 * guardian)
        library.extend(padded_string(after_sites + 4, 20))
        library.extend(padded_string(pointer, 16))
        append_extension(result, b"W1LIBTXT", library)
        advice_names = bytearray()
        for table, count, width in ((0x1b2a if edition else 0x242e, 12, 16),
                                    (0x737e if edition else 0x7eac, 9, 20)):
            for i in range(count):
                offset = struct.unpack_from("<H", image, ds + table + 2*i)[0]
                advice_names.extend(padded_string(offset, width))
        append_extension(result, b"W1ADVICE", advice_names)
        # The demo always addresses the defending faction; retail can also name a victorious hero.
        battle_suffixes = bytearray()
        pointers = (0x3267,0x3283,0x329b,0) if edition else (0x3d70,0x3d8c,0x3dbb,0x3da4)
        for ptr in pointers:
            if ptr and image[ds+ptr:ds+ptr+2] != b"%s":
                raise ValueError("Unexpected battle message placeholder")
            battle_suffixes.extend(padded_string(ptr+2,40) if ptr else bytes(40))
        append_extension(result,b"W1BATTXT",battle_suffixes)
        widths = 0x1d62 if edition else 0x2668
        report = image[ds+widths:ds+widths+96] + padded_string(0x608e if edition else 0x6c24, 12)
        append_extension(result, b"W1WINREP", report)
        endings = ((0x2b6e,0x2bb2,0x2bcd,0x2bf1,0x2c16,0x2c34,0x2c5a,0x2c82,0,0,
                    0x2c9e,0x2cbb,0x2cdb,0x2a20,0x2a4e,0) if edition else
                   (0x344c,0x3490,0x34ab,0x34cf,0x34f4,0x3512,0x3538,0x355c,0x357a,0x359c,
                    0x35c1,0x35de,0x35fe,0x32fa,0,0xb6c))
        append_extension(result,b"W1ENDTXT",b"".join(padded_string(ptr,64) if ptr else bytes(64) for ptr in endings))
        inspection = bytearray()
        for ptr in struct.unpack_from("<12H", image, ds + (0x1b52 if edition else 0x2456)):
            inspection.extend(padded_string(ptr, 12))
        # Five far pointers name the two ruin states, healers, sage and library.
        for i in range(5):
            ptr, = struct.unpack_from("<H", image, ds + (0x5d26 if edition else 0x68bc) + 4*i)
            inspection.extend(padded_string(ptr, 16))
        inspection.extend(padded_string(0x5fdd if edition else 0x6b73, 16))
        append_extension(result, b"W1TILTXT", inspection)
        # Near string operands from the eleven original About drawing calls.
        about = ((0x2423, 0x243d, 0x245c, 0x246d, 0x2481, 0x249d, 0x24ba, 0x24d5, 0x24f3, 0x2514, 0x2532)
                 if edition else
                 (0x2d75, 0x2d8f, 0x2dae, 0x2dbf, 0x2dd3, 0x2def, 0x2e0c, 0x2e27, 0x2e45, 0x2e66, 0x2e84))
        append_extension(result, b"W1ABOUT1", b"".join(padded_string(ptr, 48) for ptr in about))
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
