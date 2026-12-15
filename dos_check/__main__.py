"""Check DOS specs against the current source tree."""
import argparse
import json
from pathlib import Path
import sys
import time

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from dos_check import config


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, default=Path.cwd())
    p.add_argument("--research", type=Path)
    p.add_argument("--install", type=Path)
    p.add_argument("--edition")
    p.add_argument("--cases", type=int, default=200)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--budget", type=float, default=840, help="wall seconds per worker batch")
    p.add_argument("--timeout", type=float, default=10, help="wall seconds per native mutant call")
    p.add_argument("--c-symbol", action="append", default=[])
    p.add_argument("--library", type=Path)
    p.add_argument("--worker", type=Path, help=argparse.SUPPRESS)
    p.add_argument("--refresh", action="store_true", help="ignore existing verdicts")
    p.add_argument("--json", action="store_true", help="one JSON record per result")
    p.add_argument("--all", action="store_true")
    p.add_argument("names", nargs="*")
    args = p.parse_args()
    if min(args.cases, args.budget, args.timeout) <= 0:
        p.error("cases and time limits must be positive")
    if sys.flags.optimize:
        p.error("the DOS loaders require assertions")
    config.configure(args.repo, args.edition, args.research, args.install)
    if args.worker:
        from dos_check.worker import worker
        if config.MSC:
            from dos_check.msc import check_limits
            check_limits.watch(args.budget)
        worker(args.worker, args.library, args.c_symbol)
        return 0
    if bool(args.names) == args.all or len(args.c_symbol) > 1:
        p.error("supply names or --all, and at most one --c-symbol override")
    from dos_check.runner import groups
    from dos_check.verdict import check
    status = 0
    for name, entry, specs in groups(args.names, args.all):
        start = time.perf_counter()
        try:
            if entry is None:
                raise ValueError(specs)
            record = check(entry, specs, args)
        except Exception as e:
            record = dict(verdict="error", details=f"{type(e).__name__}: {e}")
        elapsed = time.perf_counter() - start
        result = record["verdict"]
        if args.json:
            print(json.dumps(dict(record, seconds=elapsed, name=name)), flush=True)
        else:
            stats = f"{args.cases} cases"
            if "blocks" in record:
                stats += f", blocks {record['hit']}/{record['blocks']}"
                if record["missing"]:
                    stats += ", unhit=" + ",".join(record["missing"])
            if "mutants" in record:
                stats += f", killed {record['killed']}/{len(record['mutants'])}"
                survivors = [m["symbol"] for m in record["mutants"] if m["kind"] == "survived"]
                if survivors:
                    stats += ", survived=" + ",".join(survivors)
            print(f"{name} {config.EDITION} {result} ({stats}) {record.get('cache', '')} "
                  f"{elapsed:.3f}s {record.get('details', '')}", flush=True)
        if result != "matches":
            status = max(status, {"differs": 1, "error": 2}.get(result, 3))
    return status


if __name__ == "__main__":
    sys.exit(main())
