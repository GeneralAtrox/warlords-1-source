"""Replay production screen and AI orders and query the resulting city records in DOS."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_armies import I, VERSIONS
from compare_gameplay import Trace, words
from compare_production import Production, LAYOUT


def compare(edition, lib, research, dosbox):
    demo = int(edition == "demo-1.02")
    ai_order, query = ((0xfb6, 0x47ac), (0xfb6, 0x46e8)) if demo else ((0x19b2, 0x278), (0x19b2, 0x1b4))
    city_addr = LAYOUT[edition][2]
    player_addr = VERSIONS[edition][7]
    gold_addr = 0x17dc if demo else 0x20e0
    turns_addr = 0xa8f6 if demo else 0xb6d4
    trace, rng = Trace(), random.Random(4305)
    outcomes = set()
    for case in range(320):
        trace.group = f"{edition} production decision {case}"
        model = Production()
        model.player = (case // 5) % 8
        index = case % 80
        for i, c in enumerate(model.cities):
            c.x, c.y = 3+i, 10 + i // 8
        city = model.cities[index]
        ct.memmove(ct.addressof(city) + 24, rng.randbytes(76), 76)
        # City offsets 92/94/96 hold the three demo preference choices.
        for k, value in enumerate((1,5,9)):
            ct.memmove(ct.addressof(city) + 92 + 2*k, words([value]), 2)
        unit_type = case % 10
        preference = case % 4
        use_preference = demo and case % 2
        if use_preference:
            unit_type = (1,5,9,9)[preference]
        turn = (1,5,6,12)[(case // 5) % 4]
        vector = (case // 2) % 2
        destination = index if case % 3 == 0 else (index + 1) % 80
        enhanced = (case // 4) % 2
        cost = city.cost[unit_type]
        gold = I(cost + (-20,-1,0,1,29,30,31)[case % 7])
        trace.write(city_addr, bytes(model.cities))
        trace.write(player_addr, words([model.player]))
        trace.write(turns_addr, words([turn]))
        trace.write(0x1b6c if demo else 0x209e + 2*model.player, words([enhanced]))
        trace.write(gold_addr + model.player*20, bytes(gold))
        if not demo and case % 3 == 0:
            trace.write(0xa07c, words([index]))
            trace.write(0xa07a, words([1]))
            trace.write(0xa06c, words([unit_type]))
            target = destination if vector else -1
            lib.w1_set_production_order(ct.byref(model), index, unit_type, target, ct.byref(gold))
            trace.command(3, 0x100c, 0x13f4, 2, words([target]))
            trace.checks.append((trace.group + " production screen", None))
        else:
            type_arg = -1 if use_preference else unit_type
            result = lib.w1_set_ai_production_order(demo, ct.byref(model), index, preference, type_arg,
                                                     vector, destination, turn, enhanced, ct.byref(gold))
            args = ((model.player,index,preference,vector,destination,type_arg) if demo
                    else (index,vector,destination,type_arg))
            trace.invoke(ai_order, args, result)
            outcomes.add(result)
        trace.expect(gold_addr + model.player*20, bytes(gold))
        trace.expect(city_addr, bytes(model.cities))
        results = [I(-91) for _ in range(4)]
        trace.write(0x14a0, words([-91]*4))
        ok = lib.w1_get_city_production(ct.byref(model), index, *(ct.byref(v) for v in results))
        trace.invoke(query, (index,0x14a0,0x14a2,0x14a4,0x14a6), ok)
        trace.expect(0x14a0, words(v.value for v in results))
    assert outcomes == {0,1}
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 320 production orders and 320 city queries, {len(trace.checks)} return and memory checks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--research", type=Path, required=True)
    parser.add_argument("--dosbox", type=Path, required=True)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    pw, pi = ct.POINTER(Production), ct.POINTER(I)
    lib.w1_set_production_order.argtypes, lib.w1_set_production_order.restype = (pw,I,I,I,pi), None
    lib.w1_set_ai_production_order.argtypes, lib.w1_set_ai_production_order.restype = (ct.c_int,pw,I,I,I,ct.c_int,I,I,ct.c_int,pi), I
    lib.w1_get_city_production.argtypes, lib.w1_get_city_production.restype = (pw,I,pi,pi,pi,pi), I
    for version in LAYOUT:
        compare(version, lib, args.research.resolve(), args.dosbox.resolve())
