"""Check whether the original Settings menu reaches the Stack, Heroes and Options panels."""

import argparse
from pathlib import Path

from compare_armies import Army
from compare_board_options import ACTIVE_CONTROLS, CONTROL_TABLE, DEMO, MODAL, RETAIL, prepare, prepare_retail_panel
from compare_city_orders import address, event
from compare_endgame import hook
from compare_gameplay import words


def prepare_menu(trace, demo):
    if demo:
        initializer, menu, heading_count, state = "1000:57d2", 0x1688, 6, 0x933A
        allocate, reset, poll, refresh = "2fac:18ee", "2fac:203e", "1fb6:da24", "1fb6:e790"
        helpers = ("1000:4c82", "1000:515a", "1000:55aa", "1000:5246", refresh)
        screen_ptr, control_mode = 0x7DDC, 0x958
    else:
        initializer, menu, heading_count, state = "1583:10cc", 0x1F50, 7, 0x9E7E
        allocate, reset, poll, refresh = "3845:029e", "3845:09f2", "3457:000e", "352b:003a"
        helpers = ("1583:0a54", "1583:0ea4", "1583:0b40", refresh)
        screen_ptr, control_mode = 0x8916, 0xB8C
    for helper in (*helpers, reset):
        hook(trace, helper, ".byte 0xcb")
    hook(trace, allocate, "mov ax,1; .byte 0xcb")
    hook(trace, poll, """
        push bp; mov bp,sp; push bx; push si; mov bx,[bp+10]; mov si,[0x710];
        mov word ptr [bx],7; mov ax,[si]; mov [bx+2],ax;
        add si,2; mov [0x710],si; pop si; pop bx; pop bp; .byte 0xcb
    """)
    trace.write(screen_ptr, words([0x760]))
    trace.write(0x764, words([630]))
    event(trace, address(initializer), [menu])
    trace.expect(menu + 4, words([heading_count, 22 if demo else 27, state]))
    trace.write(control_mode, words([1]))
    return state


def compare_heading_navigation(research, dosbox, edition):
    demo = edition == DEMO
    trace, _, _ = prepare(research, dosbox, edition)
    state = prepare_menu(trace, demo)
    menu = 0x1688 if demo else 0x1f50
    shortcut = address("1000:475a" if demo else "1583:0054")
    headings = [(0x11e, "?"), (0x122, 0x118), (0x12e, "b"), (0x113, "a"), (0x123, "d")]
    if not demo:
        headings.append((0x12f, "m"))
    headings.append((0x114, 0x112))
    hook(trace, "1000:1ddc" if demo else "1224:0004", ".byte 0xcb")
    hook(trace, "1000:4c82" if demo else "1583:057c", ".byte 0xcb")
    for index, (accelerator, _) in enumerate(headings):
        for step, arrow in ((-1, 0x14b), (1, 0x14d)):
            target = min(max(0, index + step), len(headings) - 1)
            command = headings[target][1]
            trace.group = f"{edition} heading {index} to {target}"
            trace.write(state + 0x2a, words([0xffff, 1]))
            trace.write(0x710, words([0x730]))
            trace.write(0x730, words([arrow, 13]))
            trace.write(0x780, words([accelerator]))
            event(trace, shortcut, [menu, 0x780])
            trace.expect(0x780, words([ord(command) if isinstance(command, str) else command]))
            trace.expect(state + 0x2a, words([target, 1]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: verified both directions from each of {len(headings)} original headings.")


def compare_demo(research, dosbox):
    trace, keyboard, _ = prepare(research, dosbox, DEMO)
    state = prepare_menu(trace, True)
    trace.group = "demo Alt+V does not enter the retail menu"
    trace.write(0x960, words([0, 0]))
    trace.write(0x710, words([0x730]))
    trace.write(0x730, words([13]))
    trace.capture("demo board controls before", 0x9330, 2)
    event(trace, keyboard, [0x12F, 1])
    trace.expect(0x710, words([0x730]))
    trace.expect(0x960, words([0]))
    trace.expect(state + 0x2A, words([5, 1]))
    trace.capture("demo board controls after", 0x9330, 2)
    trace.execute(dosbox, research, DEMO)
    assert trace.captures["demo board controls before"] == trace.captures["demo board controls after"]
    print("Demo: original board menu has no Alt+V Settings heading.")


def prepare_settings_menu(trace):
    state = prepare_menu(trace, False)
    hook(trace, "1583:057c", f"""
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x712],ax;
        mov word ptr [{state+0x34:#x}],2; mov word ptr [{state+0x36:#x}],12;
        mov word ptr [{state+0x38:#x}],22; mov word ptr [{state+0x3a:#x}],32;
        mov word ptr [{state+0x3c:#x}],42;
        pop bp; .byte 0xcb
    """)
    return state


def compare_retail(research, dosbox):
    trace, keyboard = prepare_retail_panel(research, dosbox)
    state = prepare_settings_menu(trace)
    hook(trace, "1224:0004", "inc word ptr [0x714]; .byte 0xcb")
    hook(trace, "1b90:0970", ".byte 0xcb")
    hook(trace, "2b32:09c2", "inc word ptr [0x716]; .byte 0xcb")
    hook(trace, "200c:1662", "inc word ptr [0x718]; .byte 0xcb")
    hook(trace, "200c:2414", "inc word ptr [0x71a]; .byte 0xcb")
    for row, label, count, kind, owner, selected, expected, descriptor in (
        (1, "Stack with no selected army", 0, 15, 0, False, (1, 0, 0, 0), None),
        (1, "Stack with a selected army", 1, 4, 0, True, (0, 1, 0, 0), (0x1558, 0x1972, 0x1A62, 0x1A64)),
        (3, "Heroes without a hero", 0, 15, 0, False, (1, 0, 0, 0), None),
        (3, "Heroes with an owned hero", 1, 15, 0, False, (0, 0, 1, 0), (0x1980, 0x1A04, 0x1A20, 0x1A22)),
        (3, "Heroes with a foreign hero", 1, 15, 1, False, (1, 0, 0, 0), None),
        (3, "Heroes with an ordinary army", 1, 4, 0, False, (1, 0, 0, 0), None),
        (5, "Options", 0, 15, 0, False, (0, 0, 0, 1), (0x1634, 0x1972, 0x1A66, 0x1A68)),
    ):
        trace.group = f"retail Alt+V Settings row {row}, {label}"
        trace.write(0x710, words([0x730, 0, 0, 0, 0, 0]))
        trace.write(0x730, words([0x150] * (row - 1) + [13, 13]))
        trace.write(state + 0x2A, words([0, 1]))
        trace.write(MODAL, words([0, 0]))
        trace.write(0xACC8, words([count]))
        trace.write(0x7EA6, words([0]))
        unit = Army()
        unit.type, unit.owner, unit.x, unit.y = kind, owner, 20, 20
        trace.write(0, bytes(unit), 0x9358)
        if selected:
            trace.command(0x10B, 0x9358, 0xB2E2, 0)
        else:
            trace.write(0xB2E2, bytes(4))
        event(trace, keyboard, [0x12F, 1])
        trace.expect(0x710, words([0x730 + 2 * row, 5, *expected]))
        trace.expect(state + 0x2A, words([5, row]))
        trace.expect(MODAL, words([int(descriptor is not None)]))
        if descriptor is not None:
            trace.expect(ACTIVE_CONTROLS, words([CONTROL_TABLE]))
            trace.expect(CONTROL_TABLE, words(descriptor))
            event(trace, address("1312:23b8"), [1])
            trace.expect(MODAL, words([0]))
            trace.expect(CONTROL_TABLE, words([0xDA4, 0xE54, 0xFF0, 0xFEE]))
    trace.execute(dosbox, research, RETAIL)
    print("Retail: original Settings menu reaches the Stack, Heroes and Options panels with the expected guards.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in (DEMO, RETAIL):
        compare_heading_navigation(args.research, args.dosbox, edition)
    compare_demo(args.research, args.dosbox)
    compare_retail(args.research, args.dosbox)


if __name__ == "__main__":
    main()
