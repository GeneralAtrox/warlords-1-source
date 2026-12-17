"""Editions for dos_check: which original program is loaded, how its code is placed, and how a
spec's function and the names in its locations are found in it.

Classic (1.02, 1.02a, 1.11), unchanged: WARLORD2.EXE's load image at segment 0 (Ghidra 1000h), the overlays the
function reaches loaded from their FBOV records as decompilation/classic-EDITION/calls.tsv says (more on demand,
check_machine.py), the x87 emulator routed to the game's handler with `setup fpu`, the 1d28 memory manager modelled
(check_hooks.py), research/check-specs.tsv and the Classic compare DLL.

Deluxe (2.2, 2.2.3, 2.2.4, 2.2.4-fast-pc, 2.2.5-demo, 2.2.6): W2.EXE is checked against research/editions.tsv and
decompilation/deluxe-EDITION/flat-analysis.exe against input.json beside it. That analysis image is the executable
with every overlay already at its Ghidra segment (fixups applied, each INT 3Fh thunk a far jump, far pointers to
thunks redirected; tools/trace_deluxe_calls.py rebuilds it from W2.EXE and compares) and Borland's x87 emulator
calls rewritten to the instructions the emulator patches in on first use. It is loaded at segment 0 with DS the
DGROUP input.json gives, as src/modern/warlords2-deluxe/verify_originals.py does; x87 instructions run on
Unicorn's FPU (control word 037Fh), so `setup fpu` is ignored and an emulator interrupt left in the code stops the
case. The image runs to about B1000h, so the checker's stack, STOP, scratch, NOOP and argument arena move above it
(check_values.DELUXE_LAYOUT; the arena is 2B000h bytes, the EMS page frame F0000h-FFFFFh). Deluxe's EMS memory
manager: check_deluxe.py; drivers and port I/O: check_devices.py. Not needed for Deluxe: calls.tsv-driven
overlay loading (nothing is left to load).

The function's entry in a Deluxe edition, first found of: the spec's entries column (EDITION=SSSS:OOOO); the
research/functions.tsv row of that edition whose compiled_name is the spec's name; for a Classic row (w2c_), the
Deluxe address research/classic-deluxe-matches.tsv gives for its Classic 1.02 entry (identical code), then the
Deluxe row whose compiled name is the same name with w2d_ (the same function rebuilt in both trees; the check is
what proves the two agree). Names for ref:, segref: and original callees: every Deluxe row's listing and evidence
labels and its compiled name without w2d_, then the Classic 1.02 names of the rows classic-deluxe-matches.tsv pairs.

Which C is called. Deluxe rows live in research/check-specs-deluxe.tsv under w2d_ names and run against the Deluxe
compare DLL (tools/build_compare_dll.py --family deluxe: the Deluxe tree with pilot_dx.c, whose block-form wrappers
give a turn-model function the original's arguments and globals). A Classic row runs on Deluxe as it is, against
the Classic DLL: the Classic C is then the shared function. For a Deluxe edition NAME is looked up as w2d_NAME in
the Deluxe file first, then as NAME or w2c_NAME in check-specs.tsv; pass the full w2c_ name to pick the Classic row
when both exist. Each family reads its base table followed by its lane tables in filename order.
"""
import hashlib
import json
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16
from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_CS, UC_X86_REG_FPCW, UC_X86_REG_IP, UC_X86_REG_SP

from . import check_deluxe
from . import check_hooks
from .check_machine import run_far
from .check_values import CLASSIC_LAYOUT, DELUXE_LAYOUT, LAYOUT, ROOT, SpecError, split
from ..config import rows
from .classic import Original, VERSIONS, install_distance, load_overlay

FUNCTIONS = ROOT / "research/functions.tsv"
CLASSIC_SPECS = [ROOT / "research/check-specs.tsv", *sorted((ROOT / "research").glob("check-specs-lane*.tsv"))]
DELUXE_SPECS = [ROOT / "research/check-specs-deluxe.tsv",
                *sorted((ROOT / "research").glob("check-specs-deluxe-lane*.tsv"))]
SPECS = {"classic": CLASSIC_SPECS, "deluxe": [*DELUXE_SPECS, *CLASSIC_SPECS]}


DELUXE = {r["edition"]: r for r in rows(ROOT / "research/editions.tsv") if r["family"] == "warlords2-deluxe"}
EDITIONS = [*VERSIONS, *DELUXE]


def family(edition):
    return "deluxe" if edition in DELUXE else "classic"


def address(text):
    seg, off = (int(v, 16) for v in text.split(":"))
    return seg - 0x1000, off


class DeluxeOriginal:
    """classic.Original's interface for a Deluxe analysis image: cpu, ds, entries, run; no memory manager."""

    def __init__(self, flat, dgroup):
        image = flat[16 * struct.unpack_from("<H", flat, 8)[0]:]
        if len(image) > 16 * DELUXE_LAYOUT.stack:
            raise SpecError("the Deluxe image reaches the checker's stack")
        self.image_end = len(image)
        self.cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        self.cpu.mem_map(0, 1 << 20)
        self.cpu.mem_write(0, image)
        self.cpu.reg_write(UC_X86_REG_FPCW, 0x037f)
        self.ds, self.entries = dgroup, {}
        self.lock = self.unlock = self.lock_hook = None

    def run(self, name, *args, instruction_limit=200000):
        (cs, ip), stack = self.entries[name], [0, LAYOUT.stop] + [word & 0xffff for word in args]
        cs_, ip_, sp_, ax, _ = run_far(self.cpu, cs, ip, self.ds, LAYOUT.stack, 0xfe00,
                                       struct.pack(f"<{len(stack)}H", *stack), 16 * LAYOUT.stop, instruction_limit)
        assert (cs_, ip_) == (LAYOUT.stop, 0)
        assert sp_ == 0xfe04
        return ax


def open_original(ck, research):
    """Set ck.binary, ck.folder, ck.dos and the layout for ck.edition."""
    if family(ck.edition) == "classic":
        LAYOUT.use(CLASSIC_LAYOUT)
        directory, digest = VERSIONS[ck.edition]
        ck.binary = (research / "references/local-builds" / directory / "WARLORD2.EXE").read_bytes()
        if hashlib.sha256(ck.binary).hexdigest() != digest:
            raise SpecError(f"Classic {ck.edition} executable hash mismatch")
        ck.folder = research / "decompilation" / ("classic-" + ck.edition)
        ck.dos = Original(ck.binary, ck.edition)
        return
    LAYOUT.use(DELUXE_LAYOUT)
    release = DELUXE[ck.edition]
    local = lambda path: research / path.split("/", 1)[1]  # editions.tsv paths start at the "Warlords 2" folder.
    ck.binary = local(release["original"]).read_bytes()
    ck.folder = local(release["analysis"])
    info = json.loads((ck.folder / "input.json").read_text(encoding="utf-8"))
    flat = (ck.folder / "flat-analysis.exe").read_bytes()
    if hashlib.sha256(ck.binary).hexdigest() != release["sha256"] or hashlib.sha256(flat).hexdigest() != info["flat_sha256"]:
        raise SpecError(f"Deluxe {ck.edition} executable or analysis image hash mismatch")
    ck.dos = DeluxeOriginal(flat, int(info["dgroup"], 16))
    ck.setup.pop("fpu", None)


def memory_model(ck):
    return check_deluxe.DeluxeMemory(ck) if family(ck.edition) == "deluxe" else check_hooks.MemoryModel(ck)


def label_entries(ck):
    names, deluxe = dict(ck.dos.entries), family(ck.edition) == "deluxe"
    for row in rows(FUNCTIONS):
        if row["edition"] == ck.edition:
            for label in (row["listing_label"], row["evidence_label"], row["compiled_name"]):
                if label:
                    names.setdefault(label.removeprefix("w2d_" if deluxe else "w2c_"), address(row["entry"]))
    if deluxe:
        classic = {}
        for row in rows(FUNCTIONS):
            if row["edition"] == "1.02":
                for label in (row["listing_label"], row["evidence_label"], row["compiled_name"]):
                    if label:
                        classic.setdefault(row["entry"], []).append(label.removeprefix("w2c_"))
        for row in deluxe_matches(ck.edition):
            for label in classic.get(row["baseline_address"], ()):
                names.setdefault(label, address(row["address"]))
    return names


def deluxe_matches(edition):
    return [r for r in rows(ROOT / "research/classic-deluxe-matches.tsv") if r["edition"] == edition]


def find_entry(ck):
    spec, edition = ck.spec, ck.edition
    for item in split(spec.get("entries"), " "):
        if item.partition("=")[0] == edition:
            return address(item.partition("=")[2])
    table = rows(FUNCTIONS)
    found = [r["entry"] for r in table if r["edition"] == edition and r["compiled_name"] == spec["name"]]
    if found:
        return address(found[0])
    name = spec["name"].removeprefix("w2c_")
    if family(edition) == "deluxe" and spec["name"].startswith("w2c_"):
        classic = [i.partition("=")[2] for i in split(spec.get("entries"), " ") if i.startswith("1.02=")]
        classic += [r["entry"] for r in table if r["edition"] == "1.02" and r["compiled_name"] == spec["name"]]
        paired = {r["baseline_address"]: r["address"] for r in deluxe_matches(edition)}
        for entry in classic:
            if entry.lower() in paired:
                return address(paired[entry.lower()])
        same = [r["entry"] for r in table if r["edition"] == edition and r["compiled_name"] == "w2d_" + name]
        if same:
            return address(same[0])
    raise SpecError(f"no {edition} entry for {name} in functions.tsv, the matches or the spec")


def load_code(ck, entry):
    """Classic: load the overlay segments of the function and of everything it calls. Deluxe: all are placed."""
    if family(ck.edition) == "deluxe":
        return
    callees = {}
    for row in rows(ck.folder / "calls.tsv"):
        if row["callee"]:
            callees.setdefault(row["caller"], []).append(row["callee"])
    todo, seen = [f"{entry[0] + 0x1000:04x}:{entry[1]:04x}"], set()
    while todo:
        place = todo.pop()
        if place not in seen:
            seen.add(place)
            todo.extend(callees.get(place, ()))
    segments = set()
    for place in sorted(seen):
        if place[:4] in segments:
            continue
        segments.add(place[:4])
        ck.dos.entries["@" + place] = address(place)
        try:
            load_overlay(ck.dos, ck.binary, ck.folder, "@" + place, full_segment=True)
        except (ValueError, StopIteration):
            if address(place) == entry and entry[0] * 16 + entry[1] >= ck.dos.image_end:
                raise SpecError(f"cannot load Classic overlay at {place}") from None
            # Resident code is already in the image.


def install_fpu(ck):
    if "fpu" in ck.setup:
        install_distance(ck.dos, ck.binary)
