"""Replay the original human-board Options command and retail dialog controls."""

import argparse
from pathlib import Path
import struct

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT
from compare_turns import setup_trace

RETAIL = "retail-2.10"
DEMO = "demo-1.02"
OPTIONS_PANEL = 0x1634
CONTROL_TABLE = 0x1A8A
ROSTER = 0xA05A
MODAL = 0x0B94
ACTIVE_CONTROLS = 0x9E74
BOARD_STATE = 0x0B8C


def write_entry(trace, entry, code):
    trace.command(1, *address(entry), len(code), code)


def prepare(research, dosbox, edition):
    image = (research / edition / EDITIONS[edition][0]).read_bytes()
    _, _, _, _, _, pool, _, _, ds = LAYOUT[edition]
    lookup = Trace()
    lookup.capture("pool", pool, 2)
    lookup.execute(dosbox, research, edition)
    base = int.from_bytes(lookup.captures["pool"], "little") - struct.unpack_from("<H", image, ds + pool)[0]
    trace = Trace()
    *_, keyboard = setup_trace(trace, edition, base, image)
    return trace, keyboard, image


def compare_demo(research, dosbox):
    trace, keyboard, _ = prepare(research, dosbox, DEMO)
    trace.write(0x958, words([1]))
    trace.write(0x20C8, bytes(2))
    trace.write(0x960, bytes(2))
    trace.capture("board controls", 0x9330, 2)
    for key in "oO":
        trace.group = f"demo key {key}"
        event(trace, keyboard, [ord(key), 0])
        trace.expect(0x960, bytes(2))
        trace.capture(key, 0x9330, 2)
    trace.execute(dosbox, research, DEMO)
    assert trace.captures["board controls"] == trace.captures["o"] == trace.captures["O"]
    print("Demo: O leaves the normal controls active.")


def prepare_retail_panel(research, dosbox):
    trace, keyboard, image = prepare(research, dosbox, RETAIL)
    # Keep the original keyboard and button dispatch, control table, option
    # palette selection, and dialog lifecycle. Replace only graphics calls.
    for entry in ("17f0:04c6", "17f0:0486", "169c:004c", "1888:0fca", "1312:0ed8",
                  "34b7:0370", "3587:0138", "34ef:0070", "1312:2016", "1a12:0214"):
        write_entry(trace, entry, b"\xb8\x01\x00\xcb")
    hook(trace, "3552:000c", """
        push bp; mov bp,sp; push si; mov si,[bp+8];
        mov ax,[si]; mov [0x582],ax;
        mov ax,[si+2]; mov [0x584],ax;
        mov ax,[si+4]; mov [0x586],ax;
        mov ax,[si+6]; mov [0x588],ax;
        mov ax,0x580; mov [0xae2e],ax;
        pop si; pop bp; .byte 0xcb
    """)
    seg, offset = address("1312:23b8")
    pos = struct.unpack_from("<H", image, 8)[0] * 16 + seg * 16 + offset
    write_entry(trace, "1312:23b8", image[pos:pos + 4])
    trace.write(BOARD_STATE, words([1]))
    trace.write(0x2A04, bytes(2))
    trace.write(MODAL, bytes(2))
    return trace, keyboard


def compare_retail(research, dosbox):
    trace, keyboard = prepare_retail_panel(research, dosbox)

    observe, intense, enhance = 0x208E, 0x2088, 0x209E
    human, difficulty, alive = 0x7E86, 0x7E96, 0x2322
    initial_humans = [0, 1, 0, 1, 0, 0, 1, 0]
    initial_levels = [2, 1, 0, 0, 3, 2, 2, 1]
    initial_observe = [0, 1, 1, 0, 0, 0, 0, 1]
    initial_enhance = [1, 0, 1, 0, 0, 1, 0, 0]
    alive_flags = [1, 1, 0, 1, 0, 1, 1, 1]
    for offset, values in ((observe, initial_observe), (enhance, initial_enhance), (alive, alive_flags),
                           (human, initial_humans), (difficulty, initial_levels), (intense, [0])):
        trace.write(offset, words(values))

    def expect_buttons(humans, observes, enhancements, combat):
        trace.expect(OPTIONS_PANEL + 22 * 1, words([0x6A, 0, 1, 1]))
        for i, is_alive in enumerate(alive_flags):
            is_human = humans[i] == 1
            can_observe = is_alive and not is_human
            buttons = ((2 + i, 0x43 + i, observes[i], can_observe),
                       (10 + i, 0x4B + i, is_human, is_alive),
                       (19 + i, 0x54 + i, enhancements[i], is_alive))
            for index, command, selected, enabled in buttons:
                trace.expect(OPTIONS_PANEL + 22 * index,
                             words([command, 0xE if enabled and selected else 0x10, enabled, 1]))
        trace.expect(OPTIONS_PANEL + 22 * 18, words([0x53, 0xE if combat else 0x10, 1, 1]))

    def button(command):
        event(trace, address("1312:11e0"), [command])

    trace.group = "retail open Options through O"
    event(trace, keyboard, [ord("O"), 0])
    trace.expect(MODAL, words([1]))
    trace.expect(0x582, words([22, 12, 332, 146]))
    trace.expect(ACTIVE_CONTROLS, words([CONTROL_TABLE]))
    trace.expect(CONTROL_TABLE, words([OPTIONS_PANEL, 0x1972, 0x1A66, 0x1A68]))
    trace.expect(ROSTER, words(3 if is_human else level
                               for is_human, level in zip(initial_humans, initial_levels)))
    expect_buttons(initial_humans, initial_observe, initial_enhance, 0)

    trace.group = "retail keyboard focus between Options controls"
    trace.write(0x9E70, words([2]))
    for key, focus in ((9, 10), (0x14D, 19), (0x150, 20), (0x148, 19), (0x10F, 10), (0x14B, 2)):
        event(trace, keyboard, [key, 0])
        trace.expect(0x9E70, words([focus]))

    trace.group = "retail immediate option changes through button dispatch"
    button(0x43)  # Observe first computer player.
    button(0x54)  # Enhance first player.
    button(0x55)  # Enhance a human player as well.
    button(0x53)  # Intense Combat.
    button(0x4B)  # First computer player becomes human.
    button(0x4C)  # Second player becomes computer at default difficulty.
    humans = [1, 0, *initial_humans[2:]]
    observes = [1, *initial_observe[1:]]
    enhancements = [0, 1, *initial_enhance[2:]]
    levels = [2, 3, *initial_levels[2:]]
    trace.expect(human, words(humans))
    trace.expect(difficulty, words(levels))
    trace.expect(observe, words(observes))
    trace.expect(enhance, words(enhancements))
    trace.expect(intense, words([1]))
    expect_buttons(humans, observes, enhancements, 1)

    trace.group = "retail toggle Player/Human back during the same visit"
    button(0x4B)
    humans[0] = 0
    trace.expect(human, words(humans))
    trace.expect(difficulty, words(levels))
    expect_buttons(humans, observes, enhancements, 1)

    trace.group = "retail Escape leaves the Options panel open"
    event(trace, keyboard, [27, 0])
    trace.expect(MODAL, words([1]))
    trace.expect(CONTROL_TABLE, words([OPTIONS_PANEL, 0x1972, 0x1A66, 0x1A68]))

    trace.group = "retail OK closes Options with all changes already applied"
    # The suppressed button painter would measure the text button on draw.
    trace.write(OPTIONS_PANEL + 22 + 12, words([32, 12]))
    trace.write(0x9E70, words([1]))
    trace.write(0x24A8, words([22 + 0x10B + 1, 12 + 0x84 + 1]))
    event(trace, keyboard, [13, 0])
    trace.expect(MODAL, bytes(2))
    trace.expect(CONTROL_TABLE, words([0xDA4, 0xE54, 0xFF0, 0xFEE]))
    trace.expect(human, words(humans))
    trace.expect(difficulty, words(levels))
    trace.expect(observe, words(observes))
    trace.expect(enhance, words(enhancements))
    trace.expect(intense, words([1]))
    trace.execute(dosbox, research, RETAIL)
    print("Retail: O, client geometry, 26 control states, keyboard focus, option changes, Escape and OK matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    compare_demo(args.research, args.dosbox)
    compare_retail(args.research, args.dosbox)


if __name__ == "__main__":
    main()
