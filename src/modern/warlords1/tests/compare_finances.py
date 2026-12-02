"""Compare treasury settlement with the two original DOS turn routines."""
import argparse
import ctypes as ct
import hashlib
from pathlib import Path
import random

from compare_armies import Army, I
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import LAYOUT as PRODUCTION
from compare_saves import FIXTURE_HASH, LAYOUT as SAVES, SavedGame, fresh_state


# Function addresses relative to the load segment, then original DGROUP locations.
FINANCES = {
    "retail-2.10": ((0x1e41, 0x01de), (0x1e41, 0x0186), (0x0312, 0x2016),
                    0x20be, 0x20ce, 0x20de, 0x7e86, 0x7ea6, 0x6c4c),
    "demo-1.02": ((0x0fb6, 0x7dda), (0x0fb6, 0x7d82), (0, 0x4086),
                  0x17ba, 0x17ca, 0x17da, 0x7358, 0x7378, 0x60b6),
}
Notice = ct.CFUNCTYPE(None, ct.c_void_p)


def compare(lib, edition, research, dosbox):
    recalc, settle, popup, upkeep, income, players, human, current, text_id = FINANCES[edition]
    read, _, filename, _, _, army_segment, _, high_water, _ = SAVES[edition]
    city_addr = PRODUCTION[edition][2]
    rng = random.Random(287122)
    trace = Trace()
    # The original calls a blocking popup. Record its argument and call count
    # in the test driver's DGROUP scratch space, then return to the real caller.
    trace.command(1, *popup, 15, bytes.fromhex("55 89 e5 8b 46 06 a3 a2 14 ff 06 a0 14 5d cb"))
    files = {}
    cases = 81 if edition == "retail-2.10" else 80
    saw_notice = saw_silent = False
    for case in range(cases):
        trace.group = f"{edition} finance case {case}"
        state = SavedGame()
        pool = (Army * 2000)()
        state.prod.pool = pool
        side = case % 8
        if case == 80:
            fixture = research.parent / "references/fixtures/retail-2.10-turn-1/WAR1.SAV"
            files["TURN.SAV"] = fixture.read_bytes()
            if hashlib.sha256(files["TURN.SAV"]).hexdigest() != FIXTURE_HASH:
                raise ValueError("Unexpected original turn-one fixture")
            image = (research / edition / EDITIONS[edition][0]).read_bytes()
            state, pool, tiles = fresh_state(rng, edition, image)
            trace.write(city_addr, bytes(state.prod.cities))
            assert lib.w1_test_load(bytes(fixture), 0, ct.byref(state)) == 1
            trace.write(filename, b"TURN.SAV\0")
            trace.invoke(read, (), 1)
            side = state.prod.player
        else:
            state.prod.player = side
            state.prod.high = (0, 1, 9, 2000, 80)[case % 5]
            for unit in pool[:state.prod.high]:
                unit.owner = rng.choice((-1, side, side, (side + 1) % 8))
                unit.upkeep = rng.choice((-128, -1, 0, 3, 8, 127))
            for city in state.prod.cities:
                city.owner = rng.choice((15, side, (side + 1) % 8))
                city.income = rng.choice((-32768, 32767, 15, 25, 35, 0))
            state.prod.upkeep[:] = [rng.randrange(-32000, 32000) for _ in range(8)]
            state.income[:] = [rng.randrange(-32000, 32000) for _ in range(8)]
            state.players[:] = rng.randbytes(160)
            ct.cast(ct.byref(state.players, side * 20 + 2), ct.POINTER(I))[0] = (0, 1, 29999, 30000, 32767)[case % 5]
            state.dip.human[side] = (case // 3) % 3
            trace.write(0, bytes(pool)[:24 * state.prod.high], army_segment)
            trace.write(high_water, words([state.prod.high]))
            trace.write(city_addr, bytes(state.prod.cities))
            trace.write(current, words([side]))
            trace.write(players, bytes(state.players))
            trace.write(upkeep, bytes(state.prod.upkeep))
            trace.write(income, bytes(state.income))
            trace.write(human, bytes(state.dip.human))
        # Exercise an arbitrary side independently of the current player.
        other_side = (side + case // 8) % 8
        lib.w1_recalculate_side_finances(ct.byref(state), other_side)
        trace.command(10, *recalc, 2, words([other_side]))
        trace.expect(upkeep, bytes(state.prod.upkeep))
        trace.expect(income, bytes(state.income))
        notices = []
        notify = Notice(lambda _: notices.append(1))
        trace.write(0x14a0, bytes(4))
        accepted = lib.w1_settle_turn_treasury(ct.byref(state), notify, None)
        trace.invoke(settle, (), accepted)
        trace.expect(0x14a0, words((len(notices), text_id if notices else 0)))
        trace.expect(players, bytes(state.players))
        trace.expect(upkeep, bytes(state.prod.upkeep))
        trace.expect(income, bytes(state.income))
        saw_notice |= bool(notices)
        saw_silent |= not notices
    assert saw_notice and saw_silent
    trace.execute(dosbox, research, edition, files=files)
    print(f"{edition}: {cases} side budgets and {cases} settlements, {len(trace.checks)} original comparisons.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--research", type=Path, required=True)
    parser.add_argument("--dosbox", type=Path, required=True)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    state_ptr = ct.POINTER(SavedGame)
    lib.w1_recalculate_side_finances.argtypes, lib.w1_recalculate_side_finances.restype = (state_ptr, I), None
    lib.w1_settle_turn_treasury.argtypes, lib.w1_settle_turn_treasury.restype = (state_ptr, Notice, ct.c_void_p), I
    lib.w1_test_load.argtypes, lib.w1_test_load.restype = (ct.c_char_p, ct.c_int, state_ptr), I
    for version in FINANCES:
        compare(lib, version, args.research.resolve(), args.dosbox.resolve())
