"""Reproduce the DOS function and caller indexes using the local research collection."""
import argparse
import csv
import hashlib
import io
from pathlib import Path
import re
import struct
import sys


ROOT = Path(__file__).resolve().parents[1]
RESEARCH = ROOT / "research"
BASES = {"original-symbol", "runtime-equivalent", "w3-equivalent", "descriptive"}


def read_table(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def render(path, columns, rows, write):
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
    writer.writerow(columns.split())
    writer.writerows(sorted(rows))
    data = stream.getvalue()
    if write:
        path.write_bytes(data.encode("utf-8"))
    elif data != path.read_text(encoding="utf-8"):
        raise ValueError(f"{path.name} differs from the original research export")


def normalize_calls(folder, family):
    if family.endswith("deluxe"):
        for r in read_table(folder / "direct-calls.tsv"):
            yield r["caller_entry"], "", r["callee_entry"], "Ghidra target pair"
    elif family == "warlords1":
        for r in read_table(folder / "calls.tsv"):
            yield r["caller"], r["callsite"], r["target"], "Ghidra call site"
    else:
        for r in read_table(folder / "calls.tsv"):
            yield r["caller"], r["call_site"], r["callee"], r["resolution"]


def evidence_labels(folder, family):
    if family.endswith("deluxe"):
        return {r["analysis_address"]: (r["name"], r["evidence"]) for r in read_table(folder / "anchors.tsv")}
    if family == "warlords1":
        return {r["ghidra_address"]: (r["behavior_label"], r["evidence"])
                for r in read_table(folder.parent / "verified-names.tsv") if r["edition"] == folder.name}
    return {r["address"]: (r["name"], r["evidence_type"]) for r in read_table(folder / "verified-names.tsv")}


def deluxe_checksum_calls(image, names, index, mapped):
    # Resolve two DOS near calls directly. Some Ghidra editions record only a pair,
    # and some miss the target entirely because its segmented address has an alias.
    by_name = {name: address for address, name in names.items()}
    worker = by_name["w2d_xorChecksumWords"]
    for name, displacement, length in (("w2d_xHandleCRC32", 0x26, 89), ("w2d_xDataCRC32", 0x3f, 121)):
        caller = by_name[name]
        start = int(index[caller]["input_file_offset"], 16)
        body = image[start:start + length]
        if hashlib.sha256(body).hexdigest() not in mapped[caller]["evidence"] or body[displacement] != 0xe8:
            raise ValueError(f"Unexpected checksum wrapper at {caller}")
        seg, off = caller.split(":")
        site = int(off, 16) + displacement
        target = (site + 3 + struct.unpack_from("<h", body, displacement + 1)[0]) & 0xffff
        if worker != f"{seg}:{target:04x}":
            raise ValueError(f"Incorrect checksum target at {caller}")
        yield caller, f"{seg}:{site:04x}", worker, "Original DOS relative CALL"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path, help="Local ResearchFiles directory")
    parser.add_argument("--write", action="store_true", help="Regenerate the repository indexes")
    args = parser.parse_args()
    editions = read_table(RESEARCH / "editions.tsv")
    maps = {}
    for family in {r["family"] for r in editions}:
        source = ROOT / "src/modern" / family
        rows = read_table(source / "name-map.tsv")
        code = "\n".join(f.read_text(encoding="utf-8") for f in source.rglob("*.c")
                         if "tests" not in f.relative_to(source).parts and not f.name.startswith("test_"))
        supported = {e["edition"] for e in editions if e["family"] == family}
        for row in rows:
            if row["edition"] not in supported or row["name_basis"] not in BASES or not all(row.values()):
                raise ValueError(f"Incomplete evidence for {row['name']} in {row['edition']}")
            if not re.search(r"\b" + re.escape(row["name"]) + r"\s*\([^;{}]*\)\s*\{", code):
                raise ValueError(f"No implementation of {row['name']}")
            entry = (family, row["edition"])
            address = row["address"].lower()
            if address in maps.setdefault(entry, {}) or not re.fullmatch("[0-9a-f]{4}:[0-9a-f]{4}", address):
                raise ValueError(f"Invalid or duplicate entry {entry} {address}")
            maps[entry][address] = row

    inventory, graph, ported, callers, coverage = [], [], [], [], []
    for edition in editions:
        family, version = edition["family"], edition["edition"]
        folder = args.research / edition["analysis"]
        image = (args.research / edition["original"]).read_bytes()
        if hashlib.sha256(image).hexdigest() != edition["sha256"]:
            raise ValueError(f"Unexpected binary for {family} {version}")
        entries = read_table(folder / "functions.tsv")
        index = {(r.get("address") or r["ghidra_entry"]).lower(): r for r in entries}
        if len(index) != len(entries):
            raise ValueError(f"Duplicate entry address in {folder}")
        mapped = maps[family, version]
        names = {address: m["name"] for address, m in mapped.items()}
        if set(names) - set(index):
            raise ValueError(f"Unknown entry addresses in {folder}: {set(names) - set(index)}")
        labels = evidence_labels(folder, family)
        for address, item in index.items():
            label, basis = labels.get(address, ("", ""))
            inventory.append((family, version, address, item["name"], label, basis,
                              names.get(address, ""), item["body_bytes"]))
        calls = list(normalize_calls(folder, family))
        if family.endswith("deluxe"):
            repaired = list(deluxe_checksum_calls(image, names, index, mapped))
            pairs = {(a, b) for a, _, b, _ in repaired}
            calls = [c for c in calls if (c[0], c[2]) not in pairs] + repaired
        incoming = set()
        for caller, site, callee, evidence in calls:
            caller, callee = caller.lower(), callee.lower()
            graph.append((family, version, caller, site, callee, evidence))
            if caller in names and callee in names:
                ported.append((family, version, names[caller], caller, site, names[callee], callee, evidence))
            elif caller in index and callee in names:
                incoming.add(caller)
                callers.append((family, version, caller, index[caller]["name"], site, callee, names[callee], evidence))
        coverage.append((family, version, len(index), len(names), len(index) - len(names), len(incoming)))

    render(RESEARCH / "functions.tsv", "family edition entry listing_label evidence_label naming_evidence compiled_name indexed_bytes", inventory, args.write)
    render(RESEARCH / "calls.tsv", "family edition caller_entry site callee_entry evidence", graph, args.write)
    render(RESEARCH / "call-map.tsv", "family edition caller caller_entry site callee callee_entry evidence", ported, args.write)
    render(RESEARCH / "callers.tsv", "family edition unported_entry listing_label site callee_entry compiled_callee evidence", callers, args.write)
    render(RESEARCH / "coverage.tsv", "family edition indexed compiled remaining direct_callers_remaining", coverage, args.write)
    print(f"Checked {len(editions)} executables, {len(inventory)} function entries, {sum(r[3] for r in coverage)} "
          f"compiled entries and {len(graph)} original call records.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as error:
        sys.exit(str(error))
