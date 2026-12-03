"""Check which live DOS demo data the truce loop reads for item orders 204 through 213."""

import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT


EDITION = "demo-1.02"
ORDERS = tuple(range(204, 214))
ALIASES = tuple(0x3AA9 + 100 * order for order in ORDERS)
FONT_TABLE = 0x8AC2
DISPLAY = (0x1FAC, 0x16AE)
STRATEGY = (0x0FB6, 0x2748)


def check_aliases(trace, table):
    values = (255, 0, *(table[address - FONT_TABLE] for address in ALIASES[2:]))
    for address, value in zip(ALIASES, values):
        trace.expect(address, bytes([value]))
    trace.expect(FONT_TABLE, table)
    return values


def check_display_paths(research, dosbox, saved_board):
    packed = b"".join(
        (sum((color if mask & (1 << bit) else 0) << (2 * bit) for bit in range(8))).to_bytes(2, "big")
        for color in range(4) for mask in range(256)
    )
    cleared = bytes(len(packed))
    trace = Trace()
    trace.group = "DGROUP after CRT startup"
    check_aliases(trace, cleared)
    trace.group = "default EGA display"
    trace.command(10, *DISPLAY, 2, words([1]))
    check_aliases(trace, cleared)
    trace.group = "slot scan using a full save file"
    trace.write(0xA56E, b"\0")
    trace.command(10, 0, 0x008E, 0)
    trace.expect(0x8AAC, saved_board[:16])
    check_aliases(trace, cleared)

    for mode in (4, 8):
        trace.group = f"packed display {mode}"
        # Prefill the table to confirm the startup helper replaces every byte.
        trace.write(FONT_TABLE, b"\xaa" * len(packed))
        trace.command(10, *DISPLAY, 2, words([mode]))
        check_aliases(trace, packed)
    trace.group = "packed display data persists after EGA setup"
    trace.command(10, *DISPLAY, 2, words([1]))
    check_aliases(trace, packed)
    trace.execute(dosbox, research, EDITION, files={"WAR1.SAV": saved_board})
    return cleared, packed


def check_board(research, dosbox, save_data, active, rival, mode, table):
    load, _, file_name, *_ = LAYOUT[EDITION]
    army_segment, army_high = VERSIONS[EDITION][5:7]
    trace = Trace()
    trace.group = "original campaign display and save load"
    trace.command(10, *DISPLAY, 2, words([mode]))
    trace.write(file_name, b"BOARD.SAV\0")
    trace.invoke(load, [], 1)
    values = check_aliases(trace, table)

    trace.group = "prepare a mutual computer truce on the loaded board"
    for address, data in (
        (0x7378, words([active])),
        (0x7358, words([int(side == 7) for side in range(8)])),
        (0x7368, words([3] * 8)),
        (0x1A1E, words([1] * 8)),
        (0x17AA, words([13 if side == active else 12 if side == rival else 35 if side == 7 else 4
                       for side in range(8)])),
        (0xBEA0, words(rival if side == active else active if side == rival else -1 for side in range(8))),
        (EDITIONS[EDITION][-1], struct.pack("<I", 1)),
    ):
        trace.write(address, data)

    # Seed only the item orders under test. Using heroes exercises the order
    # cancellation branch without withdrawing other armies from the saved map.
    paired_orders = list(zip(ORDERS, values)) * 2
    # Early saves can have fewer than twenty units. Extend the allocated pool's
    # high-water mark only when a fixture must add rows to it.
    count = len(paired_orders)
    ensure_slots = b"\x83\x3e" + words([army_high]) + bytes([count]) + b"\x73\x06"
    ensure_slots += b"\xc7\x06" + words([army_high, count]) + b"\xcb"
    trace.write(0x520, ensure_slots)
    trace.command(10, 0xFFFF, 0x520, 0)
    size = ct.sizeof(Army)
    for index, (order, _) in enumerate(paired_orders):
        slot = index * size
        owner = active if index < len(ORDERS) else rival
        trace.write(slot, words([12, 23]), army_segment)
        trace.write(slot + Army.type.offset, bytes([15, owner]), army_segment)
        trace.write(slot + Army.destination_x.offset, words([order, 0]), army_segment)

    trace.group = f"truce between sides {active} and {rival} on display {mode}"
    # Suppress the timed caption, leaving every diplomacy and order read intact.
    trace.command(1, 0x0FB6, 0x51DE, 4, b"\xb8\x01\0\xcb")
    # Let the real strategy prologue dispatch the truce, then use its return
    # path before other orders can overwrite the result being checked.
    after_truce, return_path = 0x2764, 0x2E00
    jump = b"\xe9" + words([return_path - after_truce - 3])
    trace.command(1, STRATEGY[0], after_truce, len(jump), jump)
    trace.invoke(STRATEGY, [], 1)
    trace.expect(0xBEA0, words([-1] * 8))
    check_aliases(trace, table)
    for index, (order, owner_byte) in enumerate(paired_orders):
        opponent = rival if index < len(ORDERS) else active
        expected = -1 if owner_byte == opponent else order
        trace.expect(index * size + Army.destination_x.offset, words([expected]), army_segment)
    trace.execute(dosbox, research, EDITION, files={"BOARD.SAV": save_data})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument("saves", type=Path, nargs="+", help="original demo campaign save files")
    args = parser.parse_args()
    saves = [(path.name, path.read_bytes()) for path in args.saves]
    cleared, packed = check_display_paths(args.research, args.dosbox, saves[0][1])
    print("The original CRT startup, save scanner and display paths matched.", flush=True)
    for name, data in saves:
        for active, rival, mode, table in ((0, 3, 1, cleared), (3, 0, 1, cleared),
                                            (2, 5, 1, cleared), (0, 3, 4, packed), (3, 0, 8, packed)):
            check_board(args.research, args.dosbox, data, active, rival, mode, table)
        print(f"{name}: 100 item order outcomes matched across five original truces.", flush=True)


if __name__ == "__main__":
    main()
