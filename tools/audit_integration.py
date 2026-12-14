"""Write the static retail integration inventory (DECOMPILE_RULES sections 1.2 and 4.2).

Run with Python on the Windows build host. Uses Clang from PATH or Visual Studio
to read the actual preprocessed C, with no linking or game files required.

The lifecycle columns are static candidates. A corresponding check-spec supplies
the comparison side of the join. The four source tables contain no section 5
verdicts, so this inventory alone never certifies a comparison for release.
"""
import collections
import concurrent.futures
import csv
import os
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src/modern/warlords1"
RESEARCH = ROOT / "research"
EDITION = "retail-2.10"
FIELDS = "edition entry compiled_name state live_symbol live_file unresolved_calls".split()
STATES = ("complete", "integrated", "block-proven", "named", "indexed", "skipped")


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
    queue = {r["entry"].lower(): r["status"] for r in table("rebuild-queue")}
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


def main():
    rows = list(inventory(*scan()))
    with (RESEARCH / "integration.tsv").open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)
    counts = collections.Counter(row[3] for row in rows)
    print(f"{EDITION} static candidates (spec presence only, section 5 verdicts unaudited)")
    print(f"{'State':<16} {'Entries':>7}")
    for state in STATES:
        print(f"{state:<16} {counts[state]:7d}")
    print(f"{'Total':<16} {len(rows):7d}")
    print(f"Open (indexed + named): {counts['indexed'] + counts['named']}")


if __name__ == "__main__":
    main()
