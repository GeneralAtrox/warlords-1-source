"""A DOS file model (INT 21h file services) for tools/check_function.py; the C side reaches it through
w1_interrupt (blocks/block_io.h) with W1DosRegs.data standing for the name or buffer.

Declared by the setup token `files` (and `files=CWD`, default WARLORDS: what 47h reports as the current directory
of drive C:). Files are the real game folder's (--install: the retail copy, read-only; a file is read when it is
first opened, never written back) and seeded ones: `file:NAME=GEN` (GEN as for buffers, drawn afresh for each case,
e.g. `file:SAVE3.SAV=bytes(2048) +0x0:fixed(5733)`). `flip:NAME=N`: for its first N opens (3Dh) and attribute
reads (43h) in each side's run, the file is the opposite of what it is (a present file is missing, a missing one is
there and empty), as when a disk is swapped in during a retry loop; counted from the case's start, not in an
environment's steps. A name is matched without case, drive, the current directory
and a leading backslash, so `C:\\WARLORDS\\PICTS\\MAIN.PCK` and `picts\\main.pck` are one file.

Services (AH): 0Eh select drive, 19h current drive (C:), 3Bh chdir, 3Ch create (an empty file in memory), 3Dh open,
3Eh close, 3Fh read (to DS:DX, AX = count), 40h write (into the in-memory copy; handles 1-4 only count), 41h delete,
42h seek (DX:AX = new position), 43h attributes (20h), 44h IOCTL (AL 0: DX 80h+n for handles 0-4, else 0 for a
file; AL 6/7: ready), 47h current directory (to DS:SI; C: regs.data), 57h file date (AL 0: CX time, DX date, fixed; AL 1: kept). Handles 0-4 are the standard
devices; files get the lowest free handle from 5. Refusals set CF and AX: 2 (no such file), 3 (no such path),
4 (no handle), 6 (bad handle). A spec's own int:21.AH declaration wins over the model.

Every call is logged with its inputs (check_io.INPUTS); both sides start each case from the same files and
handles (the environment's, check_env.py, when there is one), so equal logs mean equal file activity. The bytes a
side reads land in its memory and are compared there. Files written are compared at the end of the case
(file_difference).
"""
import copy

from pathlib import Path

from check_values import SpecError, generate

SERVICES = (0x0E, 0x19, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x47, 0x57)
STAMP = (0x6000, 0x1A21)  # 57h: every file is dated 1993-01-01 12:00.
DRIVE = 2  # C:
READ = {}  # (game folder, key) -> the file's bytes or None: each real file is read from disk once per process.


class DosFiles:
    def __init__(self, cwd, install, seeds, flips=None):
        self.cwd, self.install, self.seeds = cwd.strip("\\").upper(), install, seeds
        self.flips = {self.key(name): n for name, n in (flips or {}).items()}
        self.start = ({}, {})  # (files, handles) each side starts from: the environment's, else nothing.
        self.case_files = {}
        self.reset()

    def key(self, name):
        name = name.replace("/", "\\").upper()
        if len(name) > 1 and name[1] == ":":
            name = name[2:]
        name = name.lstrip("\\")
        if self.cwd and name.startswith(self.cwd + "\\"):
            name = name[len(self.cwd) + 1:]
        return name

    def real(self, key):
        """The game folder's bytes for key, or None (read once per process)."""
        if self.install is None:
            return None
        if (self.install, key) not in READ:
            READ[(self.install, key)] = self.read(key)
        return READ[(self.install, key)]

    def read(self, key):
        at = Path(self.install)
        for part in key.split("\\"):
            found = [p for p in at.iterdir() if p.name.upper() == part] if at.is_dir() else []
            if not found:
                return None
            at = found[0]
        return at.read_bytes() if at.is_file() else None

    def lookup(self, key):
        if key not in self.files and key not in self.deleted:
            data = self.real(key)
            if data is not None:
                self.files[key] = data  # bytes until a side writes it (body)
        found = self.files.get(key)
        if self.tries is not None and self.tries.get(key, 0) < self.flips.get(key, 0):
            self.tries[key] = self.tries.get(key, 0) + 1
            return b"" if found is None else None
        return found

    def body(self, key):
        """The file's bytes to write into: copied from the shared bytes on the first write."""
        if not isinstance(self.files[key], bytearray):
            self.files[key] = bytearray(self.files[key])
        return self.files[key]

    def new_case(self, rng, install):
        self.case_files = {self.key(name): bytes(generate(gen, rng, None, install)) for name, gen in self.seeds}

    def reset(self):
        files, handles = self.start
        self.files = dict(files)  # Copy on write: bytes are shared until a side writes (body).
        self.files.update(self.case_files)
        self.handles, self.deleted, self.written = copy.deepcopy(handles), set(), set()
        self.tries = {}

    def keep(self):
        """The current files and handles become every side's start (after an environment ran)."""
        self.start = ({k: bytes(v) for k, v in self.files.items()}, copy.deepcopy(self.handles))

    def fail(self, side, code):
        side.set("ax", code)
        side.set("cf", 1)

    def open(self, side, key, data):
        handle = next((h for h in range(5, 20) if h not in self.handles), None)
        if handle is None:
            return self.fail(side, 4)
        if data is None:
            return self.fail(side, 2)
        self.handles[handle] = [key, 0]
        side.set("ax", handle)

    def service(self, side, ah):
        """Answer one INT 21h file service on one side (check_io.Side)."""
        side.set("cf", 0)
        bx = side.get("bx")
        if ah == 0x0E:
            side.set("al", 26)
        elif ah == 0x19:
            side.set("al", DRIVE)
        elif ah == 0x3B:
            pass
        elif ah in (0x3C, 0x3D):
            key = self.key(side.string())
            if ah == 0x3C:
                self.files[key] = bytearray()
                self.deleted.discard(key)
                self.written.add(key)
            data = self.lookup(key)
            if data is not None and key not in self.files:  # A flipped missing file is there, empty.
                self.files[key] = bytearray()
            self.open(side, key, data)
        elif ah in (0x3E, 0x3F, 0x40, 0x42, 0x57) and bx >= 5 and bx not in self.handles:
            self.fail(side, 6)
        elif ah == 0x3E:
            if bx >= 5:
                del self.handles[bx]
        elif ah == 0x3F:
            if bx < 5:
                side.set("ax", 0)
                return
            key, pos = self.handles[bx]
            data = bytes(self.files[key][pos:pos + side.get("cx")])
            side.write(data)
            self.handles[bx][1] = pos + len(data)
            side.set("ax", len(data))
        elif ah == 0x40:
            cx = side.get("cx")
            if bx >= 5:
                key, pos = self.handles[bx]
                body = self.body(key)
                if cx == 0:
                    del body[pos:]
                else:
                    body[len(body):pos] = bytes(max(0, pos - len(body)))
                    body[pos:pos + cx] = side.read(cx)
                self.handles[bx][1] = pos + cx
                self.written.add(key)
            side.set("ax", cx)
        elif ah == 0x42:
            key, pos = self.handles[bx] if bx >= 5 else ("", 0)
            delta = side.get("cx") << 16 | side.get("dx")
            delta -= (delta & 0x80000000) << 1
            base = (0, pos, len(self.files.get(key, b"")))[side.get("al") % 3]
            pos = max(0, base + delta)
            if bx >= 5:
                self.handles[bx][1] = pos
            side.set("ax", pos & 0xFFFF)
            side.set("dx", pos >> 16)
        elif ah == 0x41:
            key = self.key(side.string())
            if self.lookup(key) is None:
                return self.fail(side, 2)
            self.files.pop(key, None)
            self.deleted.add(key)
            self.written.add(key)
        elif ah == 0x43:
            if self.lookup(self.key(side.string())) is None:
                return self.fail(side, 2)
            side.set("cx", 0x20)
        elif ah == 0x44:
            al = side.get("al")
            if al == 0:
                side.set("dx", (0x81, 0x82, 0x82, 0x80, 0x80)[bx] if bx < 5 else DRIVE)
            elif al in (6, 7):
                side.set("al", 0xFF)
        elif ah == 0x57:
            if side.get("al") == 0:
                side.set("cx", STAMP[0])
                side.set("dx", STAMP[1])
        elif ah == 0x47:
            side.write((self.cwd.encode("latin-1") + b"\0"), at="si")
            side.set("ax", 0x0100)

    def written_files(self):
        return {k: bytes(self.files[k]) if k in self.files else None for k in sorted(self.written)}


def file_difference(original, rebuilt):
    """The first file the two sides left differently, or None (each a written_files() dict)."""
    for key in sorted(set(original) | set(rebuilt)):
        a, b = original.get(key), rebuilt.get(key)
        if a != b:
            if a is None or b is None:
                return f"file {key}: {'deleted' if a is None else 'kept'} by the original, not by the rebuilt side"
            i = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            return f"file {key} byte {i} differs (original {len(a)} bytes, rebuilt side {len(b)})"
    return None


def parse(setup, tokens, install):
    """The DosFiles a spec's setup declares (dict token -> value, and the raw tokens), or None."""
    seeds = [(t[5:].partition("=")[0], t.partition("=")[2]) for t in tokens if t.startswith("file:")]
    flips = {t[5:].partition("=")[0]: int(t.partition("=")[2] or "1", 0) for t in tokens if t.startswith("flip:")}
    if "files" not in setup:
        if seeds or flips:
            raise SpecError("file:NAME=.. and flip:NAME=N need the setup token files")
        return None
    return DosFiles(setup["files"] or "WARLORDS", install, seeds, flips)
