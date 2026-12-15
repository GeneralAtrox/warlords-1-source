"""Compare a seeded Illuria match at every handoff (DECOMPILE_RULES section 5).

This shared runner replaces new one-off tests/compare_*.py scripts. Build with
tools/build_compare_dll.py, then run with the checker's Python, for example
python -I tools/lockstep_match.py --seed 71 --difficulty 2 --turns 16 --humans 1

The live core uses w1new's generator directly to retain its post-setup RNG.
DOS independently generates the world and runs the retail dispatcher in Unicorn.
Compare before each computer move or human End Turn, including the initial
boundary and the handoff after the Nth move. Side numbers are zero-based.
Humans take the suggested opening name, decline hires and pass. Exit 0 on
agreement, 1 at the first mismatch and 2 if the run cannot finish.
"""
import argparse
import ctypes as ct
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/dos_check"))
from dos_check import config  # noqa: E402
from prepare_scenario import extract  # noqa: E402

HUMAN, COMPUTER, FINISHED = 0, 3, 4  # enum W1TurnPhase


class Field(ct.Structure):
    _fields_ = [("name", ct.c_char_p), ("data", ct.c_void_p), ("size", ct.c_size_t),
                ("segment_slot", ct.c_int), ("offset", ct.c_int)]


class Native:
    def __init__(self, args, exe, world):
        self.lib = ct.CDLL(str(args.library.resolve()))
        boot = self.lib.w1_lockstep_open
        boot.argtypes = [ct.c_char_p, ct.c_char_p, ct.c_uint16, ct.c_int, ct.c_int]
        boot.restype = ct.POINTER(Field)
        self.advance = self.lib.w1_lockstep_advance
        self.advance.argtypes = [ct.c_int]
        scratch = ROOT / ".work/lockstep"
        scratch.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=scratch) as folder:
            tables = Path(folder) / "SCEN.DAT"
            tables.write_bytes(extract(exe)[1])
            fields = boot(bytes(tables), bytes(world), args.seed, args.difficulty, args.humans)
        if not fields:
            raise ValueError("native core could not load the retail scenario, AI tables or map")
        self.fields = {}
        for f in fields:
            if not f.name:
                break
            self.fields[f.name.decode()] = f

    def snapshot(self):
        return {name: ct.string_at(f.data, f.size) for name, f in self.fields.items()}


def linear(seg, ip):
    return (seg - 0x1000) * 16 + ip


class Retail:
    """Pause 1312:000E, preserving its actual frame, round scan and endgame."""
    def __init__(self, args, world):
        from dos_check.msc.check_dos import DS, Original, STACK_TOP
        from unicorn import UC_HOOK_CODE
        from unicorn.x86_const import (UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES,
                                       UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_SS)
        self.dos = Original()
        self.cpu = cpu = self.dos.cpu
        self.cs, self.ip = UC_X86_REG_CS, UC_X86_REG_IP
        self.base = 16 * DS
        self.ticks = 0
        self.stopped = self.resume = False
        self.dos.other_interrupt = self.interrupt
        # Prepare inputs only. 1B90:0006 resets the world and seeds ruins.
        raw = world.read_bytes()
        cpu.mem_write(self.address(0x92b6, 0x42), struct.pack("<17004H", *struct.unpack(">17004H", raw)))
        cpu.mem_write(self.base + 0x7e86, struct.pack("<8H", *(i < args.humans for i in range(8))))
        cpu.mem_write(self.base + 0x7e96, struct.pack("<8H", *([args.difficulty] * 8)))
        cpu.mem_write(self.base + 0x8fa2, struct.pack("<I", args.seed))
        if not self.dos.run((0xb90, 6), timeout=5):
            raise RuntimeError("DOS world generation stopped at " + self.location())
        cpu.mem_write(self.base + 0xae30, b"\x01\x00")  # active campaign
        # Retail's ninth group pointer aliases a graphics descriptor. Supply
        # a blank descriptor for its +18 flag, as in compare_marches.py.
        cpu.mem_write(self.base + 0xb2da, struct.pack("<HH", 0xe000, DS))
        self.headless()
        for reg in (UC_X86_REG_DS, UC_X86_REG_SS, UC_X86_REG_ES):
            cpu.reg_write(reg, DS)
        cpu.reg_write(UC_X86_REG_SP, STACK_TOP)
        cpu.reg_write(self.cs, 0x312)
        cpu.reg_write(self.ip, 0xe)
        # The no-survivors branch of the round end calls exit (1260:033c).
        # Stop at the call, before teardown touches any of the final state.
        self.boundaries = {linear(0x1312, 0x15f): COMPUTER, linear(0x1312, 0x3c7): HUMAN,
                           linear(0x1b90, 0x319): FINISHED}
        for at in self.boundaries:
            cpu.hook_add(UC_HOOK_CODE, self.boundary, begin=at, end=at)

    def headless(self):
        def patch(seg, ip, code):
            self.cpu.mem_write(linear(seg, ip), code)

        def jump(seg, ip, dest):
            patch(seg, ip, b"\xe9" + struct.pack("<h", dest - ip - 3))

        # As in compare_turns and compare_player_orders, bypass presentation,
        # preserving viewport arithmetic, hero choices and the actual AI.
        for seg, offsets in {
            0x17f0: (0x486, 0x4c6), 0x16e8: (0x858,), 0x274c: (0x1ea,),
            0x16c7: (0x150, 0x1ec), 0x2e41: (0x32c,), 0x19d8: (0x38,),
            0x2d3c: (0xb8, 0x348, 0x83a), 0x31e1: (0x42, 0x4e0), 0x34b7: (0x370,),
            0x1312: (0x2016, 0x2224, 0x226a, 0x23b8),
            0x29b2: (0xa6a,), 0x1c65: (0x1bf,), 0x1224: (4,), 0x12ab: (0x48,),
            0x1ae7: (0x21c, 0x84), 0x1888: (0xfca,), 0x1a12: (0x412, 0xbc0),
            0x1b90: (0x970, 0x9a0, 0x9de, 0xcaa),
        }.items():
            for ip in offsets:
                patch(seg, ip, b"\xb8\x01\x00\xcb")  # mov ax,1 / retf
        jump(0x1b90, 0xaf6, 0xc54)  # minimap animation
        patch(0x39e5, 0x2ade, b"\xba\xff\xff\xb8\xff\xff\xcb")  # CRT clock unavailable
        jump(0x1a12, 0x22a, 0x2cb)  # tile blits
        jump(0x1312, 0x16, 0xb8)  # keep the prologue, skip start-up already run
        # Only redirect the two human prompts in 2CAD:0006. Run the original
        # name suggestion and input handler from the skipped startup space.
        def call(seg, ip):
            return b"\x9a" + struct.pack("<HH", ip, seg - 0x1000)

        def answer(key):
            # mov ax,key / push ax / call handle_event / add sp,2 / retf
            return bytes((0xb8, key, 0, 0x50)) + call(0x1312, 0x11e0) + b"\x83\xc4\x02\xcb"

        patch(0x2cad, 0x2ae, call(0x1312, 0x20))
        patch(0x1312, 0x20, call(0x1888, 0xfe2) + answer(0x1e))
        patch(0x2cad, 0x2cd, call(0x1312, 0x40))
        patch(0x1312, 0x40, answer(0x36))
        jump(0x1312, 0x2cf, 0x3ed)  # allow the turn-one capital review
        jump(0x1312, 0x511, 0x3c7)  # next event is End Turn
        jump(0x2f0e, 0x93c, 0x934)  # acknowledge production, continue scan

    def address(self, slot, offset):
        return (16 * self.dos.word(self.base + slot) if slot else self.base) + offset

    def location(self):
        return f"{self.cpu.reg_read(self.cs) + 0x1000:04x}:{self.cpu.reg_read(self.ip):04x}"

    def interrupt(self, cpu, number):
        from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_CX, UC_X86_REG_DX
        # BIOS ticks for the observed movement delay, like check_hooks.clock_read.
        if number == 0x1a and cpu.reg_read(UC_X86_REG_AX) >> 8 == 0:
            cpu.reg_write(UC_X86_REG_CX, self.ticks >> 16)
            cpu.reg_write(UC_X86_REG_DX, self.ticks & 0xffff)
            cpu.reg_write(UC_X86_REG_AX, 0)
            self.ticks += 1
            return
        raise RuntimeError(f"unexpected INT {number:02x}h at {self.location()}")

    def boundary(self, cpu, at, size, data):
        # Unicorn re-enters the hook on the first instruction of a resume.
        if self.resume:
            self.resume = False
            return
        self.stopped = True
        self.phase = self.boundaries[at]
        cpu.emu_stop()

    def advance(self):
        self.resume, self.stopped = self.stopped, False
        ip = self.cpu.reg_read(self.ip)
        if ip == 0x3c7:
            # Deliver Alt+E's command to the original End Turn check.
            self.cpu.mem_write(self.address(0x92b8, 0xbc12), b"\x16\x00")
        self.cpu.emu_start(linear(0x1312, ip), 0xfffff, timeout=10_000_000)
        if not self.stopped:
            raise RuntimeError(f"DOS stalled at {self.location()}")
        return self.phase

    def snapshot(self, fields):
        return {name: bytes(self.cpu.mem_read(self.address(f.segment_slot, f.offset), f.size))
                for name, f in fields.items()}


def number(state, name):
    return int.from_bytes(state[name], "little")


# Byte ranges within the DOS records. Names follow the live C headers.
RECORDS = {
    "production.cities": (100, "x y name:20 defense:1 owner:1 available:10 build_time:10 "
                         "strength:10 moves:10 cost:10 unit_type:1 elapsed:1 remaining:1 port:1 "
                         "income reserved82 vector_enabled vector_x vector_y ai_target_city "
                         "preferred_units:6 alternate_assault_unit"),
    "armies": (24, "x y type:1 owner:1 max_moves:1 moves:1 strength:1 home_city:1 serial hp:1 "
               "reserved13:1 reserved14 upkeep:1 reserved17:1 flags:1 secondary_flags:1 "
               "destination_x destination_y"),
    "player_records": (20, "side gold aggressor capital_x capital_y reserved10:10"),
    "inventory.items": (30, "name:20 effect:1 value:1 location:1 reserved23:1 carrier_slot x y"),
    "inventory.sites": (28, "x y name:20 type:1 item_index:1 guardian:1 reserved27:1"),
}


def describe(name, i):
    if name in RECORDS:
        stride, fields = RECORDS[name]
        index, offset = divmod(i, stride)
        for field in fields.split():
            label, _, width = field.partition(":")
            size = int(width or 2)
            if offset < size:
                return f"{name}[{index}].{label} byte {offset} ({name} +{i})"
            offset -= size
    if name == "map":
        y, x = divmod(i // 2, 109)
        return f"map[{i // 2}] (x={x} y={y}) byte {i % 2}"
    if name == "hero_name_bytes":
        return f"{name}[{i // 20}] byte {i % 20}"
    return f"{name} byte {i}"


def compare(left, right):
    for name, native in left.items():
        dos = right[name]
        if native != dos:
            i = next(i for i, b in enumerate(native) if b != dos[i])
            return f"{describe(name, i)} native=0x{native[i]:02x} DOS=0x{dos[i]:02x}"


def position(state):
    return f"round {number(state, 'turn')} side {number(state, 'production.player')}"


def mismatch(where, diff, before, left, right, matched):
    print(f"{where}: {diff}\nRNG before=0x{before:08x} after native=0x{number(left, 'ms_rand'):08x} "
          f"DOS=0x{number(right, 'ms_rand'):08x} ({matched} side-turns matched)")
    return 1


def run(native, dos, args, timer):
    # Compare the two generators before any side opens. The first handoff
    # (count 0) includes opening the first human's turn in an all-human game.
    timer.name = "world generation"
    left, right = native.snapshot(), dos.snapshot(native.fields)
    diff = compare(left, right)
    if diff:
        return mismatch(timer.name, diff, args.seed, left, right, 0)
    for count in range(args.turns + 1):
        timer.name = f"side-turn {count} {position(left)}" if count else "opening"
        before = number(left, "ms_rand")
        phase = native.advance(count == 0)
        if phase not in (HUMAN, COMPUTER, FINISHED):
            raise RuntimeError(f"native stopped in phase {phase}")
        original_phase = dos.advance()
        left, right = native.snapshot(), dos.snapshot(native.fields)
        diff = compare(left, right)
        if not diff and phase != original_phase:
            diff = f"phase native={phase} DOS={original_phase}"
        if diff:
            where = timer.name if count else f"opening {position(right)}"
            return mismatch(where, diff, before, left, right, max(0, count - 1))
        # Victory or defeat sets war_over on both sides but can leave the
        # board open for observation. Require the entire handoff to match.
        if phase == FINISHED or number(left, "war_over"):
            print(f"{count} side-turns match byte-for-byte, finished {position(left)}, "
                  f"RNG=0x{number(left, 'ms_rand'):08x}")
            return 0
    print(f"{args.turns} side-turns match byte-for-byte, next {position(left)}, RNG=0x{number(left, 'ms_rand'):08x}")
    return 0


def match(args):
    config.configure(ROOT, args.edition, None, args.install)
    local = ROOT / ".work/checker/research"
    if args.research:
        config.RESEARCH = args.research.resolve()
    elif (local / "WARLORDS.mz.exe").is_file():
        config.RESEARCH = local
    from dos_check.msc.check_limits import watch
    timer = watch(args.budget)
    timer.name = "setup"
    print(f"{args.edition} seed={args.seed} difficulty={args.difficulty} humans={args.humans}", flush=True)
    exe = config.RESEARCH / "WARLORDS.mz.exe"
    world = config.INSTALL / "ILLURIA.MAP"
    if not args.install and not world.is_file():
        world = Path(r"C:\Games\GOG Galaxy\Games\Warlords\ILLURIA.MAP")
    if not world.is_file():
        raise FileNotFoundError("pass --install DIR containing ILLURIA.MAP")
    dos = Retail(args, world)
    native = Native(args, exe, world)
    try:
        return run(native, dos, args, timer)
    except Exception as error:
        raise RuntimeError(f"{timer.name}: {error}") from error


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--edition", choices=["retail-2.10"], default="retail-2.10")
    parser.add_argument("--seed", type=int, default=71)
    parser.add_argument("--difficulty", type=int, choices=range(4), default=2)
    parser.add_argument("--turns", type=int, default=16)
    parser.add_argument("--humans", type=int, choices=range(9), default=0, help="first N seats pass each turn")
    parser.add_argument("--budget", type=int, default=120, help="whole run in seconds")
    parser.add_argument("--library", type=Path, default=ROOT / ".work/checker/dll/warlords1_compare.dll")
    parser.add_argument("--research", type=Path, help="directory containing WARLORDS.mz.exe")
    parser.add_argument("--install", type=Path, help="directory containing ILLURIA.MAP")
    args = parser.parse_args()
    if not 0 <= args.seed <= 65535 or min(args.turns, args.budget) < 1:
        parser.error("expected w1new seed 0..65535, positive turns and budget")
    try:
        return match(args)
    except Exception as error:
        print(f"blocked: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
