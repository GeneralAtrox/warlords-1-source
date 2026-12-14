"""Reproduce the DOS function and caller indexes using the local research collection."""
import argparse
import csv
import hashlib
import io
from pathlib import Path
import re
import struct
import sys

from match_interrupt_symbols import game_labels


ROOT = Path(__file__).resolve().parents[1]
RESEARCH = ROOT / "research"
BASES = {"original-symbol", "runtime-equivalent", "w3-equivalent", "community-label", "descriptive"}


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


def original_calls(folder, index, version):
    # The disassembler can assign a near CALL to a different logical segment.
    # E8 always preserves CS. Reconstruct its destination from the instruction.
    name, digest = {
        "retail-2.10": ("WARLORDS.mz.exe", "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771"),
        "demo-1.02": ("WARDEMO.mz.exe", "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02"),
    }[version]
    image = (folder / name).read_bytes()
    header = struct.unpack_from("<H", image, 8)[0] * 16
    if image[:2] != b"MZ" or hashlib.sha256(image[header:]).hexdigest() != digest:
        raise ValueError(f"Unexpected unpacked load module for {version}")
    callbacks = {int(r["slot"], 16): r for r in read_table(RESEARCH / "ega-callbacks.tsv")
                 if r["edition"] == version}
    for callback in callbacks.values():
        start = header + linear_address(callback["target"]) - 0x10000
        size = int(callback["verified_bytes"])
        if hashlib.sha256(image[start:start+size]).hexdigest() != callback["sha256"]:
            raise ValueError(f"Unexpected {version} {callback['name']} callback instructions")
    counts = dict.fromkeys(callbacks, 0)
    for row in read_table(folder / "calls.tsv"):
        site, target = row["callsite"], row["target"]
        seg, ip = (int(part, 16) for part in site.split(":"))
        at = header + 16 * (seg - 0x1000) + ip
        evidence = "Ghidra call site"
        if image[at] == 0xe8:
            offset = (ip + 3 + struct.unpack_from("<h", image, at + 1)[0]) & 0xffff
            actual = f"{seg:04x}:{offset:04x}"
            if actual in index and actual != target:
                evidence = f"Original DOS near CALL {image[at:at+3].hex(' ')}; exported target {target or 'unresolved'}"
                target = actual
        # FF 1E uses the far pointer in the game's default data segment.
        # The target below applies with the EGA setup installed.
        if image[at:at+2] == b"\xff\x1e":
            slot = struct.unpack_from("<H", image, at+2)[0]
            if slot in callbacks:
                target = callbacks[slot]["target"]
                counts[slot] += 1
                evidence = f"EGA mode indirect far CALL through DS:{slot:04x}; original setup replay"
        caller = row["caller"]
        # The retail export assigned the tail of this EGA dispatcher to a
        # different function. Both original binaries execute this contiguous
        # instruction sequence from the descriptor setup through the far return.
        if version == "retail-2.10" and site in {
                "37bd:07b0", "37bd:07ee", "37bd:082e", "37bd:0868"}:
            start = header + (0x37bd - 0x1000) * 16 + 0x0732
            digest = hashlib.sha256(image[start:start+342]).hexdigest()
            if digest != "dbed5bfbf56140e97b0e2cae7687b4f4c9838a81c5861846587f3eada2c6e9ff":
                raise ValueError("Unexpected retail masked picture dispatcher")
            evidence += f"; original dispatcher replay, exported caller {caller}"
            caller = "37bd:0732"
        yield caller, site, target, evidence
    for slot, row in callbacks.items():
        if counts[slot] != int(row["sites"]):
            raise ValueError(f"Incorrect EGA call site count for {version} DS:{slot:04x}")



def evidence_labels(folder):
    return {r["ghidra_address"]: (r["behavior_label"], r["evidence"])
            for r in read_table(folder.parent / "verified-names.tsv") if r["edition"] == folder.name}


def linear_address(address):
    segment, offset = (int(part, 16) for part in address.split(":"))
    return segment * 16 + offset


def verify_caller_labels(rows, unpacked, header, index, calls):
    labels = {}
    for row in rows:
        entry = row["entry"]
        start = header + linear_address(entry) - 0x10000
        size = int(row["bytes"])
        if (int(index[entry]["body_bytes"]) != size or
                hashlib.sha256(unpacked[start:start+size]).hexdigest() != row["sha256"]):
            raise ValueError(f"Incorrect caller at {row['edition']} {entry}")

        for reference in row["calls"].split():
            site, target = reference.split("=")
            code_segment, ip = (int(part, 16) for part in site.split(":"))
            at = header + (code_segment - 0x1000) * 16 + ip
            opcode = unpacked[at]
            if opcode == 0xe8:
                displacement = struct.unpack_from("<h", unpacked, at + 1)[0]
                actual = f"{code_segment:04x}:{(ip + 3 + displacement) & 0xffff:04x}"
            elif opcode == 0x9a:
                offset, paragraph = struct.unpack_from("<HH", unpacked, at + 1)
                actual = f"{paragraph + 0x1000:04x}:{offset:04x}"
            else:
                raise ValueError(f"Expected a direct DOS CALL at {row['edition']} {site}")
            # A near call can enter the same bytes the export attributes to
            # another logical code segment, as in retail city production.
            if linear_address(target) != linear_address(actual) or calls.get((entry, site)) != target:
                raise ValueError(f"Incorrect caller target at {row['edition']} {site}")

        basis = row["evidence"]
        if row["w3_context"] != "-":
            basis += " " + row["w3_context"]
        labels[entry] = row["name"], basis
    return labels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path, help="Local ResearchFiles directory")
    parser.add_argument("--write", action="store_true", help="Regenerate the repository indexes")
    args = parser.parse_args()
    editions = read_table(RESEARCH / "editions.tsv")
    maps = {}
    rebuilt = read_table(RESEARCH / "rebuilt-names.tsv")
    # Historical compiled names can identify a retail spec variant. Its prototype
    # names the C function; keep the original variant in the generated indexes.
    symbols = {(r["entry"], r["name"]): r["prototype"].partition("(")[0].split()[-1]
               for r in read_table(RESEARCH / "check-specs.tsv") if r["entry"] and r["prototype"]}
    supported_editions = {(r["family"], r["edition"]) for r in editions}
    # Optional columns of rebuilt-names.tsv name a compiled entry that has no upstream evidence.
    described = {}
    for row in rebuilt:
        label, basis = row.get("evidence_label") or "", row.get("naming_evidence") or ""
        if bool(label) != bool(basis) or label.startswith("FUN_") or (basis and basis.partition(":")[0] not in BASES):
            raise ValueError(f"Incomplete naming evidence for {row['name']} in {row['edition']}")
        if label:
            described[row["family"], row["edition"], row["address"].lower()] = label, basis
        if (row["family"], row["edition"]) not in supported_editions:
            raise ValueError(f"Unknown rebuilt edition {row['family']} {row['edition']}")
    for family in {r["family"] for r in editions}:
        source = ROOT / "src/modern" / family
        rows = read_table(source / "name-map.tsv")
        code = "\n".join(f.read_text(encoding="utf-8") for f in source.rglob("*.c")
                         if "tests" not in f.relative_to(source).parts and not f.name.startswith("test_"))
        # seg_155c.c defines the control table getters with a macro.
        getters = set(re.findall(r"^W1_CONTROL_TABLE\(\s*(\w+)\s*,", code, re.MULTILINE))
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
        # Block implementations can have different C names from the historical caller labels.
        for row in rebuilt:
            if row["family"] != family:
                continue
            entry, address = (family, row["edition"]), row["address"].lower()
            name = row["name"]
            symbol = symbols.get((address, name), name) if row["edition"] == "retail-2.10" else name
            if not symbol or (symbol not in getters and
                              not re.search(r"\b" + re.escape(symbol) + r"\s*\([^;{}]*\)\s*\{", code)):
                raise ValueError(f"No implementation of {name}")
            known = maps[entry].get(address)
            if known and known["name"] != name:
                raise ValueError(f"Conflicting names at {entry} {address}: {known['name']} and {name}")
            maps[entry].setdefault(address, row)

    caller_names = [row for path in sorted(RESEARCH.glob("*-caller-names.tsv"))
                    for row in read_table(path)]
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
        labels = evidence_labels(folder)
        labels.update(game_labels(folder))
        speaker_rows = [r for r in read_table(RESEARCH / "speaker-sweeps.tsv") if r["edition"] == version]
        evidence_rows = [(r, "replay_speaker_sweeps.py") for r in speaker_rows]
        evidence_rows.extend((r, "replay_move_alert.py") for r in read_table(RESEARCH / "movement-alert.tsv")
                             if r["edition"] == version)
        evidence_rows.extend((r, "compare_timed_message.py") for r in read_table(RESEARCH / "timed-messages.tsv")
                             if r["edition"] == version)
        if version == "retail-2.10":
            evidence_rows.extend((r, "replay_file_services.py")
                                 for r in read_table(RESEARCH / "retail-file-services.tsv"))
        filename = "WARLORDS.mz.exe" if version == "retail-2.10" else "WARDEMO.mz.exe"
        unpacked = (folder / filename).read_bytes()
        header = 16 * struct.unpack_from("<H", unpacked, 8)[0]
        for row, replay in evidence_rows:
            address = row["entry"]
            segment, ip = (int(x, 16) for x in address.split(":"))
            start = header + (segment - 0x1000) * 16 + ip
            size = int(index[address]["body_bytes"])
            if (size != int(row["bytes"]) or
                    hashlib.sha256(unpacked[start:start+size]).hexdigest() != row["sha256"]):
                raise ValueError(f"Incorrect DOS routine at {version} {address}")
            labels[address] = row["name"], row["evidence"] + f" Verified by {replay}."
        calls = list(original_calls(folder, index, version))
        targets = {(caller, site): target for caller, site, target, _ in calls}
        caller_labels = verify_caller_labels(
            (row for row in caller_names if row["edition"] == version), unpacked, header, index, targets)
        for address in names.keys() & caller_labels.keys():
            if "name_basis" in mapped[address] and names[address] != "w1_" + caller_labels[address][0]:
                raise ValueError(f"Caller and implementation names differ at {version} {address}")
        labels.update(caller_labels)
        # Retail entries nothing above names take their rebuilt-names.tsv evidence, then name-map.tsv's.
        if version == "retail-2.10":
            for address, row in mapped.items():
                if all(labels.get(address, ("", ""))):
                    continue
                if (family, version, address) in described:
                    labels[address] = described[family, version, address]
                elif "name_basis" in row:
                    labels[address] = row["name"].removeprefix("w1_"), f"{row['name_basis']}: {row['evidence']}"
        for address, item in index.items():
            label, basis = labels.get(address, ("", ""))
            inventory.append((family, version, address, item["name"], label, basis,
                              names.get(address, ""), item["body_bytes"]))
        incoming = set()
        for caller, site, callee, evidence in calls:
            caller, callee = caller.lower(), callee.lower()
            graph.append((family, version, caller, site, callee, evidence))
            if caller in names and callee in names:
                ported.append((family, version, names[caller], caller, site, names[callee], callee, evidence))
            elif caller in index and callee in names:
                if "indirect far CALL" not in evidence:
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
