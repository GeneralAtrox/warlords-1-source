"""Use the original Alt+C menu to disband armies and confirm a tower build."""

import argparse
from pathlib import Path
import struct

from compare_armies import Army, VERSIONS
from compare_board_options import DEMO, RETAIL, prepare, prepare_retail_panel, write_entry
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import words
from compare_settings_menu_route import prepare_menu


def compare(research, dosbox, edition):
    demo = edition == DEMO
    if demo:
        trace, keyboard, image = prepare(research, dosbox, DEMO)
        paint, dispatcher, button = "1000:4c82", "1fb6:5d2e", "1000:358a"
        modal, active_controls, controls, command_segment = 0x960, 0x9330, 0x1282, 0x878E
        confirm_table = (0xE16, 0x121E, 0x123A, 0x123C)
        default_table = (0xB36, 0xBE6, 0xD7A, 0xD78)
        warning, caption = "1000:4086", 0x39D4
        display = ("1000:7222", "1000:71e2", "1000:58e2", "1000:3286", "1000:868e",
                   "1000:8f24", "1fb6:e386", "1fb6:ee4e", "1fb6:6c00", "1000:a756")
        hook(trace, "1fb6:e9d2", "mov ax,0x580; .byte 0xcb")
    else:
        trace, keyboard = prepare_retail_panel(research, dosbox)
        image = (research / edition / EDITIONS[edition][0]).read_bytes()
        paint, dispatcher, button = "1583:057c", "2c5c:000c", "1312:11e0"
        modal, active_controls, controls, command_segment = 0xB94, 0x9E74, 0x1A8A, 0x92B8
        confirm_table = (0x108C, 0x1972, 0x1A36, 0x1A38)
        default_table = (0xDA4, 0xE54, 0xFF0, 0xFEE)
        warning, caption = "1312:2016", 0x4552
        display = ("2d3c:00b8", "1b90:0970")
    _, _, _, _, map_segment, pool, high, player, upkeep, group, _, selected, members, _ = VERSIONS[edition]
    state = prepare_menu(trace, demo)
    for target in display:
        hook(trace, target, ".byte 0xcb")
    hook(trace, warning, "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x714],ax; pop bp; .byte 0xcb")
    hook(trace, paint, f"""
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x712],ax;
        mov word ptr [{state+0x34:#x}],2; mov word ptr [{state+0x36:#x}],12;
        mov word ptr [{state+0x38:#x}],22;
        pop bp; .byte 0xcb
    """)
    dialog = "1000:413e" if demo else "1312:20d8"
    patch = (dispatcher, dialog) + (("1000:441e", "1000:33fa", "1000:3c8e") if demo else ())
    for entry in patch:
        seg, off = address(entry)
        file_offset = 16 * struct.unpack_from("<H", image, 8)[0] + 16 * seg + off
        write_entry(trace, entry, image[file_offset:file_offset + (5 if entry == dialog else 4)])

    hero, troop = Army(), Army()
    hero.type, troop.type = 15, 4
    hero.x = troop.x = 20
    hero.y = troop.y = 20
    hero.moves, troop.moves, hero.upkeep, troop.upkeep = 11, 9, 6, 4
    troop.destination_x, troop.destination_y = 25, 25
    deleted = Army.from_buffer_copy(bytes(troop))
    deleted.x = deleted.y = deleted.destination_x = deleted.destination_y = -1
    deleted.type = deleted.owner = -1
    deleted.moves = 0
    for label, slot, grouped, answer in (
        ("no army", None, False, None),
        ("protected hero", 0, False, None),
        ("decline a single troop", 1, False, 49),
        ("accept a single troop", 1, False, 48),
        ("accept a group with a hero and troop", 0, True, 48),
    ):
        trace.group = f"{edition} Alt+C menu Disband with {label}"
        trace.write(0x710, words([0x730, 0, 0]))
        trace.write(0x730, words([0x150, 0x150, 13, 13]))
        trace.write(state + 0x2A, words([0, 1]))
        trace.write(modal, words([0, 0]))
        trace.write(0xBC12, words([0]), command_segment)
        trace.write(0, bytes(hero) + bytes(troop), pool)
        trace.write(high, words([2]))
        trace.write(player, words([0]))
        trace.write(upkeep, words([10]))
        trace.write(group, words([int(grouped)]))
        trace.write(selected, bytes(4))
        trace.write(members, bytes(32))
        if slot is not None:
            trace.command(0x10B, pool, selected, slot * 24)
        if grouped:
            trace.command(0x10B, pool, members, 0)
            trace.command(0x10B, pool, members + 7 * 4, 24)
        event(trace, keyboard, [0x12E, 1])
        trace.expect(0x710, words([0x736, 2]))
        trace.expect(state + 0x2A, words([2, 3]))
        trace.expect(0xBC12, words([0x1D]), command_segment)
        trace.invoke(address(dispatcher), [], 1)
        trace.expect(0xBC12, words([0]), command_segment)
        trace.expect(0x714, words([caption if slot == 0 and not grouped else 0]))
        trace.expect(modal, words([int(answer is not None)]))
        if answer is not None:
            trace.expect(active_controls, words([controls]))
            trace.expect(controls, words(confirm_table))
            trace.expect(confirm_table[0] + 22, words([48]))
            trace.expect(confirm_table[0] + 44, words([49]))
            event(trace, address(button), [answer])
            trace.expect(modal, words([0]))
            trace.expect(controls, words(default_table))
        trace.expect(0, bytes(hero) + bytes(deleted if answer == 48 else troop), pool)
        trace.expect(upkeep, words([6 if answer == 48 else 10]))
        trace.expect(group, words([0]))
        trace.expect_pool_pointers(selected, pool, [None if slot is None or answer == 48 else slot * 24])
    if demo:
        build_panel, build_table, quote, terrain, gold, success = (
            "1000:7f60", (0xDD4, 0x121E, 0x1246, 0x1248), 0x9530, 0x2FC6, 0x17DC, 0x3A77)
    else:
        build_panel, build_table, quote, terrain, gold, success = (
            "1888:0878", (0x104A, 0x1972, 0x1A42, 0x1A44), 0xA338, 0x3934, 0x20E0, 0x4619)
    hook(trace, build_panel, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x716],ax;
        mov ax,[bp+10]; mov [0x718],ax; pop bp; .byte 0xcb
    """)
    tile = 0x42 + (20 * 109 + 20) * 2
    trace.write(terrain + 20, words([7]))
    for label, available_gold, answer in (
        ("quote declined", 150, 47), ("quote accepted", 150, 46),
    ):
        trace.group = f"{edition} Alt+C menu Build with {label}"
        trace.write(0x710, words([0x730, 0, 0, 0, 0]))
        trace.write(0x730, words([13]))
        trace.write(state + 0x2A, words([0, 1]))
        trace.write(state + 0x28, words([1]))
        trace.write(modal, words([0, 0]))
        trace.write(0xBC12, words([0]), command_segment)
        trace.write(0, bytes(troop), pool)
        trace.write(high, words([1]))
        trace.write(player, words([0]))
        trace.write(group, words([0]))
        trace.write(tile, words([0x080A]), map_segment)
        trace.write(gold, words([available_gold]))
        trace.command(0x10B, pool, selected, 0)
        event(trace, keyboard, [0x12E, 1])
        trace.expect(0x710, words([0x732, 2]))
        trace.expect(state + 0x2A, words([2, 1]))
        trace.expect(0xBC12, words([0x0D]), command_segment)
        trace.invoke(address(dispatcher), [], 1)
        trace.expect(0xBC12, words([0]), command_segment)
        trace.expect(0x716, words([7, 100]))
        trace.expect(quote, words([100]))
        trace.expect(modal, words([1]))
        trace.expect(active_controls, words([controls]))
        trace.expect(controls, words(build_table))
        trace.expect(build_table[0] + 22, words([46]))
        trace.expect(build_table[0] + 44, words([47]))
        event(trace, address(button), [answer])
        trace.expect(modal, words([0]))
        trace.expect(controls, words(default_table))
        trace.expect(tile, words([0x0802 if answer == 46 else 0x080A]), map_segment)
        trace.expect(gold, words([50 if answer == 46 else available_gold]))
        trace.expect(0x714, words([success if answer == 46 else 0]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original Disband and Build menu routes and confirmation outcomes matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
