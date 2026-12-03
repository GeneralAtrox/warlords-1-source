"""Exercise original tactical focus changes, report ink and the BIOS tick delay."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT as SAVES


def compare_focus(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        step, redraw, x_address, y_address = "1000:9794", "1000:8f24", 0xA194, 0xA198
    else:
        step, redraw, x_address, y_address = "1a12:0a84", "1a12:0214", 0xAF00, 0xAF04
    trace = Trace()
    hook(trace, redraw, "inc word ptr [0x540]; .byte 0xcb")
    trace.write(0x540, words([0]))
    steps = ((0, -1), (0, 1), (-1, 0), (1, 0), (-1, -1), (1, -1), (-1, 1), (1, 1), (0, 0))
    calls = 0
    for x, y in ((0, 0), (108, 155), (24, 38)):
        for direction, (dx, dy) in enumerate(steps):
            trace.group = f"one-square step from {x},{y} in direction {direction}"
            trace.write(x_address, words([x]))
            trace.write(y_address, words([y]))
            trace.invoke(address(step), [direction], 1)
            trace.expect(x_address, words([max(0, min(108, x + dx))]))
            trace.expect(y_address, words([max(0, min(155, y + dy))]))
            calls += 1
            trace.expect(0x540, words([calls]))

    trace.execute(dosbox, research, edition)
    print(f"{edition}: tactical focus steps and redraw calls matched.")


def compare_computer_battle_focus(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        attack, center, message, fight = "1000:e79b", "1000:a8d4", "1fb6:51de", "1000:dcdf"
        observe, human, combat_focus = 0x17A6, 0x7358, 0xAB10
        stubs = ("1000:ea30", "1000:dacb", "2fac:75f0", "1000:9c7c", "1000:acf0",
                 "1000:9ae4", "1000:868e", "1000:dff3", "1fb6:1fa6")
    else:
        attack, center, message, fight = "2289:119e", "1b90:0aee", "29b2:0a6a", "2289:067a"
        observe, human, combat_focus = 0xD1C2, 0x7E86, 0xB8E4
        stubs = ("23cd:000c", "2289:0466", "39e5:24c2", "1ae7:021c", "1c65:01bf",
                 "1ae7:0084", "1888:0fca", "2289:09c0", "274c:0274")
    trace = Trace()
    for target in stubs:
        hook(trace, target, ".byte 0xcb")
    hook(trace, center, f"""
        push bp; mov bp,sp; push bx; mov bx,[0x540]; mov word ptr [bx],1;
        mov ax,[bp+6]; mov [bx+2],ax; mov ax,[bp+8]; mov [bx+4],ax;
        mov ax,[{combat_focus:#x}]; mov [bx+6],ax;
        add bx,8; mov [0x540],bx; pop bx; pop bp; mov ax,1; .byte 0xcb
    """)
    for target, code in ((message, 2), (fight, 3)):
        hook(trace, target, f"""
            push bx; mov bx,[0x540]; mov word ptr [bx],{code}; add bx,2;
            mov [0x540],bx; pop bx; xor ax,ax; .byte 0xcb
        """)
    _, _, _, _, _, _, map_segment, *_ = SAVES[edition]
    output, x, y = 0x560, 22, 37
    for observed, defend_human in ((0, 0), (1, 0), (0, 1), (1, 1), (0, 2)):
        trace.group = f"computer battle observation={observed}, defending control={defend_human}"
        trace.write(observe, words([observed]))
        trace.write(human, words([0, 0, 0, defend_human, 0, 0, 0, 0]))
        trace.write(0x42 + 2 * (y * 109 + x), words([3 << 7]), map_segment)
        trace.write(combat_focus, words([0]))
        trace.write(0x540, words([output]))
        trace.invoke(address(attack), [x, y], 1)
        expected = [1, x, y, 1, 2, 3, 2] if observed or defend_human == 1 else [3]
        trace.expect(output, words(expected))
        trace.expect(0x540, words([output + 2 * len(expected)]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: computer battles center focus before their first visible notice.")


def compare_ink(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        report_ink, context, palette_mode, palette = "1000:ac89", 0xA0C6, 0x7BDC, 0x2DEE
    else:
        report_ink, context, palette_mode, palette = "1c65:0158", 0xAE2E, 0x8716, 0x375C
    trace = Trace()
    trace.write(context, words([0x560]))
    trace.write(0x598, words([101, 0, 99]))
    mapping = (1, 7, 4, 6, 8, 12, 11, 13)
    trace.write(palette, words(mapping))
    for mode in (0, 1, 2):
        for ink, alternate in enumerate(mapping):
            trace.group = f"report ink {ink} in palette mode {mode}"
            trace.write(palette_mode, words([mode]))
            event(trace, address(report_ink), [0, ink])
            trace.expect(0x598, words([101, ink if mode else alternate, 99]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: report ink and palette remapping matched.")


def compare_tick_delay(research, dosbox, edition):
    demo = edition == "demo-1.02"
    wait, read = ("1000:d14e", "2fac:7f2e") if demo else ("1fac:00aa", "39e5:2ef2")
    trace = Trace()
    hook(trace, read, """
        push bp; mov bp,sp; push bx; push si; mov bx,[bp+8]; mov si,[0x540];
        mov ax,[si]; mov [bx],ax; mov ax,[si+2]; mov [bx+2],ax;
        add si,4; mov [0x540],si; pop si; pop bx; pop bp; .byte 0xcb
    """)
    for ticks, samples, consumed in (
        (0, [100, 101], 1), (0xFFFF, [100, 101], 1),
        (3, [100, 101, 102, 103, 104], 4),
        (3, [0x1FFFF, 0x20000, 0x20002, 0x20003], 3),
        (3, [100, 104, 105], 2),
    ):
        trace.group = f"BIOS delay {ticks:#x} ticks from sample {samples[0]:#x}"
        trace.write(0x540, words([0x560]))
        trace.write(0x560, words([word for sample in samples for word in (sample & 0xFFFF, sample >> 16)]))
        event(trace, address(wait), [ticks])
        trace.expect(0x540, words([0x560 + 4 * consumed]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: BIOS delay threshold, overshoot, zero and rollover matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare_focus(args.research, args.dosbox, edition)
        compare_computer_battle_focus(args.research, args.dosbox, edition)
        compare_ink(args.research, args.dosbox, edition)
        compare_tick_delay(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
