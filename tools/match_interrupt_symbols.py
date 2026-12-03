"""Verify the DOS interrupt functions shared by Warlords I and its sequel's tools."""

import argparse
import csv
from hashlib import sha256
from pathlib import Path
import struct

from borland_symbols import original_symbol_records


ROOT = Path(__file__).resolve().parents[1]
MODULE_SIZE = 0x128
# Offset within the module, byte count through RETF, name from all seven TDINFO tables.
FUNCTIONS = (
    (0x000, 0x10, "_setIntr"),
    (0x033, 0x25, "_initKybdInt"),
    (0x058, 0x22, "_rmKybdInt"),
    (0x07B, 0x33, "_initBrkInt"),
    (0x0AE, 0x2F, "_rmBrkInt"),
    (0x0E0, 0x26, "_initErrInt"),
    (0x106, 0x22, "_rmErrInt"),
)
GAMES = {
    "demo-1.02": ("WARDEMO.mz.exe", "1fb6:f9c6"),
    "retail-2.10": ("WARLORDS.mz.exe", "368a:0010"),
}
# Offsets of 16-bit operands. Relative positions within each group must agree.
# CS operands locate the four saved vectors and the three actual handlers.
# DS operands locate the three adjacent installed flags, used by both sides of each pair.
CODE_OFFSETS = (
    0x31,
    0x4A,
    0x4D,
    0x6A,
    0x6F,
    0x92,
    0x95,
    0xA0,
    0xA3,
    0xBF,
    0xC4,
    0xCE,
    0xD3,
    0xF7,
    0xFA,
    0x118,
    0x11D,
)
FLAG_OFFSETS = (0x38, 0x3F, 0x5D, 0x64, 0x80, 0x87, 0xB2, 0xB9, 0xE6, 0xED, 0x10B, 0x112)


def read_table(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def word(image, offset):
    return struct.unpack_from("<H", image, offset)[0]


def normalized_module(image, start):
    module = bytearray(image[start : start + MODULE_SIZE])
    if len(module) != MODULE_SIZE:
        raise ValueError("Incomplete interrupt module")
    for positions in (CODE_OFFSETS, FLAG_OFFSETS):
        base = word(module, positions[0])
        for offset in positions:
            struct.pack_into("<H", module, offset, (word(module, offset) - base) & 0xFFFF)
    return bytes(module)


def game_module(folder):
    file, address = GAMES[folder.name]
    segment, offset = (int(part, 16) for part in address.split(":"))
    image = (folder / file).read_bytes()
    start = 16 * (word(image, 8) + segment - 0x1000) + offset
    return image, start, segment, offset


def game_labels(folder):
    image, start, segment, offset = game_module(folder)
    table = read_table(ROOT / "research/dos-interrupt-symbols.tsv")
    rows = [r for r in table if r["edition"] == folder.name]
    if len(rows) != len(FUNCTIONS):
        raise ValueError("Incomplete interrupt function list")
    module_hash = sha256(normalized_module(image, start)).hexdigest()
    labels = {}
    for row, (position, size, name) in zip(rows, FUNCTIONS):
        entry = f"{segment:04x}:{offset + position:04x}"
        body = image[start + position : start + position + size]
        if (
            row["entry"] != entry
            or row["symbol"] != name
            or int(row["file_offset"], 16) != start + position
            or int(row["bytes"]) != size
            or row["sha256"] != sha256(body).hexdigest()
            or body[-1] != 0xCB
            or row["normalized_module_sha256"] != module_hash
        ):
            raise ValueError(f"Interrupt routine differs at {folder.name} {entry}")
        labels[entry] = (
            name,
            "Shared library symbol from seven Warlords II TDINFO tables; "
            "whole interrupt module verified (dos-interrupt-symbols.tsv)",
        )
    return labels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    root = parser.parse_args().research
    programs = read_table(ROOT / "research/dos-interrupt-donors.tsv")
    if len({row["program"] for row in programs}) != 7 or len(programs) != 7:
        raise ValueError("Expected seven independent original executable files")
    modules = set()
    for row in programs:
        image = (root / "Warlords 2/references/local-builds" / row["program"]).read_bytes()
        if sha256(image).hexdigest() != row["exe_sha256"]:
            raise ValueError(f"Unexpected donor {row['program']}")
        names = original_symbol_records(image)
        start = int(row["file_offset"], 16)
        module = image[start : start + MODULE_SIZE]
        if sha256(module).hexdigest() != row["module_sha256"] or image.count(module[:16]) != 1:
            raise ValueError("Donor module hash or unique entry differs")
        for offset, _, name in FUNCTIONS:
            if names.get(start + offset) != {name}:
                raise ValueError(f"Embedded compiler name differs for {name}")
        modules.add(normalized_module(image, start))
    for version in GAMES:
        folder = root / "Warlords 1/decompilation" / version
        game_labels(folder)
        image, start, _, _ = game_module(folder)
        if (
            image.count(image[start : start + 16]) != 1
            or normalized_module(image, start) not in modules
        ):
            raise ValueError(f"Interrupt module differs in {version}")
    if len(modules) != 1:
        raise ValueError("Donors have different instructions or relative data references")
    print(
        "Seven names at 14 Warlords I entries verified against seven Warlords II companion programs."
    )


if __name__ == "__main__":
    main()
