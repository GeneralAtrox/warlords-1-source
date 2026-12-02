"""Compare human hero item menus with the original DOS list builders and selection callbacks."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_armies import Army
from compare_gameplay import Trace, words
from compare_inventory import LAYOUT, World


# Original entry points use differences from Ghidra's 1000h load segment.
MENUS = {
    "retail-2.10": {
        "open": ((0x1cad, 0x6bc), (0x1cad, 0x7c0), (0x1cad, 0x87e)),
        "dispatch": (0x1e03, 0x38c), "mode": 0xb32c, "hero": 0xb2b6, "leader": 0xb2e2,
        "display": ((0x1d3c, 0x83a), (0x312, 0x20d8), (0x312, 0x2016),
                    (0x1d3c, 0xb8), (0xa12, 0x412)),
    },
    "demo-1.02": {
        "open": ((0xfb6, 0x6914), (0xfb6, 0x6a18), (0xfb6, 0x6ad6)),
        "dispatch": (0xfb6, 0x7ba8), "mode": 0xa5b2, "hero": 0xa546, "leader": 0xa56a,
        "display": ((0xfb6, 0x73cc), (0, 0x413e), (0, 0x4086), (0xfb6, 0x6c00), (0, 0x9122)),
    },
}


def original_menus(trace, edition):
    entries = MENUS[edition]
    for segment, offset in entries["display"]:
        trace.command(1, segment, offset, 4, bytes.fromhex("b8 01 00 cb"))
    return entries


def replay(lib, edition, research, dosbox):
    trace = Trace()
    entries = original_menus(trace, edition)
    _, _, items, _, count, ids, names, _, _, high, segment = LAYOUT[edition]
    rng = random.Random(914)
    choices = 0
    for case in range(180):
        request = 3 + case % 3
        case_kind = case // 3 % 10
        pool = (Army * 2000)()
        index = (0, 1, 7, 1999)[case // 3 % 4]
        limit = index if case_kind == 7 else index + 1
        hero = pool[index]
        hero.x, hero.y, hero.type = rng.randrange(109), rng.randrange(156), 15
        inventory = World()
        for i, item in enumerate(inventory.items):
            item.name = f"item {i}".encode()
            item.carrier = index if case_kind != 7 else -1
            item.location = (1, 3, 2)[(i + case) % 3] if case_kind < 8 else (1 if request == 3 else 3)
            item.x, item.y = hero.x, hero.y
            if case_kind == 2 or (case_kind < 8 and i % 4 == 2):
                item.x += 1
                item.carrier = 1234
        trace.group = f"mode {request} case {case} hero slot {index} limit {limit}"
        trace.write(items, bytes(inventory.items))
        trace.write(count, words([0]))
        trace.write(ids, bytes(100))
        trace.write(names, bytes(100))
        trace.write(high, words([limit]))
        trace.write(index * 24, bytes(hero), segment)
        trace.write(entries["mode"], words([0]))
        for pointer, present in (("hero", case_kind != 0), ("leader", case_kind != 1)):
            if present:
                trace.command(0x10b, segment, entries[pointer], 24 * index)
            else:
                trace.write(entries[pointer], bytes(4))
        mode = ct.c_int(0)
        answer = lib.w1_open_hero_item_menu(ct.byref(inventory), ct.byref(mode), request, pool, limit,
                                           ct.byref(hero) if case_kind != 1 else None,
                                           ct.byref(hero) if case_kind != 0 else None)
        trace.invoke(entries["open"][request - 3], [], answer)
        trace.expect(entries["mode"], words([mode.value]))
        expected = inventory.objects
        trace.expect(count, words([expected.count]))
        trace.expect(ids, bytes(expected.ids))
        trace.expect(names, words(items + i * 30 for i in expected.ids[:expected.count]) +
                     bytes((50 - expected.count) * 2))
        if answer and expected.count:
            row = (case // 6) % expected.count
            assert lib.w1_choose_hero_item(ct.byref(inventory), ct.byref(mode), row, pool, limit, ct.byref(hero))
            trace.command(10, *entries["dispatch"], 2, words([row]))
            choices += 1
        trace.expect(items, bytes(inventory.items))
        trace.expect(index * 24, bytes(hero), segment)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 180 original hero menus, {choices} selections, {len(trace.checks)} checks matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--research", required=True, type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for edition in MENUS:
        replay(lib, edition, args.research.resolve(), args.dosbox.resolve())
