"""Content-addressed verdicts for audit_integration consumers."""
from functools import cache
import hashlib
import json
from pathlib import Path
import re
import tempfile
from time import perf_counter

import capstone
import unicorn

from .build import Build, digest
from .config import KIT, EDITION, INSTALL, ROOT, WORK, MSC, local, release
from .gates import aggregate
from .mutate import resolve, generate
from .runner import address
from .values import parse_prototype
from .worker import supervise


@cache
def inputs():
    files = [p for p in KIT.rglob("*") if p.suffix in (".py", ".c", ".h")]
    envs = "check-envs-demo" if EDITION == "demo-1.02" else "check-envs"
    for name in ("functions", "editions", "export-artifacts", envs, "classic-deluxe-matches",
                 "classic-edition-matches"):
        path = ROOT / f"research/{name}.tsv"
        if path.is_file():
            files.append(path)
    analysis = local(release["analysis"])
    original = local(release["original"])
    files.extend([original, *analysis.glob("*.mz.exe")])
    for name in ("flat-analysis.exe", "input.json", "functions.tsv", "calls.tsv"):
        if (analysis / name).exists():
            files.append(analysis / name)
    name_map = ROOT / "src/modern" / ("warlords1" if MSC else "warlords2-classic") / "name-map.tsv"
    files.append(name_map)
    return digest(files)


@cache
def build_for(family):
    return Build(family)


def key_for(job, build, wrapper, live, timeout):
    units = [build.preprocessed(path) for path in dict.fromkeys([wrapper.path, live.path])]
    files = [INSTALL / name.strip() for spec in job["specs"] for field in ("inputs", "globals")
             for name in re.findall(r"\bfile\(([^,]+),", spec[field])]
    material = [inputs(), job, EDITION, str(INSTALL), digest(files), build.revision, units, wrapper.name, live.name,
                unicorn.__version__, capstone.__version__, timeout]
    return hashlib.sha256(json.dumps(material, sort_keys=True).encode()).hexdigest()


def audit_record(key):
    """Read only by recomputed key. A previous success at this address alone is insufficient."""
    path = WORK / "verdicts" / (key + ".json")
    if path.exists():
        data = json.loads(path.read_text(encoding="utf8"))
        if data["key"] == key and data["edition"] == EDITION:
            return data


def store(record):
    out = WORK / "verdicts"
    out.mkdir(exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=out, delete=False, mode="w", encoding="utf8") as f:
        json.dump(record, f, indent=2)
    Path(f.name).replace(out / (record["key"] + ".json"))


def check(entry, specs, args):
    symbol = parse_prototype(specs[0]["prototype"])[0]
    family = "warlords2-classic" if symbol.startswith("w2c_") else release["family"]
    job = dict(entry=entry, specs=specs, cases=args.cases, seed=args.seed)
    record = dict(edition=EDITION, entry=address(entry), symbol=symbol, names=[s["name"] for s in specs],
                  cases=args.cases, seed=args.seed)
    custom = bool(args.library or args.c_symbol)
    build = build_for(family)
    if not custom:
        wrapper, live = resolve(build, symbol, address(entry))
        key = key_for(job, build, wrapper, live, args.timeout)
        live_rel = str(live.path.relative_to(ROOT)).replace("\\", "/")
        record.update(key=key, live_symbol=live.name, live_file=live_rel, cache="miss")
        if not args.refresh and (hit := audit_record(key)):
            return dict(hit, cache="hit")
    library = args.library or build.library
    with tempfile.TemporaryDirectory(dir=WORK) as tmp:
        path = Path(tmp) / "job.json"
        path.write_text(json.dumps(job), encoding="utf8")
        start = perf_counter()
        base, = supervise(path, library, args.c_symbol, args.timeout, args.budget)
        record.update(baseline_seconds=perf_counter() - start)
        if base["kind"] not in ("matches", "survived"):
            return dict(record, verdict="differs" if base["kind"] == "crash" else base["kind"], details=base)
        if base["kind"] == "matches":
            record.update(aggregate(base["results"], entry))
        if custom:
            return dict(record, verdict="ungated")
        start = perf_counter()
        generated, replaced, mutants = generate(wrapper, live)
        if mutants:
            dll = build.batch(Path(tmp), generated, replaced)
            # Finish and release the worker's DLL before leaving the temporary
            # directory, including when a mutant reports an emulator error.
            results = list(supervise(path, dll, [m["symbol"] for m in mutants], args.timeout, args.budget))
            for mutant, outcome in zip(mutants, results, strict=True):
                if outcome["kind"] not in ("differs", "timeout", "crash", "survived"):
                    return dict(record, verdict="error", details=outcome)
                mutant.update(outcome)
        killed = sum(m["kind"] != "survived" for m in mutants)
        notes = "\n".join(s.get("notes") or "" for s in specs)
        for m in mutants:
            if m["kind"] == "survived":
                reason = re.search(r"\bequivalent=" + re.escape(m["symbol"]) + r"[ \t]+([^\n;]+)", notes)
                if reason and reason[1].strip():
                    m["equivalent"] = reason[1].strip()
        weak = any(m["kind"] == "survived" and not m.get("equivalent") for m in mutants)
        record.update(mutants=mutants, killed=killed, mutation_seconds=perf_counter() - start, weak=weak)
        record["verdict"] = ("ungated" if args.cases < 200 else
                             "matched_low_coverage" if not record["coverage_ok"] else
                             "weak_spec" if weak else "matches")
        store(record)
        return record
