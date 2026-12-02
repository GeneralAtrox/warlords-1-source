"""Compare ruin selection including the final RNG state against the two DOS games."""
import argparse
import ctypes as ct
from hashlib import sha256
from pathlib import Path
import random
import struct

from compare_gameplay import Trace, LAYOUT, words
from compare_dos import EDITIONS


class Ruin(ct.Structure):
    _fields_ = [("x", ct.c_int16), ("y", ct.c_int16), ("type", ct.c_uint8), ("explored", ct.c_uint8)]


class Preferences(ct.Structure):
    _fields_ = [("alternate", ct.c_uint8), ("sites", (ct.c_uint8 * 6) * 2)]


class Item(ct.Structure):
    _fields_ = [("x", ct.c_int16), ("y", ct.c_int16), ("terrain", ct.c_int16),
                ("value", ct.c_int8), ("state", ct.c_uint8)]


# Game code, site table, map segment word, seer flags, first preference table and selection flag.
VERSIONS = {
    "retail-2.10": ((0xd88, 0x12d6), 599, "dd8074f7fe58b954e813b4d6d60e2fd133535cde59652773c32e3feaef45e545",
                    0x7ec6, 0x92fa, 0x2478, 0x3a68, 0x3a60, 0xacc8, 0x92f8),
    "demo-1.02": ((0, 0xc3a9), 493, "ce78b7135935a473773fc2fa03f9c64e366d9c45ac89a4b45dd7062b6c93bd92",
                  0x7398, 0x87c8, 0x1b72, 0x30fa, 0x30f2, None, None),
}


def verify(research, edition, dosbox, native):
    entry, size, digest, table, map_word, flags, pref_a, which, army_count, army_word = VERSIONS[edition]
    packed = (research / edition / EDITIONS[edition][0]).read_bytes()
    header = struct.unpack_from("<H", packed, 8)[0] * 16
    offset = header + 16 * entry[0] + entry[1]
    if sha256(packed[offset:offset + size]).hexdigest() != digest:
        raise ValueError(f"Unrecognized DOS routine in {edition}")
    randomizer = random.Random(30701)
    trace = Trace()
    trace.write(0x42, bytes(109 * 156 * 2), map_word)
    for case in range(320):
        trace.group = f"{edition} ruin {case}"
        side = case % 8
        pref_only = case % 3
        seed = ct.c_uint32(randomizer.getrandbits(32))
        trace.write(EDITIONS[edition][-1], bytes(seed))
        seer, oracle = case & 1, (case >> 1) & 1
        trace.write(flags, words((seer, oracle)))
        trace.write(LAYOUT[edition]["player"], words([side]))
        preferences = Preferences()
        preferences.alternate = case % 2
        for k in range(2):
            for rank in range(6):
                preferences.sites[k][rank] = randomizer.randrange(40)
            trace.write(pref_a + k * 48 + 6 * side, bytes(preferences.sites[k]))
        trace.write(which + side, bytes([preferences.alternate]))
        ds_sites = bytearray(40 * 28)
        ruins = (Ruin * 40)()
        for i, ruin in enumerate(ruins):
            ruin.x, ruin.y = (2 * i, (17 * i) % 156)
            ruin.type = randomizer.randrange(9)
            ruin.explored = case < 4 or randomizer.randrange(3) == 0
            if 4 <= case < 12:
                ruin.explored = i not in (1, 7)
                ruin.type = 2
            struct.pack_into("<hh", ds_sites, 28 * i, ruin.x, ruin.y)
            ds_sites[28 * i + 24] = ruin.type
            trace.write(0x42 + 2 * (109 * ruin.y + ruin.x), words([0x8000 if ruin.explored else 0]), map_word)
        trace.write(table, ds_sites)
        if army_count is not None:
            # Match and miss both sides of the retail-only redundant army scan.
            trace.write(army_count, words([case % 5]))
            army = bytearray(24 * 4)
            for i in range(4):
                army[i * 24 + 4] = 15 if i < 3 else 6
                army[i * 24 + 5] = side if i < 2 else (side + 1) % 8
                struct.pack_into("<h", army, i * 24 + 20, 100 + case % 40)
            trace.write(0, army, army_word)
        x, y = randomizer.randrange(109), randomizer.randrange(156)
        distance, site = ct.c_int16(-123), ct.c_int16(-47)
        output = 0x1480
        trace.write(output, words((distance.value, site.value)))
        answer = native(ruins, ct.byref(preferences), seer, oracle, x, y, pref_only,
                        ct.byref(seed), ct.byref(distance), ct.byref(site))
        trace.invoke(entry, (x, y, output, output + 2, pref_only), answer)
        trace.expect(output, words((distance.value, site.value)))
        trace.expect(EDITIONS[edition][-1], bytes(seed))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 320 AI ruin searches matched DOS returns, outputs and RNG state.")


def verify_items(research, edition, dosbox, native):
    if edition == "retail-2.10":
        entry, table, terrain = (0xd88, 0x152d), 0x217e, 0x3934
        digest = "e070341727feb46ca22f31a40f4f6024794ec164bb0b15ac3cd90427b5c46973"
    else:
        entry, table, terrain = (0, 0xc596), 0x187a, 0x2fc6
        digest = "a08e032545c27ec2eca96275a5c942e29755dcc2e546ab7f2fd09fe4e4f8719d"
    raw = (research / edition / EDITIONS[edition][0]).read_bytes()
    start = 16 * struct.unpack_from("<H", raw, 8)[0] + 16 * entry[0] + entry[1]
    if sha256(raw[start:start + 321]).hexdigest() != digest:
        raise ValueError(f"Unknown item search in {edition}")
    map_segment = VERSIONS[edition][4]
    trace, rng = Trace(), random.Random(32071)
    for case in range(240):
        trace.group = f"{edition} item {case}"
        items, block = (Item * 14)(), bytearray(14 * 30)
        terrain_table = [rng.randrange(8) for _ in range(128)]
        trace.write(terrain, words(terrain_table))
        for i, item in enumerate(items):
            item.x, item.y = 3 + 5 * i, (19 * i) % 156
            tile = rng.randrange(65536)
            item.terrain = terrain_table[tile & 127]
            item.state = 3 if case == 0 else rng.randrange(4)
            item.value = rng.randrange(-128, 128)
            struct.pack_into("<bB", block, i * 30 + 21, item.value, item.state)
            struct.pack_into("<hh", block, i * 30 + 26, item.x, item.y)
            trace.write(0x42 + 2 * (109 * item.y + item.x), words([tile]), map_segment)
        trace.write(table, block)
        x, y = rng.randrange(109), rng.randrange(156)
        allow = case % 2
        dist, item_id = ct.c_int16(-123), ct.c_int16(-47)
        trace.write(0x1480, words((dist.value, item_id.value)))
        result = native(items, x, y, allow, ct.byref(dist), ct.byref(item_id))
        trace.invoke(entry, (x, y, 0x1480, 0x1482, allow), result)
        trace.expect(0x1480, words((dist.value, item_id.value)))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 240 AI item searches matched DOS returns, distance and selected item.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", type=Path, required=True)
    parser.add_argument("--dosbox", type=Path, required=True)
    parser.add_argument("--library", type=Path, required=True)
    options = parser.parse_args()
    lib = ct.CDLL(str(options.library.resolve()))
    select = lib.w1_select_ai_ruin
    short_pointer = ct.POINTER(ct.c_int16)
    select.argtypes = (ct.POINTER(Ruin), ct.POINTER(Preferences), ct.c_int, ct.c_int, ct.c_int16, ct.c_int16,
                       ct.c_int, ct.POINTER(ct.c_uint32), short_pointer, short_pointer)
    select.restype = ct.c_int16
    item = lib.w1_select_ai_item
    item.argtypes = (ct.POINTER(Item), ct.c_int16, ct.c_int16, ct.c_int, short_pointer, short_pointer)
    item.restype = ct.c_int16
    for label in VERSIONS:
        verify(options.research, label, options.dosbox.resolve(), select)
        verify_items(options.research, label, options.dosbox.resolve(), item)
