"""Check original command-bar hitboxes and the Deselect and Production callers."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_armies import Army, VERSIONS
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Orders
from compare_saves import SavedGame


def compare(lib, research, dosbox, edition):
    demo = edition == "demo-1.02"
    trace = Trace()
    descriptor = 0x1282 if demo else 0x1a8a
    trace.invoke(address("1000:4514" if demo else "155c:000e"), [], descriptor)
    trace.write(0x9330 if demo else 0x9e74, words([descriptor]))
    trace.write(0xa0c6 if demo else 0xae2e, words([0x710]))
    trace.write(0x710, bytes(6))
    graphics_only = (("1000:58e2", "1000:6d62", "1000:a756", "1000:9122",
                      "1fb6:6c00", "1fb6:b40c") if demo else
                     ("169c:004c", "16e8:1086", "1b90:0970", "1a12:0412",
                      "2d3c:00b8", "31e1:0042", "17f0:0006"))
    for entry in graphics_only:
        trace.command(1, *address(entry), 4, bytes.fromhex("b8 01 00 cb"))
    hit = address("1000:3d78" if demo else "1312:1bf8")
    observer = address("1000:3c8e" if demo else "1312:1b0e")
    pointer = 0x1ba2 if demo else 0x24a8
    rectangles = ((5, 43), (44, 83), (84, 101), (102, 117), (118, 133), (134, 149), (150, 165))
    pixels = 0
    for button, (top, bottom) in enumerate(rectangles, 1):
        event(trace, observer, [button, 0])
        for x in (369, 370, 405, 406):
            for y in (top-1, top, bottom-1, bottom):
                trace.group = f"button {button}, pointer {x},{y}"
                trace.write(pointer, words([x, y]))
                trace.invoke(hit, [], lib.w1_command_bar_button(x, y))
                pixels += 1
    dispatcher = address("1000:358a" if demo else "1312:11e0")
    army_segment, group, leader, slots = (VERSIONS[edition][i] for i in (5, 9, 11, 12))
    hero = 0xa546 if demo else 0xb2b6
    panel_segment = 0x878e if demo else 0x92ba
    units = (Army * 3)()
    for i, unit in enumerate(units):
        unit.x, unit.y, unit.owner, unit.flags = 10+i, 12, 1, 1
    unit_size = ct.sizeof(Army)
    trace.write(0, bytes(units), army_segment)
    for button in (1, 2):
        for selected in (False, True):
            for grouped in (0, 1):
                trace.group = f"button {button}, selected={selected}, grouped={grouped}"
                game, orders = SavedGame(), Orders()
                lib.w1_open_player_orders(ct.byref(orders), int(demo), ct.byref(game), None, None)
                orders.selection.group = grouped
                orders.selection.slot[0] = ct.pointer(units[1])
                orders.hero = ct.pointer(units[2])
                if selected:
                    orders.selection.leader = ct.pointer(units[1])
                    game.army_offset = unit_size
                    trace.command(0x10b, army_segment, leader, unit_size)
                else:
                    trace.write(leader, bytes(4))
                trace.write(group, words([grouped]))
                trace.write(slots, bytes(32))
                trace.command(0x10b, army_segment, slots, unit_size)
                trace.command(0x10b, army_segment, hero, 2*unit_size)
                trace.write(0xbc14, words([4]), panel_segment)
                event(trace, dispatcher, [button])
                lib.w1_deselect_player_army(ct.byref(orders))
                assert not orders.selection.leader and not game.army_offset
                assert orders.selection.group == grouped
                assert ct.addressof(orders.selection.slot[0].contents) == ct.addressof(units[1])
                assert ct.addressof(orders.hero.contents) == ct.addressof(units[2])
                trace.expect(leader, bytes(4))
                trace.expect(group, words([grouped]))
                trace.expect_pool_pointers(slots, army_segment, [unit_size]+[None]*7)
                trace.expect_pool_pointers(hero, army_segment, [2*unit_size])
                trace.expect(0xbc14, words([7 if button == 2 else 999 if selected else 4]), panel_segment)
                trace.expect(0, bytes(units), army_segment)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: {pixels} button boundaries and eight original command dispatch cases matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        compare(library, args.research, args.dosbox, edition)
