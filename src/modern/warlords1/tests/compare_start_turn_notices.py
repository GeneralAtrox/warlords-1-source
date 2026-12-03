"""Exercise the original human turn opener and record notice order without waiting for input."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        start, show, format_name = "1000:8daa", "1000:4086", "2fac:75f0"
        stub = ("1fb6:b8aa", "1000:8d3c", "1fb6:1fa6", "1000:ad94", "1000:8f24",
                "1000:8a68", "1fb6:e386", "1fb6:7d82", "1fb6:b40c")
        hero = "1fb6:6238"
        current, turn, players, human = 0x7378, 0xA8F6, 0x17DA, 0x7358
        warned, limited, warn_input = 0x2A6C, 0x2A6E, 0x1B6C
        focus_x, focus_y, left, top, right, bottom = (0xA194, 0xA198, 0xA940, 0x9FFE, 0xA920, 0xC3A8)
        clear = (0xA56A, 0xA56C, 0x67E8)
    else:
        start, show, format_name = "1a12:007e", "1312:2016", "39e5:24c2"
        stub = ("31e1:04e0", "1a12:0000", "274c:0274", "1c8b:0004", "1a12:0214",
                "19d8:0038", "34b7:0370", "2e41:0186", "31e1:0042")
        hero = "2cad:0006"
        current, turn, players, human = 0x7EA6, 0xB6D4, 0x20DE, 0x7E86
        warned, limited, warn_input = 0x3368, 0x336A, 0x2470
        focus_x, focus_y, left, top, right, bottom = (0xAF00, 0xAF04, 0xB712, 0xAD60, 0xB6F6, 0xD1CA)
        clear = (0xB2E2, 0xB2E4, 0x737E)

    trace = Trace()
    for entry in stub:
        hook(trace, entry, ".byte 0xcb")
    hook(trace, hero, "xor ax,ax; .byte 0xcb")
    hook(trace, format_name, """
        push bp; mov bp,sp; push bx; mov bx,[bp+6];
        mov word ptr [bx],0x1234; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, show, """
        push bp; mov bp,sp; push bx; push si; mov bx,[0x540]; mov si,[bp+6];
        mov ax,[si]; mov [bx],ax; add bx,2; mov [0x540],bx;
        pop si; pop bx; pop bp; .byte 0xcb
    """)
    side, x, y = 2, 23, 72
    trace.write(players + 20 * side + 6, words([x, y]))
    if not demo:
        trace.write(0x4632 + 79 * 100, words([x, y]))
        trace.write(0x464B + 79 * 100, bytes([side]))

    intro, warning, second = 0x1234, (0x29A2 if demo else 0x3310), (0x29CC if demo else 0x333A)
    labels = (warning, second, 0x29F6, 0x2A20, 0x2A4E) if demo else (warning, second)
    # Fixtures replace only the first word of each caption. The real opener
    # still chooses and forwards the pointers from its original data.
    for label in labels:
        trace.write(label, words([label]))

    cases = (
        (1, (intro, warning, second, 0x29F6) if demo else (intro, warning, second), 1, 0 if demo else 1),
        (1, (intro, second, 0x29F6) if demo else (intro,), 1, 0 if demo else 1),
        (39, (intro,), 1, 0 if demo else 1),
        (40, (intro, 0x2A20, 0x2A4E) if demo else (intro,), 1, 1),
        (40, (intro,), 1, 1),
        (41, (intro,), 1, 1),
    )
    trace.write(warned, words([0, 0]))
    trace.write(warn_input, words([1, 0, 0] if demo else [1, 1]))
    trace.write(human, words([0, 1, 0, 0, 1, 0, 0, 0]))
    for case, (round_number, captions, first_flag, second_flag) in enumerate(cases):
        trace.group = f"human opener at round {round_number}, call {case}"
        trace.write(0x540, words([0x560]))
        if demo and case == 4:
            # A faction setting changed after the first round-40 handoff must survive.
            trace.write(human + 14, words([0]))
        trace.write(turn, words([round_number]))
        for field in clear:
            trace.write(field, words([0xAA55]))
        trace.invoke(address(start), [side], 1)
        trace.expect(0x540, words([0x560 + 2 * len(captions)]))
        trace.expect(0x560, words(captions))
        trace.expect(warned, words([first_flag, second_flag]))
        trace.expect(current, words([side]))
        trace.expect(0x7E, words([0xFFFF]), 0x879A if demo else 0x92C4)
        for field in clear:
            trace.expect(field, words([0]))
        for where, expected in ((focus_x, x), (focus_y, y), (left, x - 4), (top, y - 4),
                                (right, x + 4), (bottom, y + 3)):
            trace.expect(where, words([expected]))
        trace.expect(players + 20 * side + 10, words([1]))
        settings = [0, 1, 0, 0, 1, 0, 0, 0]
        if demo and round_number >= 40:
            settings = [1] * 7 + [int(case == 3)]
        trace.expect(human, words(settings))
        if demo:
            trace.expect(warn_input + 2, words([1, 1] if round_number >= 40 else [0, 0]))
    trace.group = "human opener after its capital has changed hands"
    city_records, city_counts = (0x3A90, 0x17AA) if demo else (0x4632, 0x20AE)
    for index, (city_x, city_y, owner) in enumerate(((x, y, 1), (42, 83, side), (47, 95, side)), start=77):
        record = city_records + index * 100
        trace.write(record, words([city_x, city_y]))
        trace.write(record + 25, bytes([owner]))
    trace.write(city_counts + 2 * side, words([2]))
    trace.write(0x540, words([0x560]))
    trace.invoke(address(start), [side], 1)
    expected_x, expected_y = (x, y) if demo else (47, 95)
    trace.expect(players + 20 * side + 6, words([expected_x, expected_y]))
    trace.expect(focus_x, words([expected_x]))
    trace.expect(focus_y, words([expected_y]))
    trace.expect(0x540, words([0x562]))
    trace.expect(0x560, words([intro]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: human turn notice order, flags, focus and round boundaries matched.")


def compare_notice_input(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        notice, wait, drain, clear, text, measure = (
            "1000:4086", "1fb6:da56", "1000:6534", "1fb6:6b48", "1fb6:ee4e", "1fb6:eff6")
        hide, show, set_font, cursor_image = "1000:7222", "1000:71e2", "1fb6:e386", "1000:6fe6"
        cursor_shape, cancelled = 0x77F8, 0x794
    else:
        notice, wait, drain, clear, text, measure = (
            "1312:2016", "3457:0040", "16e8:0858", "2d3c:0000", "3587:0138", "3587:02e0")
        hide, show, set_font, cursor_image = "17f0:04c6", "17f0:0486", "34b7:0370", "17f0:028a"
        cursor_shape, cancelled = 0x8326, 0x8C6

    trace = Trace()
    for entry in (hide, show, set_font, cursor_image):
        hook(trace, entry, ".byte 0xcb")
    hook(trace, drain, "inc word ptr [0x542]; .byte 0xcb")
    hook(trace, clear, "inc word ptr [0x544]; .byte 0xcb")
    hook(trace, measure, """
        push bp; mov bp,sp; push bx; mov bx,[bp+8]; mov word ptr [bx],23;
        mov bx,[bp+10]; mov word ptr [bx],7; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, text, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x550],ax;
        mov ax,[bp+8]; mov [0x552],ax; mov ax,[bp+10]; mov [0x554],ax;
        pop bp; .byte 0xcb
    """)
    hook(trace, wait, f"""
        push bp; mov bp,sp; push bx;
        mov ax,[bp+6]; mov [0x546],ax; mov ax,[bp+8]; mov [0x548],ax;
        mov ax,[{cursor_shape:#x}]; mov [0x54a],ax;
        mov ax,[0x542]; mov [0x54c],ax;
        mov ax,[0x544]; mov [0x54e],ax;
        mov bx,[bp+10]; mov ax,[0x560]; mov [bx],ax;
        mov ax,[0x562]; mov [bx+2],ax;
        pop bx; pop bp; .byte 0xcb
    """)

    label = 0x570
    trace.write(label, b"notice\0")
    for pointer, kind, key, expected in (
        (label, 7, 27, 1), (label, 7, 13, 0), (label, 2, 27, 0), (0, 7, 27, 1), (0, 4, 0, 0),
    ):
        trace.group = f"war notice pointer {pointer:#x}, event {kind}, input {key}"
        trace.write(cursor_shape, words([6]))
        trace.write(cancelled, words([1 - expected]))
        trace.write(0x542, bytes(20))
        trace.write(0x560, words([kind, key]))
        event(trace, address(notice), [pointer])
        trace.expect(cancelled, words([expected]))
        trace.expect(cursor_shape, words([6]))
        trace.expect(0x542, words([1, 2 if pointer else 0, 0xAA, 0, 14, 1, 1 if pointer else 0]))
        trace.expect(0x550, words([309, 178, label] if pointer else [0, 0, 0]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original war notice acknowledgement, Escape and cursor restoration matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)
        compare_notice_input(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
