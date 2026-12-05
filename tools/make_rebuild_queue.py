"""Write research/rebuild-queue.tsv: every retail 2.10 function with no compiled_name yet, classified and ordered.

Run: py -3.12 -I tools/make_rebuild_queue.py [--research DIR] [--notes FILE.jsonl]

--research is the Ghidra export folder (calls.tsv and functions/*.c; default .work/checker/research when it has
functions/, else the research root's decompilation/retail-2.10). --notes is optional: one JSON object per line
with id (SSSS:OOOO), proposed_name, category, plan, leaf, globals, purpose (the GPT notes sweep, default
.work/sweep/notes/notes.jsonl when present). Without notes those columns stay blank.

status   open: rebuild it. skip runtime: Microsoft C run-time (segment 39e5), replaced natively.
         skip driver: its own body uses a DOS/BIOS interrupt (not the x87 emulator's 34h-3Dh) or port I/O.
ready    yes when tools/check_function.py can run it: the original's whole call tree (as original code) has no
         interrupt but the x87's, no port I/O and no unresolved (indirect) call outside the run-time.
         blocked_by names what stops it.
         RUNNABLE lists callees whose interrupt sits on a branch the checker never takes.
leaf     yes when ready and every callee already has C (compiled_name) or is run-time: no W1C_CALL needed.
unbuilt_callees  callees without C; the rebuilt C reaches them with W1C_CALL (blocks/block_hooks.h).
possibly_in_c    modern C functions whose names share most words with the proposed or evidence name: check
                 them before writing new code; if one covers it, a block-form wrapper may be all that is needed.
Order: open ready leaves, open ready rows by unbuilt callees, open blocked rows, then skipped rows; each by size.
"""
import argparse
import csv
import json
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESEARCH = Path(r"C:\Projects\Warlords 3 Darklords Rising Source\ResearchFiles\Warlords 1\decompilation\retail-2.10")
EDITION, RUNTIME_SEG = "retail-2.10", "39e5"
RUNNABLE = {"39e5:0264": "stack check: INT 21h only on overflow"}
STOP = {"w1", "the", "of", "to", "a", "an", "and", "or", "for", "in", "on", "fun"}
COLUMNS = ["rank", "entry", "label", "proposed_name", "bytes", "status", "ready", "leaf", "unbuilt_callees",
           "blocked_by", "callers", "category", "plan", "notes_leaf", "globals", "possibly_in_c", "purpose"]


def read_tsv(path):
    with open(path, encoding="utf-8") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def body_facts(folder):
    """entry -> (interrupt numbers outside 34h-3Dh, port I/O) from the Ghidra C."""
    facts = {}
    for path in (folder / "functions").glob("*.c"):
        text = path.read_text(encoding="utf-8", errors="replace")
        swi = {int(n, 16) for n in re.findall(r"swi\(0x([0-9a-f]+)\)", text)}
        facts[path.stem.replace("_", ":")] = (sorted(n for n in swi if not 0x34 <= n <= 0x3D),
                                              bool(re.search(r"\b(?:in|out)\(", text)))
    return facts


def call_graph(folder, entries):
    callees, callers = defaultdict(list), defaultdict(set)
    for row in read_tsv(folder / "calls.tsv"):
        target = row["target"]
        if not target and row["target_function"].startswith("FUN_"):
            target = row["target_function"][4:].replace("_", ":")
        target = target if target in entries else ""
        callees[row["caller"]].append(target)
        if target:
            callers[target].add(row["caller"])
    return callees, callers


def modern_names():
    """Function names defined in the modern C, with their files."""
    found = []
    pattern = re.compile(r"^(?:static\s+)?[A-Za-z_][\w\s\*]*?\b(\w+)\s*\([^;]*$", re.M)
    for path in (ROOT / "src/modern/warlords1").rglob("*.c"):
        if "tests" in path.parts:
            continue
        for name in pattern.findall(path.read_text(encoding="utf-8", errors="replace")):
            if name not in ("if", "while", "for", "switch", "return", "sizeof"):
                found.append((f"{path.relative_to(ROOT / 'src/modern/warlords1').as_posix()}:{name}", name))
    return found


def words(name):
    return {w for w in re.split(r"[_\W]+|(?<=[a-z])(?=[A-Z])", (name or "").lower()) if w and w not in STOP}


def likely_c(names, modern):
    """Up to two modern functions sharing at least two words and most of the shorter name's words."""
    hits = []
    for wanted in filter(None, names):
        a = words(wanted)
        for place, name in modern:
            b = words(name)
            shared = len(a & b)
            if shared >= 2 and (shared / len(a | b) >= 0.5 or shared == min(len(a), len(b))):
                hits.append((-shared / len(a | b), place))
    places = list(dict.fromkeys(p for _, p in sorted(hits)))
    return "; ".join(places[:2])


def blockers(entry, callees, facts, entries):
    """What in entry's original call tree keeps the checker from running it (sorted labels)."""
    out, seen, todo = set(), set(), [entry]
    while todo:
        e = todo.pop()
        if e in seen:
            continue
        seen.add(e)
        swi, ports = facts.get(e, ([], False))
        if e not in RUNNABLE and (swi or ports):
            what = ", ".join([f"INT {n:02x}h" for n in swi] + (["ports"] if ports else []))
            out.add(f"{entries[e]['label']}@{e} ({what})" if e != entry else f"self ({what})")
        if e in RUNNABLE:
            continue
        for c in callees.get(e, []):
            if not c and not e.startswith(RUNTIME_SEG):  # Run-time indirect calls stay in the run-time.
                out.add(f"unresolved call in {entries[e]['label'] if e != entry else 'self'}")
            elif not c:
                continue
            else:
                todo.append(c)
    return sorted(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    local = ROOT / ".work/checker/research"
    parser.add_argument("--research", type=Path, default=local if (local / "functions").exists() else RESEARCH)
    default_notes = ROOT / ".work/sweep/notes/notes.jsonl"
    parser.add_argument("--notes", type=Path, default=default_notes if default_notes.exists() else None)
    parser.add_argument("--out", type=Path, default=ROOT / "research/rebuild-queue.tsv")
    args = parser.parse_args()
    entries = {}
    for row in read_tsv(ROOT / "research/functions.tsv"):
        if row["edition"] == EDITION:
            row["label"] = row["evidence_label"] or row["listing_label"]
            entries[row["entry"]] = row
    notes = {}
    if args.notes:
        for line in args.notes.read_text(encoding="utf-8").splitlines():
            if line.strip():
                note = json.loads(line)
                notes[note["id"]] = note
    facts = body_facts(args.research)
    callees, callers = call_graph(args.research, entries)
    modern = modern_names()
    rows = []
    for entry, row in entries.items():
        if row["compiled_name"]:
            continue
        note = notes.get(entry, {})
        swi, ports = facts.get(entry, ([], False))
        status = ("skip runtime" if entry.startswith(RUNTIME_SEG) else "skip driver" if swi or ports else "open")
        blocked = blockers(entry, callees, facts, entries)
        unbuilt = sorted({c for c in callees.get(entry, []) if c and not entries[c]["compiled_name"]
                          and not c.startswith(RUNTIME_SEG)})
        ready = not blocked and status == "open"
        rows.append({
            "entry": entry, "label": row["label"], "proposed_name": note.get("proposed_name", ""),
            "bytes": row["indexed_bytes"], "status": status, "ready": "yes" if ready else "no",
            "leaf": "yes" if ready and not unbuilt else "no", "unbuilt_callees": len(unbuilt),
            "blocked_by": "; ".join(blocked), "callers": len(callers.get(entry, ())),
            "category": note.get("category", ""), "plan": note.get("plan", ""),
            "notes_leaf": {True: "yes", False: "no"}.get(note.get("leaf"), ""),
            "globals": " ".join(note.get("globals") or []),
            "possibly_in_c": likely_c([note.get("proposed_name"), row["evidence_label"]], modern)
            if status == "open" else "",
            "purpose": " ".join((note.get("purpose") or "").split())})
    def order(r):
        group = (0 if r["leaf"] == "yes" else 1 if r["ready"] == "yes" else 2) if r["status"] == "open" else 3
        return group, r["unbuilt_callees"], int(r["bytes"] or 0), r["entry"]
    rows.sort(key=order)
    with args.out.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write("\t".join(COLUMNS) + "\n")
        for rank, r in enumerate(rows, 1):
            r["rank"] = rank
            stream.write("\t".join(str(r[c]).replace("\t", " ") for c in COLUMNS) + "\n")
    count = lambda **kw: sum(all(r[k] == v for k, v in kw.items()) for r in rows)
    print(f"{len(rows)} rows: {count(status='open')} open ({count(leaf='yes')} ready leaves, "
          f"{count(ready='yes')} ready), {count(status='skip runtime')} runtime, {count(status='skip driver')} "
          f"driver; {sum(bool(r['possibly_in_c']) for r in rows)} possibly already in C; notes for "
          f"{sum(r['entry'] in notes for r in rows)}")


if __name__ == "__main__":
    main()
