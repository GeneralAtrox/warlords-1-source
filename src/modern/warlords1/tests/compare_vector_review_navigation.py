"""Compare city browsing and linked route rows in the retail Production dialog."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_board_vector_review import (CHOSEN_UNIT, CITY_TABLE, DESTINATION_CITY, MODAL,
                                         PICK_DESTINATION, PLAYER, RETAIL, REVIEW_CITY, prepare_review)
from compare_city_orders import address, event
from compare_gameplay import words
from compare_saves import SavedGame
from compare_vector_review_picks import Review


def compare(library, research, dosbox):
    lib = ct.CDLL(str(library))
    trace, keyboard = prepare_review(research, dosbox)
    actions = 0
    for single, steps in [
            (True, [0x63, 0x64, 0x5e, 0x5f, 0x60, 0x63, 0x64]),
            (False, [0x63, 0x64, 0x64, 0x63]),
            (False, [0x5e, 0x5f, 0x60, 0x60, 0x5f]),
            (False, [0x69, 0x69]),
            *((False, [control, 0x69]) for control in range(0x65, 0x69))]:
        game, panel = SavedGame(), Review()
        world, side = game.prod, 2
        world.player = side
        for i, city in enumerate(world.cities):
            city.x, city.y, city.owner = i, 20, 15
            city.unused26[0] = city.remaining = 1
        origin = world.cities[79]
        origin.owner = side
        if not single:
            origin.vector, origin.vx, origin.vy = 1, 0, 20
            for i in (0, 2, 59, 77):
                city = world.cities[i]
                city.owner = side if i != 77 else 3
                city.vector, city.vx, city.vy = 1, 79, 20
        trace.write(CITY_TABLE, bytes(world.cities))
        trace.write(PLAYER, words([side]))
        trace.write(0xacc8, bytes(2))
        trace.write(0x20e0+20*side, words([100]))
        struct.pack_into("<h", game.players, side*20+2, 100)
        trace.write(0xaf00, words([origin.x]))
        trace.write(0xaf04, words([origin.y]))
        trace.write(0xb8c, words([1]))
        trace.write(0x2a04, bytes(2))
        trace.write(MODAL, bytes(2))
        event(trace, keyboard, [ord("l"), 0])
        assert lib.w1_open_vector_review(ct.byref(panel), ct.byref(world), origin.x, origin.y)
        event(trace, keyboard, [0x13f, 0])
        lib.w1_select_vector_production_slot(ct.byref(panel), 0)
        for step in steps:
            trace.group = f"single={single}, controls={steps}, action={actions}, button={step:#x}"
            assert lib.w1_review_control_enabled(ct.byref(panel), ct.byref(game), step)
            event(trace, address("1312:11e0"), [step])
            lib.w1_apply_review_control(ct.byref(panel), ct.byref(game), step)
            trace.expect(REVIEW_CITY, words([panel.city]))
            trace.expect(CHOSEN_UNIT, words([panel.selected]))
            trace.expect(PICK_DESTINATION, words([panel.target >= 0]))
            if panel.target >= 0:
                trace.expect(DESTINATION_CITY, words([panel.target]))
            trace.expect(0xa08e, words([panel.routes.destination]))
            trace.expect(0xa09a, bytes(panel.routes.sources))
            actions += 1
        trace.expect(CITY_TABLE, bytes(world.cities))
        trace.expect(0x20e0+20*side, words([100]))
        event(trace, address("1312:11e0"), [0x5c])
    trace.execute(dosbox, research, RETAIL)
    print(f"{actions} retail navigation actions matched across single-city, linked-route and wraparound cases.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    compare(**{key: value.resolve() for key, value in vars(parser.parse_args()).items()})
