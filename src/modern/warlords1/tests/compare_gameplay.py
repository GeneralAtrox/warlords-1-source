"""Differentially execute gameplay functions with the original DOS CRT and game data layout."""
import argparse
import ctypes as ct
from math import gcd
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from compare_dos import EDITIONS, probe_image

DS = 0xffff
I, U, B = ct.c_int16, ct.c_uint32, ct.c_uint8
word = struct.Struct("<H")

class CapturedBytes:
    """A labeled original output needed as an input for a later comparison."""
    def __init__(self, name, size):
        self.name, self.size = name, size

    def __len__(self):
        return self.size


class FarPointerBlock:
    """Translate expected pool-relative offsets using DOS's relocated segment word."""
    def __init__(self, offsets):
        self.offsets = offsets

    def __len__(self):
        return 2 + 4 * len(self.offsets)

    def resolve(self, observed):
        if len(observed) < 2 or observed[:2] == b"\0\0":
            raise ValueError("Missing relocated DOS pool segment")
        pointers = (bytes(4) if off is None else words([off]) + observed[:2] for off in self.offsets)
        return observed[:2] + b"".join(pointers)


class City(ct.Structure):
    _fields_ = [("x", I), ("y", I), ("owner", B)]


class Diplomacy(ct.Structure):
    _fields_ = [("human", I * 8), ("preferred", (I * 8) * 2),
                ("hostility", (I * 8) * 8), ("target", I * 8)]


class Combatant(ct.Structure):
    _fields_ = [("strength", I), ("hp", I), ("army_hp", ct.c_int8), ("alive", B)]


class Report(ct.Structure):
    _fields_ = [("empty", I), ("count", I), ("order", B * 40)]


# All code segment values below are relative to the DOS load segment. The
# battle's multiple ES globals are reached through relocated words in DGROUP.
LAYOUT = {
    "retail-2.10": dict(dice=(0xb90, 0x26), nearest=(0x19b2, 0x500), combat=(0x1289, 0x67a),
                        ai=(0x174c, 0x88), cities=0x4632, player=0x7ea6, human=0x7e86,
                        preferred=0x3f42, hostility=0xb804, target=0xcc74, es_words=0x9302,
                        attackers=0xb6d6, defenders=0xa89e),
    "demo-1.02": dict(dice=(0, 0x9f58), nearest=(0xfb6, 0x4be8), combat=(0, 0xdcdf),
                      ai=(0xfb6, 0x1db0), cities=0x3a90, player=0x7378, human=0x7358,
                      preferred=0x340e, hostility=0xaa2e, target=0xbea0, es_words=0x87cc,
                      attackers=0xa900, defenders=0x9b90),
}


class Trace:
    def __init__(self):
        self.input = bytearray()
        self.checks = []
        self.captures = {}
        self.group = ""

    def command(self, op, seg, off, n, data=b""):
        self.input.extend(struct.pack("<4H", op, seg, off, n) + data)

    def write(self, offset, data, seg=DS):
        self.command(1 if seg == DS else 0x101, seg, offset, len(data), data)

    def pointer(self, location, destination):
        self.command(4, DS, location, destination)

    def expect(self, offset, data, seg=DS):
        self.command(2 if seg == DS else 0x102, seg, offset, len(data))
        self.checks.append((f"{self.group} memory {seg:04x}:{offset:04x}", data))

    def capture(self, name, offset, size, seg=DS):
        self.command(2 if seg == DS else 0x102, seg, offset, size)
        self.checks.append((name, CapturedBytes(name, size)))

    def invoke(self, address, args, result):
        self.command(3, *address, len(args) * 2, words(args))
        self.checks.append((f"{self.group} return {address}", words([result])))

    def expect_pool_pointers(self, address, segment_word, offsets):
        self.command(2, DS, segment_word, 2)
        self.command(2, DS, address, len(offsets) * 4)
        self.checks.append((self.group + " pool pointers", FarPointerBlock(offsets)))

    def execute(self, dosbox, research, edition, *, files=None, output_files=()):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            for name, data in (files or {}).items():
                (work / name).write_bytes(data)
            (work / "PROBE.EXE").write_bytes(probe_image(research / edition, EDITIONS[edition], "gameplay_probe.s"))
            (work / "IN.BIN").write_bytes(self.input)
            cfg = work / "dosbox.conf"
            cfg.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                           '[autoexec]\nmount c .\nc:\nprobe.exe <in.bin >out.bin\nexit\n')
            subprocess.run([str(dosbox), "-noconsole", "-conf", str(cfg)], cwd=work, check=True, timeout=120,
                           env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0), stdout=subprocess.DEVNULL)
            output = (work / "OUT.BIN").read_bytes()
            offset = 0
            for case, expected in self.checks:
                if expected is None:  # The original routine has a void return type.
                    if offset + 2 > len(output):
                        raise ValueError(f"Missing return from {case}")
                    offset += 2
                    continue
                got = output[offset:offset + len(expected)]
                if isinstance(expected, CapturedBytes):
                    if len(got) != len(expected) or expected.name in self.captures:
                        raise ValueError(f"Missing or duplicate capture {expected.name}")
                    self.captures[expected.name] = got
                    offset += len(expected)
                    continue
                if isinstance(expected, FarPointerBlock):
                    expected = expected.resolve(got)
                if got != expected:
                    first = next((i for i, (a, b) in enumerate(zip(got, expected)) if a != b), len(got))
                    raise ValueError(f"{edition} {case} at +{first:#x}, output byte {offset + first}: "
                                     f"{got[first:first+12].hex()} != {expected[first:first+12].hex()}")
                offset += len(expected)
            if offset != len(output):
                raise ValueError(f"Unexpected trailing bytes for {edition}")
            return {name: (work / name).read_bytes() for name in output_files}


def words(values):
    return b"".join(word.pack(value & 0xffff) for value in values)


def cases(trace, lib, edition):
    demo = int(edition == "demo-1.02")
    info = LAYOUT[edition]
    rng_offset = EDITIONS[edition][-1]
    generated = random.Random(80011990)
    total = 0
    for number, sides in [(n, s) for n in (-1, 0, 1, 2, 7) for s in (-32768, -6, 0, 1, 2, 6, 10, 12, 63, 32767)]:
        # These seeds produce 0 and 32767 on the very next call.
        for seed in (0, 1, 20057, 30091, generated.getrandbits(32)):
            trace.group = f"dice {number}d{sides} seed {seed}"
            state = U(seed)
            bonus = generated.randrange(-32768, 32768)
            trace.write(rng_offset, bytes(state))
            value = lib.w1_dice(ct.byref(state), number, sides, bonus)
            trace.invoke(info["dice"], (number, sides, bonus), value)
            trace.expect(rng_offset, bytes(state))
            total += 1
    # Choose RNG states that land exactly on division boundaries, including
    # the rare rand()==32767 roll returning sides+1.
    for sides in (-151, -31, -7, 7, 14, 31, 63, 151, 217, 1000):
        step = 32767 // gcd(32767, abs(sides))
        for hit in range(0, 32768, step):
            for sample in {max(0, hit - 1), hit, min(32767, hit + 1)}:
                seed = ((sample * 65536 - 2531011) * 3115528533) & 0xffffffff
                trace.group = f"dice boundary sides={sides} sample={sample}"
                state = U(seed)
                trace.write(rng_offset, bytes(state))
                trace.invoke(info["dice"], (1, sides, 0), lib.w1_dice(ct.byref(state), 1, sides, 0))
                trace.expect(rng_offset, bytes(state))
                total += 1
    for i in range(120):
        cities = (City * 80)()
        image = bytearray(8000)
        player = i % 8
        for j, city in enumerate(cities):
            city.x, city.y = generated.randrange(109), generated.randrange(156)
            city.owner = 15 if i < 2 or (i % 6 == 0 and j % 2) else generated.choice((player, 15, 3))
            struct.pack_into("<hh", image, j * 100, city.x, city.y)
            image[j * 100 + 25] = city.owner
        x = (18, 19, 20, -1, 80)[i % 5]
        y = (24, 25, 26, -1, 130)[i // 5 % 5]
        trace.group = f"city {i}"
        trace.write(info["cities"], image)
        trace.write(info["player"], bytes([player]))
        trace.invoke(info["nearest"], (x, y), lib.w1_nearest_ai_target_city(demo, cities, player, x, y))
        total += 1
    for mask in (0, 255, 1, 128, 254, 127, 0x55, 0xaa, *[generated.randrange(256) for _ in range(65)]):
        context = Diplomacy()
        state = U(generated.getrandbits(32))
        for i in range(8):
            context.human[i] = bool(mask & 1 << i)
            context.target[i] = generated.randrange(8)
            context.preferred[0][i], context.preferred[1][i] = (i+1) % 8, (i+3) % 8
            for j in range(8):
                context.hostility[i][j] = generated.randrange(-150, 150)
        trace.group = f"initial hostility mask {mask} seed {state.value}"
        for name, value in (("human", context.human), ("preferred", context.preferred),
                            ("hostility", context.hostility), ("target", context.target)):
            trace.write(info[name], bytes(value))
        trace.write(rng_offset, bytes(state))
        trace.invoke(info["ai"], (), lib.w1_initialize_ai_hostility(demo, ct.byref(context), ct.byref(state)))
        trace.expect(info["hostility"], bytes(context.hostility))
        trace.expect(info["target"], bytes(context.target))
        trace.expect(rng_offset, bytes(state))
        total += 1
    far = info["es_words"]
    for i in range(91):
        intense = i % 2
        na, nd = (i % 9, ((i * 3) % 33) if i < 88 else 32)
        if i == 90:
            na, nd = 8, 32
        armies = [(Combatant * n)() for n in (na, nd)]
        state = U(generated.getrandbits(32))
        trace.group = f"battle {i} {na}/{nd} intense={intense} seed={state.value}"
        trace.write(rng_offset, bytes(state))
        if not demo:
            trace.write(0x2088, words([intense]))
        for side, (members, count) in enumerate(zip(armies, (na, nd))):
            for k, unit in enumerate(members):
                unit.strength = generated.randint(1, 9)
                unit.hp = generated.randrange(3)
                unit.army_hp = generated.randrange(2)
                if i == 90:
                    unit.strength = (0 if k < 26 else 4) if side else 13
                    unit.hp = 0
                unit.alive = 1
                slot = 0x500 + (side * 8 + k) * 24
                trace.write(slot + 12, bytes([unit.army_hp]))
                trace.pointer(info["defenders" if side else "attackers"] + k * 4, slot)
            trace.write(0x851a if side else 0xbc1e, words([count]), far + (6 if side else 4))
            if count:
                trace.write(0x8530 if side else 0xbc62, words([t.strength for t in members]), far + (8 if side else 10))
                trace.write(0xbb80 if side else 0, words([t.hp for t in members]), far + (18 if side else 12))
                trace.write(0x22 if side else 0xbc0a, bytes([1] * count), far + (20 if side else 14))
        report = Report()
        trace.write(0xbc30, words([91] * 25), far + 16)
        winner = lib.w1_resolve_battle(demo, ct.byref(state), intense, armies[0], na, armies[1], nd, ct.byref(report))
        if i == 90 and report.count < 26:
            raise ValueError("The long-battle case did not exercise the DOS memory overlap")
        trace.invoke(info["combat"], (), winner)
        trace.expect(rng_offset, bytes(state))
        trace.expect(0xbbc0, words([report.empty]), far)
        trace.expect(0x20, words([report.count]), far + 2)
        trace.expect(0xbc30, words(list(report.order[:report.count]) + [91] * max(0, 25 - report.count)), far + 16)
        for side, members in enumerate(armies):
            if members:
                trace.expect(0x8530 if side else 0xbc62, words([t.strength for t in members]), far + (8 if side else 10))
                trace.expect(0xbb80 if side else 0, words([t.hp for t in members]), far + (18 if side else 12))
                trace.expect(0x22 if side else 0xbc0a, bytes(t.alive for t in members), far + (20 if side else 14))
                for k, unit in enumerate(members):
                    trace.expect(0x500 + (side * 8 + k) * 24 + 12, bytes([unit.army_hp & 255]))
        total += 1
    return total


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1/decompilation")
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    lib.w1_dice.argtypes = [ct.POINTER(U), I, I, I]
    lib.w1_nearest_ai_target_city.argtypes = [ct.c_int, ct.POINTER(City), B, I, I]
    lib.w1_initialize_ai_hostility.argtypes = [ct.c_int, ct.POINTER(Diplomacy), ct.POINTER(U)]
    lib.w1_resolve_battle.argtypes = [ct.c_int, ct.POINTER(U), ct.c_int, ct.POINTER(Combatant),
                                      I, ct.POINTER(Combatant), I, ct.POINTER(Report)]
    for name in ("dice", "nearest_ai_target_city", "initialize_ai_hostility", "resolve_battle"):
        getattr(lib, "w1_" + name).restype = I
    for edition in LAYOUT:
        trace = Trace()
        count = cases(trace, lib, edition)
        trace.execute(args.dosbox.resolve(), args.research.resolve(), edition)
        print(f"{edition}: {count} gameplay cases, {len(trace.checks)} return and memory comparisons passed")


if __name__ == "__main__":
    main()
