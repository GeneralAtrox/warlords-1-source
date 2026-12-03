"""Compare the retail Heroes report roster with the original 2.10 DOS executable."""
import argparse
import ctypes as ct
import random
from pathlib import Path

from compare_armies import Army, I
from compare_gameplay import Trace, words
from compare_production import Production


class HeroReport(ct.Structure):
    _fields_ = [("slots", I * 12), ("count", I), ("selected", I), ("item", I),
                ("city", I), ("companions", I * 8), ("strength_bonus", I), ("command_bonus", I)]


def compare(library, research, dosbox):
    native = ct.CDLL(str(library)).w1_list_report_heroes
    native.argtypes = [ct.POINTER(Production), ct.POINTER(HeroReport)]
    trace = Trace()
    rng = random.Random(210)
    for count in range(25):
        for layout in ("coincident", "grid", "random"):
            units = (Army * (2 * count + 1))()
            world = Production()
            world.pool, world.high, world.player = units, len(units), count % 8
            for i, unit in enumerate(units):
                unit.owner = world.player if i % 2 or i % 4 == 0 else (world.player + 1) % 8
                unit.type = 15 if i % 4 else 5
                if layout == "grid":
                    unit.x, unit.y = (i % 3) * 4, (i % 5) * 2
                elif layout == "random":
                    unit.x, unit.y = rng.randrange(108), rng.randrange(156)
            trace.group = f"{layout} roster with {count} eligible heroes"
            report = HeroReport()
            listed = native(ct.byref(world), ct.byref(report))
            trace.write(0, bytes(units), 0x9358)
            trace.write(0xacc8, words([world.high]))
            trace.write(0x7ea6, words([world.player]))
            trace.invoke((0x100c, 0x1492), [], listed)
            trace.expect(0xa0d0, words([report.count]))
            trace.expect(0xa0d2, bytes(report.slots))
    trace.execute(dosbox, research, "retail-2.10")
    print("75 Heroes report rosters matched retail 2.10, including ties, empty and capped lists.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for path in ("library", "research", "dosbox"):
        parser.add_argument(path, type=lambda value: Path(value).resolve())
    compare(**vars(parser.parse_args()))
