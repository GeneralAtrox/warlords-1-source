"""Time limits and supervised runs for tools/check_function.py: no row can hang a batch.

Per case: the original runs under the spec's instruction limit (`limit=N`) and a wall-clock limit (`seconds=S`, default
60, both sides together); the rebuilt C is native code, so a watchdog thread ends the process when the case passes its
time (plus 5 s) or when the C waits for input (check_input.py), after printing the row's verdict. Per run: `--budget S`
(default 840) is the whole run's wall-clock budget; the checker exits by itself when it is spent.

Several rows (`--all` or more than one name) run in a worker process the parent supervises: the worker prints each
row's verdict line as it finishes; when it ends early (a watchdog verdict, or a crash: the row is then `cannot be
checked: checker process ended`), the parent starts a new worker on the rows after it. At the budget the parent kills
its worker's process tree by the PID it recorded (never by name) and names the rows not checked. `--pidfile F` writes
the checker's PID to F, so a wrapper (an ssh job) can kill that tree by PID too.
"""
import os
import queue
import subprocess
import sys
import threading
import time

from check_values import SpecError

CASE_SECONDS, BUDGET, GRACE = 60.0, 840.0, 5.0


class Waits(SpecError):
    """The original waits for input (or runs out of time) in a case: the row cannot be checked."""


def kill_tree(pid):
    """Kill process pid and its children, by PID only."""
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], capture_output=True, timeout=60)
    else:
        try:
            os.killpg(os.getpgid(pid), 9)
        except OSError:
            pass


class Watchdog:
    """Ends the process with a verdict when a case or the whole run passes its time."""

    def __init__(self, budget):
        self.end, self.case_end, self.name, self.verdict = time.monotonic() + budget, None, "", None
        self.budget = budget
        threading.Thread(target=self.watch, daemon=True).start()

    def arm(self, seconds, verdict):
        """verdict() gives (text, exit code) if the case is still running at its end; self.name is the row's."""
        self.verdict, self.case_end = verdict, time.monotonic() + seconds + GRACE

    def disarm(self):
        self.case_end = None

    def watch(self):
        while True:
            time.sleep(0.25)
            now = time.monotonic()
            if now > self.end:
                self.finish(f"cannot be checked: the run's time budget ({self.budget:.0f} s) ran out", 2)
            if self.case_end is not None and now > self.case_end and self.verdict:
                self.finish(*self.verdict())

    def finish(self, text, code):
        """Print the row's verdict and end the process (the rebuilt C may be stuck in native code)."""
        print(f"{self.name} {text}", flush=True)
        os._exit(code)


_WATCH = []


def watch(budget=None):
    """The process's watchdog, started on first use; budget (seconds from now) resets the run's end."""
    if not _WATCH:
        _WATCH.append(Watchdog(budget or BUDGET))
    elif budget:
        _WATCH[0].end, _WATCH[0].budget = time.monotonic() + budget, budget
    return _WATCH[0]


def status_of(line):
    if " matched_low_coverage " in line:
        return 3
    return 1 if " differs" in line else 2 if " cannot be checked" in line else 0


def supervise(names, passthrough, budget, show_matches):
    """Check names in worker processes; print each verdict line (matches only if show_matches); exit status."""
    end, at, status, matched = time.monotonic() + budget, 0, 0, 0
    script = os.path.abspath(sys.argv[0])
    while at < len(names):
        left = end - time.monotonic()
        if left <= 1:
            break
        command = [sys.executable] + (["-I"] if sys.flags.isolated else []) + [
            script, "--worker", "--budget", f"{left:.0f}"] + passthrough + names[at:]
        worker = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        lines = queue.Queue()
        threading.Thread(target=lambda: [lines.put(l) for l in worker.stdout] + [lines.put(None)], daemon=True).start()
        while True:
            try:
                line = lines.get(timeout=max(0.1, end + 10 - time.monotonic()))
            except queue.Empty:
                kill_tree(worker.pid)
                line = None
            if line is None:
                break
            line = line.rstrip("\n")
            if at < len(names) and line.startswith(names[at] + " "):
                at += 1
                code = status_of(line)
                status, matched = max(status, code), matched + (code == 0 and "matches" in line)
                if code or show_matches:
                    print(line, flush=True)
            elif line.strip():
                print(line, flush=True)  # Anything else the worker says (a traceback) is shown as it is.
        try:
            worker.wait(timeout=30)
        except subprocess.TimeoutExpired:
            kill_tree(worker.pid)
        if at < len(names) and time.monotonic() < end - 1 and worker.returncode not in (0, None):
            print(f"{names[at]} cannot be checked: checker process ended (exit code {worker.returncode})", flush=True)
            at, status = at + 1, 2
        elif at < len(names) and worker.returncode == 0:
            break
    if at < len(names):
        status = 2
        print(f"time budget ({budget:.0f} s) spent; not checked: {', '.join(names[at:at + 20])}"
              f"{' ...' if len(names) - at > 20 else ''} ({len(names) - at} rows)", flush=True)
    return status, matched
