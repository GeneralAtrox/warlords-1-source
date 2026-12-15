"""Stream results from a disposable child. Only timeouts or faults inside the C call kill a mutant."""
import json
import os
from queue import Queue, Empty
import subprocess
import sys
import threading
import time

from .config import ROOT, EDITION, COLLECTION, INSTALL, KIT


def worker(path, library, symbols):
    from .runner import suite
    job = json.loads(path.read_text(encoding="utf8"))

    def send(**message):
        print(json.dumps(message), flush=True)

    def progress(case):
        send(event="native" if case is not None else "returned", case=case)

    for symbol in symbols or [None]:
        try:
            result = suite(job, library, symbol, progress if symbol else None)
        except Exception as e:
            result = dict(kind="error", reason=f"{type(e).__name__}: {e}")
        send(event="result", result=result)


def receive(stream, queue):
    for line in stream:
        queue.put(line)
    queue.put(None)


def stop(proc):
    if proc.poll() is None:
        if os.name == "nt":
            subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True, timeout=15)
        else:
            proc.kill()
    proc.wait(timeout=10)


def supervise(path, library, symbols, timeout, budget):
    """Restart with the remaining symbols after a crash. Setup failures never count as kills."""
    pending = list(symbols) or [None]
    deadline = time.monotonic() + budget
    while pending:
        command = [sys.executable, "-I", str(KIT), "--repo", str(ROOT), "--edition", EDITION,
                   "--research", str(COLLECTION), "--install", str(INSTALL),
                   "--worker", str(path), "--library", str(library), "--budget", str(budget)]
        for symbol in pending:
            if symbol:
                command.extend(["--c-symbol", symbol])
        proc = subprocess.Popen(command, stdout=subprocess.PIPE, text=True)
        q = Queue()
        threading.Thread(target=receive, args=(proc.stdout, q), daemon=True).start()
        native = None
        last_case = None
        try:
            while pending:
                left = deadline - time.monotonic()
                if left <= 0:
                    raise TimeoutError("worker budget exhausted")
                try:
                    line = q.get(timeout=min(left, timeout) if native is not None else left)
                except Empty:
                    if native is None or left < timeout:
                        raise TimeoutError("worker budget exhausted")
                    stop(proc)
                    pending.pop(0)
                    yield dict(kind="timeout", case=native)
                    break
                if line is None:
                    code = proc.wait(timeout=10)
                    if last_case is None or not code:
                        raise RuntimeError(f"worker ended outside a mutant call ({code})")
                    pending.pop(0)
                    yield dict(kind="crash", case=last_case, code=code)
                    break
                msg = json.loads(line)
                if msg["event"] == "watchdog":
                    outcome = msg["result"]
                    code = proc.wait(timeout=10)
                    if outcome["kind"] == "differs":
                        if code != 1 or (pending[0] and native is None):
                            raise RuntimeError("unexpected watchdog difference outside a native call")
                        if native is not None:
                            outcome["case"] = native
                    pending.pop(0)
                    yield outcome
                    break
                native = msg.get("case")
                if native is not None:
                    last_case = native
                if msg["event"] == "result":
                    last_case = None
                    pending.pop(0)
                    yield msg["result"]
            if not pending:
                proc.wait(timeout=10)
        finally:
            stop(proc)
            proc.stdout.close()
