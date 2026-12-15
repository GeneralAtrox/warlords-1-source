"""Write research/rebuild-queue.tsv: every retail 2.10 function with no compiled_name yet, classified and ordered.

Run: py -3.12 -I tools/make_rebuild_queue.py [--research DIR] [--notes FILE.jsonl]

--research is the Ghidra export folder (calls.tsv and functions/*.c; default .work/checker/research when it has
functions/, else the research root's decompilation/retail-2.10). --notes is optional: one JSON object per line
with id (SSSS:OOOO), proposed_name, category, plan, leaf, globals, purpose (the GPT notes sweep, default
.work/sweep/notes/notes.jsonl when present). Without notes those columns stay blank.

status   open: rebuild it. skip runtime: Microsoft C run-time (segment 39e5) and its floating-point emulator
         (segment 3df0, MSEM87), replaced natively. skip artifact: a Ghidra export entry that is not a function
         (research/export-artifacts.tsv: it starts inside an instruction of another function).
         skip driver: its own body uses an interrupt the checker does not model (see models).
ready    yes when tools/check_function.py can run it: everything in the original's whole call tree (as original
         code) is modelled: no interrupt but the x87's and the modelled services, and no indirect call outside
         the run-time except through a far pointer global. blocked_by names what stops it.
models   what the spec must declare (dos_check/msc/check_io.py): port I/O (`ports`), interrupt services (INT 21h.19;
         AH read from the MOV AH/AX before the INT; `INT 21h.?` when the AH is chosen at run time: declare the
         ones the cases reach), DOS memory (`dosmem`: INT 21h 48h-4Ah, dos_check/msc/check_memory.py), DOS files (`files`: INT 21h
         0Eh 19h 3Bh-44h 47h 57h, dos_check/msc/check_files.py; a write to the screen is 40h too), far pointer
         globals to pin (`pin ds:0xb2de`, code()) and far calls through a pointer register (`pin [bx+0x2]`: seed
         the table or struct it reads with code() overlays). Modelled: every port; INT 10h, 16h, 1Ah and 33h
         (register services); INT 21h AH in DOS_SERVICES or not constant. Not: other interrupts, near calls
         through memory and calls through a register. A Ghidra swi() whose INT is not in the function's bytes
         (a jump table decoded past the body) is ignored.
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
import struct
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESEARCH = Path(r"D:\Warlords 3 Darklords Rising Source\ResearchFiles\Warlords 1\decompilation\retail-2.10")
EDITION, RUNTIME_SEG = "retail-2.10", ("39e5", "3df0")  # run-time; MSEM87 x87 emulator
RUNNABLE = {"39e5:0264": "stack check: INT 21h only on overflow"}
STOP = {"w1", "the", "of", "to", "a", "an", "and", "or", "for", "in", "on", "fun"}
DOS_SERVICES = {0x0B, 0x0E, 0x19, 0x25, 0x2A, 0x2C, 0x35, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43,
                0x44, 0x47, 0x48, 0x49, 0x4A, 0x57}
DOS_MEMORY = {0x48, 0x49, 0x4A}
DOS_FILES = {0x0E, 0x19, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x47, 0x57}  # check_files.py
RM = ["bx+si", "bx+di", "bp+si", "bp+di", "si", "di", "bp", "bx"]
BIOS = {0x10, 0x16, 0x1A, 0x33}
COLUMNS = ["rank", "entry", "label", "proposed_name", "bytes", "status", "ready", "leaf", "unbuilt_callees",
           "blocked_by", "models", "callers", "category", "plan", "notes_leaf", "globals", "possibly_in_c", "purpose"]


def read_tsv(path):
    with open(path, encoding="utf-8") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def load_image(folder):
    raw = (folder / "WARLORDS.mz.exe").read_bytes()
    return raw[struct.unpack_from("<H", raw, 8)[0] * 16:]


def linear(entry):
    seg, off = (int(v, 16) for v in entry.split(":"))
    return 16 * (seg - 0x1000) + off


def services(code, number):
    """AH before each INT number in a function's bytes (None when no MOV AH/AX constant precedes it, or MOV DH
    then XCHG DX,AX); an empty set when the bytes hold no such INT."""
    found = set()
    for at in (m.start() for m in re.finditer(re.escape(bytes((0xCD, number))), code)):
        back = code[max(0, at - 16):at]
        ah = None
        for i in range(len(back) - 2, -1, -1):
            if back[i] == 0xB4 or (back[i] == 0xB8 and i + 3 <= len(back)) or (back[i] == 0xB6 and back[-1] == 0x92):
                ah = back[i + 2] if back[i] == 0xB8 else back[i + 1]
                break
        found.add(ah)
    return found


def body_facts(folder, entries, image):
    """entry -> (interrupt services [(number, AH or None)] outside 34h-3Dh, port I/O) from the Ghidra C and bytes."""
    facts = {}
    for path in (folder / "functions").glob("*.c"):
        text, entry = path.read_text(encoding="utf-8", errors="replace"), path.stem.replace("_", ":")
        swi = {int(n, 16) for n in re.findall(r"swi\(0x([0-9a-f]+)\)", text)}
        size = int((entries.get(entry) or {}).get("indexed_bytes") or 0)
        code = image[linear(entry):linear(entry) + size]
        facts[entry] = (sorted({(n, ah) for n in swi if not 0x34 <= n <= 0x3D
                                for ah in services(code, n) or ({None} if not size else set())}, key=str),
                        bool(re.search(r"\b(?:in|out)\(", text)))
    return facts


def modelled(number, ah):
    return number in BIOS or (number == 0x21 and (ah in DOS_SERVICES or ah is None))


def service_text(number, ah):
    if number == 0x21 and ah in DOS_MEMORY:
        return "dosmem"
    if number == 0x21 and ah in DOS_FILES:
        return "files"
    return f"INT {number:02x}h" + (f".{ah:02x}" if ah is not None else ".?")


def table_call(site):
    """`[bx+0x2]` for a far call through memory addressed by registers (FF /3), else None."""
    if len(site) < 4 or site[0] != 0xFF or (site[1] >> 3) & 7 != 3 or site[1] >> 6 == 3:
        return None
    mod, rm = site[1] >> 6, site[1] & 7
    if mod == 0 and rm == 6:
        return None
    disp = 0 if mod == 0 else struct.unpack_from("<b" if mod == 1 else "<h", site, 2)[0]
    return f"[{RM[rm]}{disp:+#x}]" if disp else f"[{RM[rm]}]"


def call_graph(folder, entries, image):
    """callees[e]: targets, or "" for an indirect call; a call far [disp16] (FF 1E) is "ds:0xDISP" instead."""
    callees, callers = defaultdict(list), defaultdict(set)
    for row in read_tsv(folder / "calls.tsv"):
        target = row["target"]
        if not target and row["target_function"].startswith("FUN_"):
            target = row["target_function"][4:].replace("_", ":")
        target = target if target in entries else ""
        site = image[linear(row["callsite"]):linear(row["callsite"]) + 4]
        if not target and site[:1] == b"\xcd":
            continue  # Ghidra lists each INT as an unresolved call; body_facts has the interrupt itself.
        if not target and site[:2] == b"\xff\x1e":
            target = f"ds:0x{struct.unpack_from('<H', site, 2)[0]:04x}"
        elif not target:
            target = table_call(site) or ""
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
    """What in entry's original call tree keeps the checker from running it, and what the spec must model."""
    out, models, seen, todo = set(), set(), set(), [entry]
    while todo:
        e = todo.pop()
        if e in seen:
            continue
        seen.add(e)
        swi, ports = facts.get(e, ([], False))
        if e in RUNNABLE:
            continue
        models.update(["ports"] * ports + [service_text(*s) for s in swi if modelled(*s)])
        what = ", ".join(service_text(*s) for s in swi if not modelled(*s))
        if what:
            out.add(f"{entries[e]['label']}@{e} ({what})" if e != entry else f"self ({what})")
        for c in callees.get(e, []):
            if c.startswith(("ds:", "[")) and not e.startswith(RUNTIME_SEG):
                models.add(f"pin {c}" + (f" in {entries[e]['label']}" if c[0] == "[" and e != entry else ""))
            elif not c and not e.startswith(RUNTIME_SEG):  # Run-time indirect calls stay in the run-time.
                out.add(f"unresolved call in {entries[e]['label'] if e != entry else 'self'}")
            elif c and not c.startswith(("ds:", "[")):
                todo.append(c)
    return sorted(out), sorted(models)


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
    image = load_image(args.research)
    facts = body_facts(args.research, entries, image)
    callees, callers = call_graph(args.research, entries, image)
    modern = modern_names()
    artifacts = {r["entry"] for r in read_tsv(ROOT / "research/export-artifacts.tsv") if r["edition"] == EDITION}
    rows = []
    for entry, row in entries.items():
        if row["compiled_name"]:
            continue
        note = notes.get(entry, {})
        swi, ports = facts.get(entry, ([], False))
        status = ("skip artifact" if entry in artifacts else
                  "skip runtime" if entry.startswith(RUNTIME_SEG) else
                  "skip driver" if any(not modelled(*s) for s in swi) else "open")
        blocked, models = blockers(entry, callees, facts, entries)
        unbuilt = sorted({c for c in callees.get(entry, []) if c in entries and not entries[c]["compiled_name"]
                          and not c.startswith(RUNTIME_SEG)})
        ready = not blocked and status == "open"
        rows.append({
            "entry": entry, "label": row["label"], "proposed_name": note.get("proposed_name", ""),
            "bytes": row["indexed_bytes"], "status": status, "ready": "yes" if ready else "no",
            "leaf": "yes" if ready and not unbuilt else "no", "unbuilt_callees": len(unbuilt),
            "blocked_by": "; ".join(blocked), "models": "; ".join(models), "callers": len(callers.get(entry, ())),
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
          f"{count(ready='yes')} ready, {sum(r['ready'] == 'yes' and bool(r['models']) for r in rows)} of them "
          f"with modelled I/O), {count(status='skip runtime')} runtime, {count(status='skip driver')} "
          f"driver, {count(status='skip artifact')} export artifacts; {sum(bool(r['possibly_in_c']) for r in rows)} possibly already in C; notes for "
          f"{sum(r['entry'] in notes for r in rows)}")


if __name__ == "__main__":
    main()
