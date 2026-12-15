"""Audit reachability and current dos_check evidence (DECOMPILE_RULES sections 4 and 5).

Run with Python on the Windows build host. Uses Clang from PATH or Visual Studio
to read preprocessed C. The candidate column preserves the static inventory.
Only a current proof of the same callable can promote a candidate to its state.
The audit does not run comparisons or establish /W4 compliance.
"""
import argparse
import collections
import concurrent.futures
import csv
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src/modern/warlords1"
RESEARCH = ROOT / "research"
EDITION = "retail-2.10"
FIELDS = "edition entry compiled_name state live_symbol live_file unresolved_calls verdict candidate".split()
STATES = ("complete", "integrated", "block-proven", "weak_spec", "matched_low_coverage",
          "ungated", "named", "indexed", "skipped")


def live_sources():
    """Select the Windows arm of this project's literal CMake source lists."""
    cmake = (SOURCE / "CMakeLists.txt").read_text(encoding="utf-8")
    active = [True]
    files = set()
    for cmd, args in re.findall(r"(\w+)\s*\(([^()]*)\)", re.sub(r"#.*", "", cmake)):
        words = args.replace('"', '').split()
        if cmd == "if":
            active.append(active[-1] and words[0] in ("WIN32", "MSVC"))
        elif cmd == "else":
            active[-1] = active[-2] and not active[-1]
        elif cmd == "endif":
            active.pop()
        elif active[-1] and cmd in ("add_library", "add_executable", "target_sources"):
            if words[0] not in ("warlords1_core", "warlords", "play-warlords"):
                continue
            for name in words[1:]:
                if name.endswith(".c") and not {"tests", "blocks"}.intersection(Path(name).parts):
                    files.add(SOURCE / name)
    return sorted(files)


def compiler():
    if exe := shutil.which("clang"):
        return exe
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    result = subprocess.run([where, "-latest", "-products", "*", "-find", "VC/Tools/Llvm/x64/bin/clang.exe"],
                            text=True, capture_output=True, check=True, timeout=30)
    if not result.stdout.strip():
        raise RuntimeError("Clang missing from PATH and Visual Studio")
    return result.stdout.splitlines()[0]


def ir(clang, path):
    """Emit unoptimized LLVM text to a pipe. Keep callback initializers and static linkage."""
    args = [clang, "-std=c99", "-O0", "-S", "-emit-llvm", "-o", "-", "-D_CRT_SECURE_NO_WARNINGS"]
    args += [f"-I{SOURCE / d}" for d in ("", "graphics", "computer")]
    if path.parent.name == "blocks":
        # Like the MSVC DLL build, accept old shims with missing prototypes for graph extraction.
        args += ["-DW1C_COMPARE", "-Wno-error=implicit-function-declaration", f"-I{SOURCE / 'blocks'}"]
    result = subprocess.run([*args, path], capture_output=True, timeout=90)
    if result.returncode:
        raise RuntimeError(f"{path}: {result.stderr.decode(errors='replace')}")
    return result.stdout.decode().replace("\r\n", "\n")


FUNCTION = re.compile(r"^define ([^@\n]*)@([\w.$]+)\(.*?\n\}", re.M | re.S)
GLOBAL = re.compile(r"^@([\w.$]+) = (.+)$", re.M)
SYMBOL = re.compile(r"@([\w.$]+)")
CALL = re.compile(r"\bcall [^@\n]*?@([\w.$]+)\(")


def live_graph(units):
    """A referenced function address or dispatch table is a possible call edge.
    Scope internal names to their translation unit, including file-local tables.
    """
    graph, locations = {}, {}
    for path, code in units:
        functions = list(FUNCTION.finditer(code))
        tables = GLOBAL.findall(code)
        local = {m[2] for m in functions if "internal " in m[1]}
        local.update(name for name, rhs in tables if rhs.startswith(("internal ", "private ")))

        def key(name):
            return (path, name) if name in local else (None, name)

        for name, rhs in tables:
            if not rhs.startswith("external "):
                graph[key(name)] = {key(s) for s in SYMBOL.findall(rhs)}
        for m in functions:
            if "linkonce_odr " in m[1]:  # MSVC header inline definitions
                continue
            node = key(m[2])
            locations[node] = path
            graph[node] = {key(s) for s in SYMBOL.findall(m[0].partition("\n")[2])}
    pending = [n for n in locations if n[1] in ("main", "WinMain")]
    if not pending:
        raise ValueError("no main or WinMain in Windows targets")
    reached = set()
    while pending:
        node = pending.pop()
        if node not in reached:
            reached.add(node)
            pending.extend(graph.get(node, ()))
    public = {name: path for (scope, name), path in locations.items()
              if scope is None and (scope, name) in reached}
    # The function index can also name a static routine. Never guess between
    # same-named local definitions, or link a separate DLL shim to a static.
    counts = collections.Counter(name for scope, name in locations)
    local = {name: path for (scope, name), path in locations.items()
             if scope and counts[name] == 1 and (scope, name) in reached}
    return public, local


def wrapper_targets(code, public):
    """Find direct calls, excluding hooks, indirect calls and copied logic.

    Legacy w1b_ adapters marshal DOS records, sometimes with loops and
    conditionals. Require a call to the corresponding operation. Other
    entry points must be straight-through forwarders.
    """
    for m in FUNCTION.finditer(code):
        if "internal " in m[1] or "linkonce_odr " in m[1]:
            continue
        calls = CALL.findall(m[0])
        targets = [s for s in calls if s in public]
        if not targets:
            continue
        operation = re.sub(r"_(l2[a-z]|pref)$", "", m[2].removeprefix("w1b_"))
        delegated = [t for t in targets if t.removeprefix("w1_") == operation]
        if m[2].startswith("w1b_") and len(delegated) == 1:
            yield m[2], delegated
        elif m[2] == "w1b_write_saved_game" and targets == ["w1_write_saved_game_to"]:
            # The playable FILE adapter and the DOS shim share this record writer.
            yield m[2], targets
        elif m[2] == "w1b_cycle_vector_dialog_city" and targets == ["w1_apply_review_control"]:
            # legacy_l2d_vector.c translates direction to PREV/NEXT. The
            # playable controller chooses the city. The shim logs redraws.
            yield m[2], targets
        elif calls == targets and len(targets) == 1 and not re.search(
                r"\b(br|switch|select|icmp|fcmp|add|sub|mul|and|xor|or)\b", m[0]):
            yield m[2], targets


def scan():
    clang = compiler()
    live, blocks = live_sources(), sorted((SOURCE / "blocks").glob("*.c"))
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        def units(paths):
            return zip(paths, pool.map(lambda path: ir(clang, path), paths))
        public, local = live_graph(units(live))
        wrappers = {}
        for _, code in units(blocks):
            wrappers.update(wrapper_targets(code, public))
    return public | local, wrappers


def table(name):
    with (RESEARCH / (name + ".tsv")).open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row.get("edition", EDITION) == EDITION:
                yield row


def comparisons(functions):
    """Resolve defaults only when unique. An explicit entry wins even for a shared name.
    Use the callable in the prototype for variants such as NAME~missing.
    """
    names, specs = collections.defaultdict(set), collections.defaultdict(set)
    if EDITION == "demo-1.02":
        from dos_check.runner import address, groups
        from dos_check.values import parse_prototype
        for _, entry, group in groups([], True):
            if entry is not None:
                specs[address(entry)].add(parse_prototype(group[0]["prototype"])[0])
        return specs
    for entry, row in functions.items():
        for field in ("compiled_name", "listing_label", "evidence_label"):
            if row[field]:
                names[row[field]].add(entry)
    for row in table("check-specs"):
        name = row["name"]
        if name.startswith("#"):
            continue
        entry = row["entry"].lower()
        if not entry:
            if len(names[name]) != 1:
                raise ValueError(f"{name}: no unique retail entry")
            entry, = names[name]
        symbol = re.search(r"(\w+)\s*\(", row["prototype"])[1]
        specs[entry].add(symbol)
    return specs


def checked_target(name, symbols, reachable, wrappers):
    """Require a path from the actual comparison to live code at this DOS entry."""
    if name in reachable and name in symbols:
        return name
    targets = {target for symbol in symbols for target in wrappers.get(symbol, ())}
    if name in targets:
        return name
    if len(targets) == 1:
        return next(iter(targets))
    return ""


def inventory(reachable, wrappers):
    functions = {r["entry"].lower(): r for r in table("functions")}
    specs = comparisons(functions)
    queue = {r["entry"].lower(): r["status"] for r in table(
        "demo-remaining" if EDITION == "demo-1.02" else "rebuild-queue")}
    unresolved = collections.Counter(r["caller_entry"].lower() for r in table("calls")
                                     if r["callee_entry"].lower() not in functions)
    for entry, row in functions.items():
        compiled = row["compiled_name"]
        name = compiled.partition("~")[0]
        named = row["evidence_label"] and row["naming_evidence"]
        target = checked_target(name, specs[entry], reachable, wrappers)
        if queue.get(entry) in ("skip runtime", "skip driver", "skip artifact"):
            state = "skipped"
        elif not named:
            state = "indexed"
        elif not compiled or not specs[entry]:
            state = "named"
        elif not target:
            state = "block-proven"
        else:
            state = "integrated" if unresolved[entry] else "complete"
        # Record reachability even where naming or a comparison is still missing.
        if not target and name in reachable:
            target = name
        filename = reachable[target].relative_to(ROOT).as_posix() if target else ""
        yield EDITION, row["entry"], compiled, state, target, filename, unresolved[entry]


def valid_gates(record, plan, specs):
    """Require all planned faults and a reason for every surviving fault."""
    blocks, hit = record.get("blocks"), record.get("hit")
    missed, waived = record.get("missing"), record.get("waived")
    if not (isinstance(blocks, int) and isinstance(hit, int) and 0 < hit <= blocks
            and isinstance(missed, list) and isinstance(waived, list)
            and hit + len(missed) + len(waived) == blocks):
        return False
    if len(missed) * 10 > blocks and not (blocks >= 3 and len(missed) == 1):
        return False
    notes = "\n".join(s.get("notes") or "" for s in specs)
    outcomes = record.get("mutants")
    if not isinstance(outcomes, list) or len(outcomes) != len(plan):
        return False
    for expected, result in zip(plan, outcomes):
        if not isinstance(result, dict) or any(result.get(k) != v for k, v in expected.items()):
            return False
        if result.get("kind") == "survived":
            reason = re.search(r"\bequivalent=" + re.escape(expected["symbol"]) + r"[ \t]+([^\n;]+)", notes)
            if not reason or not reason[1].strip() or reason[1].strip() != result.get("equivalent"):
                return False
        elif result.get("kind") not in ("differs", "crash", "timeout"):
            return False
    return (record.get("coverage_ok") is True and record.get("weak") is False
            and record.get("killed") == sum(m["kind"] != "survived" for m in outcomes))


def proofs():
    """Index by spec group, never by DOS entry alone. Recompute the kit's content key."""
    from dos_check import config
    from dos_check.mutate import generate, resolve
    from dos_check.runner import address, groups
    from dos_check.values import parse_prototype, SpecError
    from dos_check.verdict import audit_record, build_for, key_for

    found = collections.defaultdict(list)
    cached = collections.defaultdict(list)
    passed = set()
    for path in (config.WORK / "verdicts").glob("*.json"):
        try:
            data = json.loads(path.read_text(encoding="utf8"))
            if (data["edition"] == EDITION and data["key"] == path.stem
                    and type(data["cases"]) is int and data["cases"] >= 200 and type(data["seed"]) is int):
                cached[data["entry"], data["symbol"], tuple(data["names"])].append(data)
        except (KeyError, TypeError, ValueError):
            continue
    if not cached:
        return found, passed
    build = build_for("warlords1")
    for _, entry, specs in groups([], True):
        if entry is None:
            continue
        at = address(entry)
        symbol = parse_prototype(specs[0]["prototype"])[0]
        records = cached.get((at, symbol, tuple(s["name"] for s in specs)))
        if not records:
            continue
        try:
            wrapper, live = resolve(build, symbol, at)
        except SpecError:
            continue
        for record in records:
            if (record.get("live_symbol") != live.name or
                    record.get("live_file") != live.path.relative_to(ROOT).as_posix()):
                continue
            job = dict(entry=entry, specs=specs, cases=record["cases"], seed=record["seed"])
            # The kit hashes the timeout but omits it from the record. argparse
            # uses int 10 by default and float 10.0 for an explicit --timeout 10.
            if not any(key_for(job, build, wrapper, live, t) == record["key"] for t in (10, 10.0, 60.0)):
                continue
            if audit_record(record["key"]) != record:
                continue
            verdict = record.get("verdict")
            if verdict == "matches":
                if not valid_gates(record, generate(wrapper, live)[2], specs):
                    continue
                passed.add((at, symbol, tuple(record["names"])))
            elif verdict not in ("weak_spec", "matched_low_coverage"):
                continue
            found[at].append((symbol, live.name, verdict))
    return found, passed


def audited(reachable, wrappers, records):
    for edition, entry, compiled, candidate, target, path, unresolved in inventory(reachable, wrappers):
        state, verdict = candidate, ""
        # Demo has live symbols without naming evidence, and two RETF matches
        # outside the compiled inventory. Show gates without promoting either.
        evidence_only = EDITION == "demo-1.02" and candidate in ("indexed", "named")
        if candidate in ("complete", "integrated", "block-proven") or evidence_only:
            # A different shim at the same address cannot certify a reachable function.
            results = {v for symbol, live, v in records.get(entry.lower(), ())
                       if evidence_only or candidate == "block-proven" or
                       (live == target and (symbol == target or target in wrappers.get(symbol, ())))}
            verdict = next((v for v in ("matches", "weak_spec", "matched_low_coverage")
                            if v in results), "" if evidence_only else "ungated")
            if verdict != "matches" and not evidence_only:
                state = verdict
        yield edition, entry, compiled, state, target, path, unresolved, verdict, candidate


def main():
    global EDITION
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--edition", choices=("retail-2.10", "demo-1.02"), default=EDITION)
    parser.add_argument("--research", type=Path)
    parser.add_argument("--install", type=Path)
    args = parser.parse_args()
    EDITION = args.edition
    sys.path.insert(0, str(ROOT / "tools/dos_check"))
    from dos_check import config
    config.configure(ROOT, EDITION, args.research, args.install)
    records, passed = proofs()
    rows = list(audited(*scan(), records))
    output = "integration-demo.tsv" if EDITION == "demo-1.02" else "integration.tsv"
    with (RESEARCH / output).open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)
    counts = collections.Counter(row[3] for row in rows)
    print(f"{EDITION} integration with cached gates 5(a), 5(b), 5(c)")
    print(f"{'State':<22} {'Entries':>7}")
    for state in STATES:
        print(f"{state:<22} {counts[state]:7d}")
    print(f"{'Total':<22} {len(rows):7d}")
    print(f"Open (indexed + named): {counts['indexed'] + counts['named']}")
    if EDITION == "demo-1.02":
        print(f"Passing gates: {len(passed)} spec groups, {len({p[0] for p in passed})} DOS entries")


if __name__ == "__main__":
    python = ROOT / ".work/checker/venv/Scripts/python.exe"
    if python.exists() and Path(sys.executable) != python:
        sys.exit(subprocess.run([python, "-I", __file__, *sys.argv[1:]], timeout=600).returncode)
    main()
