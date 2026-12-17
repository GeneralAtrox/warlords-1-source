"""Shared comparison loop and per-edition spec selection."""
import gc
import random
import re

from .config import ROOT, RESEARCH, EDITION, INSTALL, MSC, rows
from .values import SpecError, parse_prototype
from .gates import Gates

if MSC:
    from .msc.check_function import Checker
    from .msc.check_values import edition_names, ghidra
else:
    from .borland.check_function import Checker
    from .borland import check_editions as editions


def address(entry):
    return f"{entry[0] + 0x1000:04x}:{entry[1]:04x}"


def resolve_entry(spec):
    if MSC:
        if spec.get("entry") and (spec.get("edition") or EDITION == "retail-2.10"):
            return ghidra(spec["entry"])
        name = spec["name"].split("~")[0]
        found = edition_names().get(name, set())
        if not found and EDITION == "demo-1.02" and spec.get("entry"):
            # Unqualified addresses in W1's original spec table refer to retail.
            names = {r["compiled_name"] for r in rows(ROOT / "research/functions.tsv")
                     if r["edition"] == "retail-2.10" and r["entry"].lower() == spec["entry"].lower()}
            found = set().union(*(edition_names().get(n, set()) for n in names if n))
        if len(found) != 1:
            raise SpecError(f"{name} has no unique entry in {EDITION}")
        return ghidra(next(iter(found)))
    from types import SimpleNamespace
    return editions.find_entry(SimpleNamespace(spec=dict(spec, name=spec["name"].partition("~")[0]), edition=EDITION))


def demo_specs(specs):
    """Apply only individually evidenced addresses to inherited W1 specs."""
    research = ROOT / "research"
    mapping = {r["retail"]: r["demo"] for r in rows(research / "demo-spec-addresses.tsv")}
    demo = rows(research / "check-specs-demo.tsv")
    # A different DOS calling convention needs a complete edition-specific
    # spec. Match the exact variant only, leaving all sibling cases intact.
    explicit = {r["name"] for r in demo if r["entry"] and r["prototype"]}
    additions = {}
    for row in demo:
        if row["name"].startswith("+"):
            if not row["globals"] or any(v for k, v in row.items() if k not in ("name", "globals", "notes")):
                raise SpecError("Demo fixture additions accept only globals and notes")
            additions.setdefault(row["name"][1:], []).append(row["globals"])
    segments = [(key, value) for key, value in mapping.items() if re.fullmatch(r"abs:[\da-f]{4}", key)]

    def target(key):
        return mapping.get(f"{family}@{key}") or mapping.get("callee:" + key, mapping.get(key))

    def translate(match):
        key = match[2].lower()
        return match[1] + (target(key) or match[2])

    def fixture(match):
        name, location, generator = match.groups()
        # A synthetic near-pointer table can be self-referential. Keep its
        # payload at the explicit test offsets and seed the relocated root
        # separately. Both are ordinary, independently compared globals.
        root = target(f"root:{name}@{location}")
        if root:
            place, count = root.split("+")
            roots.append(f"{name}_root@{place}=prefix({name},{count})")
            return match[0]
        place = target(location.lower()) or location
        value = target(f"seed:{name}@{location}={generator}") or generator
        return f"{name}@{place}={value}"

    def absolute(match):
        # A saved vector can move within CS. A callee pin must move with
        # its hook, even when the linker combined several code segments.
        seg, off = match[1].lower(), int(match[2], 0)
        place = target(f"abs:{seg}:0x{off:04x}")
        if place:
            return "@" + place
        key = f"{seg}:{off:04x}"
        dest = target(key)
        if dest and key in callees and match.string[match.end():].lower().startswith("=fixed("):
            return f"@abs:{dest[:4]}:0x{dest[5:]}"
        return match[0]

    for original in specs:
        if original["name"] in explicit:
            continue
        spec = original.copy()
        family = spec["name"].partition("~")[0]
        entry = mapping.get(spec["entry"].lower())
        if entry:
            spec.update(entry=entry, edition=EDITION)
        callees = set(re.findall(r"@\s*([\da-f]{4}:[\da-f]{4})\b", spec["originals"].lower()))
        for field in ("inputs", "globals", "setup"):
            callees.update(re.findall(r"code\(([\da-f]{4}:[\da-f]{4})\)", spec[field].lower()))
        roots = []
        spec["globals"] = re.sub(r"(\w+)@(ds:0x[\da-f]+)=([^;]*?)(?=\s*(?:;|$))",
                                 fixture, spec["globals"], flags=re.I)
        if roots:
            spec["globals"] += "; " + "; ".join(roots)
        spec["globals"] = re.sub(r"@abs:([\da-f]{4}):(0x[\da-f]+|\d+)\b",
                                 absolute, spec["globals"], flags=re.I)
        spec["globals"] = re.sub(r"(@)(abs:[\da-f]{4})\b", translate,
                                 spec["globals"], flags=re.I)
        spec["setup"] = re.sub(r"(ignore=|,)(ds:0x[\da-f]+)(?=\+)", translate,
                               spec["setup"], flags=re.I)
        # The same segment can occur inside an array of seeded far pointers.
        for key, value in segments:
            if "@" + key + ":" in original["globals"].lower():
                old, new = [(int(s[4:], 16) - 0x1000).to_bytes(2, "little").hex() for s in (key, value)]
                spec["globals"] = re.sub(rf"fixed\({old}\)", f"fixed({new})", spec["globals"], flags=re.I)
        spec["inputs"] = re.sub(r"\w+=(?:pick|int)\([^)]+\)", lambda m: mapping.get(
            f"{family}@input:{m[0]}", m[0]), spec["inputs"])
        spec["originals"] = re.sub(r"(@\s*)([\da-f]{4}:[\da-f]{4})\b", translate,
                                   spec["originals"], flags=re.I)
        for field in ("inputs", "globals", "setup"):
            spec[field] = re.sub(r"(code\()([\da-f]{4}:[\da-f]{4})\b", translate, spec[field], flags=re.I)
        for extra in additions.get(family, ()):
            spec["globals"] = "; ".join(filter(None, [spec["globals"], extra]))
        # Retail dead blocks cannot waive coverage of a Demo basic block.
        spec["notes"] = spec["notes"].replace("waive=", "retail-only=")
        yield spec
    for spec in demo:
        if spec["name"] and not spec["name"].startswith(("#", "+")):
            yield dict(spec, edition=EDITION)


def groups(names, all_specs):
    """Only combine variants when their DOS addresses and C prototypes agree."""
    tables = [ROOT / "research/check-specs.tsv"]
    if not MSC:
        tables = editions.SPECS[editions.family(EDITION)]
        if all_specs and editions.family(EDITION) == "deluxe":
            tables = editions.DELUXE_SPECS
    specs = [r for path in tables if path.exists() for r in rows(path)
             if r["name"] and not r["name"].startswith("#") and r.get("edition", EDITION) == EDITION]
    by_name = {}
    for spec in (demo_specs(specs) if MSC and EDITION == "demo-1.02" else specs):
        by_name.setdefault(spec["name"].partition("~")[0], []).append(spec)
    for requested in (by_name if all_specs else names):
        name = requested.partition("~")[0]
        prefixes = ["", "w1_"] if MSC else ["", "w2d_", "w2c_"]
        variants = next((by_name[p + name] for p in prefixes if p + name in by_name), None)
        if not variants or ("~" in requested and not any(
                s["name"] in [p + requested for p in prefixes] for s in variants)):
            yield requested, None, "No matching spec"
            continue
        grouped = {}
        for spec in variants:
            try:
                entry = resolve_entry(spec)
                proto = parse_prototype(spec["prototype"])
                key = (entry, proto[0], tuple(proto[2]), proto[1])
                grouped.setdefault(key, []).append(spec)
            except SpecError as e:
                yield spec["name"], None, str(e)
        for key, subset in grouped.items():
            yield subset[0]["name"], key[0], subset


def run(spec, entry, library, symbol, cases, seed, progress):
    if MSC:
        checker = Checker(dict(spec, entry=address(entry)), RESEARCH, library, INSTALL, symbol)
    else:
        qualified = dict(spec, entries=f"{EDITION}={address(entry)} " + spec["entries"])
        checker = Checker(qualified, EDITION, RESEARCH, INSTALL, library, symbol)
    if checker.entry != entry:
        raise SpecError("resolved entry changed")
    checker.drew, checker.sound_cases = False, 0
    gates = checker.gates = Gates(checker, seed, coverage=not symbol)
    rng = random.Random(seed)
    checker.progress = progress
    for k in range(cases):
        checker.case_index = k
        shown, problem = checker.run_case(rng, k if k < 2 else None, k)
        if problem:
            kind = next((s for s in ("waits for input", "stops") if problem.startswith(s + ":")), "differs")
            if symbol and problem.startswith("rebuilt C crashed:"):
                kind = "crash"
            return dict(kind=kind, case=k, reason=problem, inputs=shown, row=spec["name"])
    if not MSC:
        if "draws" in checker.setup and not checker.drew:
            return dict(kind="no drawing seen")
        if checker.sound_cases:
            return dict(kind="needs listening", sound_cases=checker.sound_cases)
    if symbol:
        return dict(kind="survived")
    return dict(kind="matches", heads=gates.heads, missing=sorted(gates.missing),
                waived=sorted(gates.waived))


def suite(job, library, symbol, progress):
    results = []
    for spec in job["specs"]:
        result = run(spec, tuple(job["entry"]), library, symbol, job["cases"], job["seed"], progress)
        results.append(result)
        gc.collect()
        if result["kind"] not in ("matches", "survived"):
            return result
    return dict(kind="survived" if symbol else "matches", results=results)
