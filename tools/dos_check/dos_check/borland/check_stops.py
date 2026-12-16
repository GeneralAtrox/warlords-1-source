"""Case stops, verdicts and the start-up fixture for dos_check (Classic).

Case stops. Some code never returns to its caller in a check: the error hubs print, wait for a key and leave the
game, and some UI walks loop until the player leaves. A case whose original (or an original callee of the
rebuilt side) reaches one ends at once with the verdict "stops", naming it, instead of running to the
instruction limit: the function is not checkable on those inputs. Built in, by their 1.02 addresses:
  79de:0000  the fatal-error handler (prints "fatal error", exits);
  2012:0b25  the "Plane handle %d not allocated" branch of the picture allocator 2012:09fb (printf, getch).
A spec adds its own with `setup stop=SSSS:OOOO+SSSS:OOOO` (1.02 addresses), for a UI walk that never returns.
Other Classic editions find each place through research/classic-edition-matches.tsv (the function holding it, with
identical code); Deluxe has none.

Start-up fixture (`setup fixture`). Front-end code works on state the game's start-up made: the screen
structure at ds:0x342a, the adapter far pointer ds:0x34e7, the row table and the graphics driver's far pointers at
451b:2a58-2a76 that hundreds of functions call through. With `fixture` the checker runs the game's own start-up
steps once, before the first case, exactly as main (1a4c:000b) calls them: the adapter choice 1ea3:008c(4) (VGA)
and the screen setup 2012:0043(its result). They run as original code with the spec's devices and the DOS and BIOS
answers original callees get (check_dos.py); what they write stays in memory as every case's starting state
(not compared: no case wrote it), and handles they allocate stay valid. A global generated with fixture(N) starts
each case from the N bytes the fixture left at its place, so a spec can declare the screen structure or a driver
pointer as a compared global without making up its value. A fixture step that fails makes the spec uncheckable,
naming the step.
`setup fixture=fonts` goes on, as main does, to the start-up steps text drawing needs: load_string_files 7ecb:03a0
(DATA\STRING.DAT, ERROR.DAT, FILE.DAT, whose names the picture loaders read) and the font loader 78a8:0000
(TEXT, Chance36 and Chance17 .fnt pictures and .fin tables, their masks, the glyph tables at 451b:0873/0852/0894
and the headers at 4125:47b6-47f8 that the font picker 78a8:06ae reads). The files come from the install;
the blocks they fill stay allocated for every case and use about 185 KB of the argument arena, so a case keeps
about 70 KB (with a vga device) for its buffers and allocations. Plain `fixture` does not load them.
Not in the fixture yet: the mouse cursor (22bf:036f needs the cursor tables 22bf:002b loads) and the palette.
"""
import csv

from unicorn import UC_HOOK_CODE, UcError

from . import check_hooks as hooks
from .check_values import LAYOUT, ROOT, SpecError

HUBS = {"79de:0000": "the fatal-error handler 79de:0000", "2012:0b25": "the plane-handle error in 2012:09fb"}
FIXTURE = (("1ea3:008c", "adapter choice", lambda ax: [4]), ("2012:0043", "screen setup", lambda ax: [ax]))
FONTS = (("7ecb:03a0", "string files", lambda ax: []), ("78a8:0000", "fonts", lambda ax: []))


def edition_place(ck, text):
    """A 1.02 Ghidra address as (segment - 1000h, offset) in ck.edition; None where it has no match."""
    seg, off = (int(v, 16) for v in text.split(":"))
    if ck.edition == "1.02":
        return seg - 0x1000, off
    if ck.edition not in ("1.02a", "1.11"):
        return None
    with (ROOT / "research/classic-edition-matches.tsv").open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row["edition"] != ck.edition or not row["baseline_address"].startswith(text[:4]):
                continue
            start = int(row["baseline_address"][5:], 16)
            if start <= off < start + int(row["bytes"] or 0):
                s, o = (int(v, 16) for v in row["address"].split(":"))
                return s - 0x1000, o + off - start
    return None


class Stops:
    def __init__(self, ck):
        self.ck = ck
        places = dict(HUBS)
        for text in filter(None, ck.setup.get("stop", "").split("+")):
            places[text] = f"the declared stop {text}"
        cpu = ck.dos.cpu
        for text, what in places.items():
            place = edition_place(ck, text)
            if place is not None:
                at = 16 * place[0] + place[1]
                cpu.hook_add(UC_HOOK_CODE, lambda uc, *_, what=what: self.hit(uc, what), begin=at, end=at)

    def hit(self, cpu, what):
        self.ck.stop = f"stops: the original reaches {what}; not checkable on these inputs"
        cpu.emu_stop()


def run_fixture(ck, rng):
    """Run the start-up steps once (setup fixture); keep the memory they leave as the fixture image."""
    ck.fixture_image = None
    if "fixture" not in ck.setup:
        return
    if ck.edition not in ("1.02", "1.02a", "1.11"):
        raise SpecError("the start-up fixture is Classic only")
    if ck.setup["fixture"] not in ("", "fonts"):
        raise SpecError(f"setup fixture={ck.setup['fixture']}: only plain fixture or fixture=fonts")
    from . import check_editions as editions  # check_editions imports the checker's modules.
    devices = ck.devices
    for name, gen in devices.specs:
        devices.make(name, gen, rng)
    devices.start()
    memory, cpu, ax = ck.memory, ck.dos.cpu, 0
    memory.reset()
    memory.arena = LAYOUT.arena
    for text, what, args in FIXTURE + (FONTS if ck.setup["fixture"] == "fonts" else ()):
        place = edition_place(ck, text)
        if place is None:
            raise SpecError(f"the start-up fixture's {what} {text} has no {ck.edition} place")
        editions.load_code(ck, place)
        ck.dos.entries["@fixture"] = place
        ck.machine.fresh_registers()
        ck.bridging, ck.foreign_int, ck.stop = True, None, None
        try:
            ax, _ = hooks.run_at(ck.dos, "@fixture", args(ax), ck.limit, 0xfe00)
        except (AssertionError, UcError) as error:
            problem = ck.stop or ck.machine.fault(error) or ck.foreign_int or memory.problem or "did not return"
            raise SpecError(f"the start-up fixture's {what} ({text}) failed: {problem}")
        finally:
            ck.bridging = False
    memory.kept = dict(memory.handles)
    LAYOUT.arena = (memory.arena + 15) & ~15  # Cases place their buffers after the fixture's allocations.
    ck.fixture_image = hooks.snapshot(cpu)


def fixture_bytes(ck, seg, off, size):
    if ck.fixture_image is None:
        raise SpecError("fixture(N) needs `setup fixture`")
    at = 16 * seg + off
    return ck.fixture_image[at:at + size]


def verdict(parts, cases):
    """One verdict from the jobs' results: the first case that did not match, else the whole check's."""
    stopped = [p for p in parts if p[0] != "matches"]
    if stopped:
        kind, _, text = min(stopped, key=lambda p: p[1])[:3]
        return f"{kind}: {text}"
    if parts[0][5] and not any(p[3] for p in parts):
        return f"no drawing seen ({cases} cases): the original drew nothing the spec says it draws into"
    sounds = sum(p[4] for p in parts)
    if sounds:
        return f"needs listening ({cases} cases match; {sounds} made sound-driver calls or sound port writes)"
    return f"matches ({cases} cases)"
