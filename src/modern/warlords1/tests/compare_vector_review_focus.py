"""Compare retail Production focus movement from every button in both layouts."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_board_vector_review import BUTTONS, MODAL, RETAIL, load_board, prepare_review
from compare_city_orders import address, event
from compare_gameplay import words


def compare(library, research, dosbox, save):
    lib = ct.CDLL(str(library))
    lib.w1_next_review_focus.argtypes = [ct.c_uint, ct.c_uint, ct.c_int]
    lib.w1_next_review_focus.restype = ct.c_uint
    trace, keyboard = prepare_review(research, dosbox)
    load_board(trace, RETAIL)
    trace.write(0xb8c, words([1]))
    trace.write(0x2a04, bytes(2))
    trace.write(MODAL, bytes(2))
    event(trace, keyboard, [ord("l"), 0])
    trace.expect(MODAL, words([1]))
    focus = 0x9e70
    checks = 0
    for mode in ("initial", "unit", "destination"):
        if mode == "unit":
            event(trace, keyboard, [0x13f, 0])
        elif mode == "destination":
            event(trace, address("1312:11e0"), [0x5e])
            trace.expect(focus, words([6]))
        choosing = mode == "destination"
        for i in range(1, 15):
            visible = lib.w1_review_button_visible(0x5b+i, choosing)
            trace.expect(BUTTONS + 22*i + 6, words([visible]))
        for start in range(15):
            for key in (9, 0x10f, 0x14b, 0x14d, 0x148, 0x150):
                trace.group = f"{mode} focus {start} key {key:x}"
                trace.write(focus, words([start]))
                event(trace, keyboard, [key, 0])
                result = lib.w1_next_review_focus(start+0x5b if start else 0, key, choosing)
                trace.expect(focus, words([result-0x5b if result else 0]))
                checks += 1
    trace.execute(dosbox, research, RETAIL, files={"BOARD.SAV": save.read_bytes()})
    print(f"{checks} Production focus movements and 42 button visibility flags matched retail DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox", "save"):
        parser.add_argument(name, type=Path)
    compare(**{key: value.resolve() for key, value in vars(parser.parse_args()).items()})
