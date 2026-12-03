"""Compare retail production map picks, route costs and invalid-order alerts."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_board_vector_review import (BUTTONS, CHOSEN_UNIT, CITY_TABLE, MODAL, PICK_DESTINATION, PLAYER, RETAIL,
                                         REVIEW_CITY, prepare_review)
from compare_city_orders import address, event
from compare_endgame import hook
from compare_gameplay import words
from compare_production import CityRoutes, I
from compare_saves import SavedGame


class Review(ct.Structure):
    _fields_ = [("active", ct.c_int), ("alert", ct.c_int), ("focus", ct.c_uint), ("notice", ct.c_int),
                ("city", I), ("target", I), ("displayed", I), ("selected", I),
                ("last_invalid", I), ("types", I*4), ("count", I), ("routes", CityRoutes)]


def compare(library, research, dosbox):
    lib = ct.CDLL(str(library))
    trace, keyboard = prepare_review(research, dosbox)
    hook(trace, "1224:0004", "inc word ptr [0x598]; .byte 0xcb")
    hook(trace, "34ef:0070", """
        push bp; mov bp,sp; push bx; mov bx,[bp+8];
        cmp word ptr [bx],600; jne done; cmp word ptr [bp+10],5; jne done;
        cmp word ptr [bp+12],2; jne done; mov ax,[bx+2]; mov [0x59a],ax;
        done: pop bx; pop bp; .byte 0xcb
    """)
    for choosing in (False, True):
        for distance, domestic, overlap, star in [
                (0, 0, False, False), (6, 0, False, False), (7, 0, False, False),
                (0, 3, False, False), (0, 4, False, False), (0, 5, False, False),
                (0, 0, True, False), (0, 0, True, True), (0, 4, True, True)]:
            if star and not choosing: continue
            game, panel = SavedGame(), Review()
            world = game.prod
            side, source, dest = 2, 79, 0
            world.player = side
            for i, city in enumerate(world.cities):
                city.x, city.y, city.owner = i, 70, 15
            origin, target = world.cities[source], world.cities[dest]
            origin.x, origin.y, origin.owner = 10, 10, side
            target.x, target.y, target.owner = (10 if overlap else 40), 10, side
            origin.unused26[0], origin.unused26[10], origin.cost[0] = 1, 4, 12
            origin.unused26[5], origin.cost[5] = 1, 20
            for i in range(1, 8):
                sender = world.cities[i]
                sender.owner = side if i <= domestic else 3
                sender.vector, sender.vx, sender.vy = 1, target.x, target.y
            # Treasury is the second word of the side's 20-byte player record.
            treasury = side*20+2
            struct.pack_into("<h", game.players, treasury, 100)
            trace.group = f"pick choosing={choosing} dx={distance} domestic={domestic} overlap={overlap} star={star}"
            trace.write(CITY_TABLE, bytes(world.cities))
            trace.write(PLAYER, words([side]))
            trace.write(0x20e0+20*side, words([100]))
            trace.write(0xacc8, bytes(2))
            trace.write(0xaf00, words([origin.x]))
            trace.write(0xaf04, words([origin.y]))
            trace.write(0xb8c, words([1]))
            trace.write(0x2a04, bytes(2))
            trace.write(MODAL, bytes(2))
            event(trace, keyboard, [ord("l"), 0])
            assert lib.w1_open_vector_review(ct.byref(panel), ct.byref(world), origin.x, origin.y)
            trace.expect(REVIEW_CITY, words([panel.city]))
            if not choosing and not overlap and distance == 0 and domestic == 0:
                for funds in (11, 12, 20):
                    trace.write(0x20e0+20*side, words([funds]))
                    struct.pack_into("<h", game.players, treasury, funds)
                    for slot in (-1, 2, 2, 3, 0, 2, 0, 2, 1, 3, -1):
                        trace.group = f"Production slot {slot}, gold {funds}"
                        trace.write(0x598, bytes(2))
                        panel.alert = 0
                        event(trace, address("200c:1072"), [slot])
                        lib.w1_select_vector_production_slot(ct.byref(panel), slot)
                        trace.expect(0x598, words([panel.alert]))
                        trace.expect(CHOSEN_UNIT, words([panel.selected]))
                        for index in (2, 3):
                            enabled = lib.w1_review_control_enabled(ct.byref(panel), ct.byref(game), 0x5b+index)
                            trace.expect(BUTTONS+22*index+4, words([1 if enabled else 2]))
                trace.write(0x20e0+20*side, words([100]))
                struct.pack_into("<h", game.players, treasury, 100)
                panel.alert = 0
            if choosing:
                event(trace, keyboard, [0x13f, 0])
                lib.w1_select_vector_production_slot(ct.byref(panel), 0)
                event(trace, address("1312:11e0"), [0x5e])
                lib.w1_apply_review_control(ct.byref(panel), ct.byref(game), 0x5e)
            trace.write(0x598, bytes(2))
            trace.write(0x59a, bytes(2))
            if star:
                # The star dispatches the destination coordinates back to the map picker.
                # At a shared location the descending scan chooses the source (slot 79).
                trace.write(0xa076, words([dest]))
                panel.target = dest
                event(trace, address("1312:11e0"), [0x61])
                lib.w1_apply_review_control(ct.byref(panel), ct.byref(game), 0x61)
            else:
                x, y = target.x + distance, target.y
                event(trace, address("200c:0ed8"), [x, y])
                lib.w1_pick_vector_dialog_city(ct.byref(panel), ct.byref(game), x, y)
            trace.expect(REVIEW_CITY, words([panel.city]))
            trace.expect(PICK_DESTINATION, words([panel.target >= 0]))
            trace.expect(0x598, words([panel.alert]))
            trace.expect(0x59a, words([(0, 165, 181)[panel.notice]]))
            trace.expect(0x20e0+20*side, bytes(game.players[treasury:treasury+2]))
            trace.expect(CITY_TABLE, bytes(world.cities))
            event(trace, address("1312:11e0"), [0x5c])
    trace.execute(dosbox, research, RETAIL)
    print("16 map and star selections and 33 roster inputs matched the retail executable, including treasury, controls and alert counts.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    compare(**{key: value.resolve() for key, value in vars(parser.parse_args()).items()})
