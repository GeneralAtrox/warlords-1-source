"""Read original far pointers before and after the 640-by-200 EGA setup."""
import argparse
import csv
from pathlib import Path
import struct

from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT
from compare_terrain_view import addresses


def compare(research, dosbox, edition, rows):
    image = (research / edition / EDITIONS[edition][0]).read_bytes()
    pool, ds = LAYOUT[edition][5], LAYOUT[edition][-1]
    trace = Trace()
    trace.capture("pool", pool, 2)
    for row in rows:
        trace.capture("before " + row["slot"], int(row["slot"], 16), 4)
    configure = addresses(edition == "demo-1.02")[0]
    trace.command(10, *configure, 2, words([1]))
    for row in rows:
        trace.capture(row["slot"], int(row["slot"], 16), 4)
    trace.execute(dosbox, research, edition)

    relocation = int.from_bytes(trace.captures["pool"], "little") - struct.unpack_from("<H", image, ds + pool)[0]
    for row in rows:
        slot = row["slot"]
        before, after = trace.captures["before " + slot], trace.captures[slot]
        segment, offset = (int(v, 16) for v in row["target"].split(":"))
        assert after != before and after == words([offset, segment - 0x1000 + relocation]), (edition, slot)
    print(f"{edition}: verified {len(rows)} installed pointers")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    parser.add_argument("dosbox", type=Path)
    args = parser.parse_args()
    table = Path(__file__).resolve().parents[4] / "research/ega-callbacks.tsv"
    with table.open(encoding="utf-8-sig") as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    for edition in ("demo-1.02", "retail-2.10"):
        compare(args.research, args.dosbox, edition, [r for r in rows if r["edition"] == edition])
