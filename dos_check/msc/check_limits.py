"""Case watchdog for MSC input loops."""
import json
import os
import threading
import time

from .check_values import SpecError

CASE_SECONDS, BUDGET, GRACE = 60.0, 840.0, 5.0


class Waits(SpecError):
    """The original waits for input (or runs out of time) in a case: the row cannot be checked."""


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
        # The worker cannot unwind a native call. Report a terminal event so
        # the supervisor can resume the remaining mutants in a fresh process.
        result = dict(kind="differs" if code == 1 else "error", reason=text)
        print(json.dumps(dict(event="watchdog", result=result)), flush=True)
        os._exit(code)


_WATCH = []


def watch(budget=None):
    """The process's watchdog, started on first use; budget (seconds from now) resets the run's end."""
    if not _WATCH:
        _WATCH.append(Watchdog(budget or BUDGET))
    elif budget:
        _WATCH[0].end, _WATCH[0].budget = time.monotonic() + budget, budget
    return _WATCH[0]
