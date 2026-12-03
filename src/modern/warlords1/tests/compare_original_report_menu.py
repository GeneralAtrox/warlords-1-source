"""Trace original pull-down initialization and Reports > Cities through both DOS games."""

import argparse
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


def compare(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        switch, sync, shortcut, deferred = (
            "1000:33ba", "1000:5724", "1000:29c6", "1fb6:5d2e")
        init_picture, allocation, copy, screen_ptr = "2fac:203e", "2fac:18ee", 0x99C0, 0x7DDC
        control_mode, modal, busy, state_ptr, descriptor, heading_base, state, pending_seg = (
            0x958, 0x960, 0x962, 0x9334, 0x1688, 0x14F4, 0x933A, 0x878E)
        hide, show, tactical, paint, close, heading, row, refresh, poll = (
            "1000:7222", "1000:71e2", "1000:34fe", "1000:4c82", "1000:515a",
            "1000:55aa", "1000:5246", "1fb6:e790", "1fb6:da24")
        report_helpers = ("1000:5c1c", "1fb6:6b48", "1fb6:8744", "1000:4086", "1fb6:6c00")
        bar, counts, strip, disabled_art, picture = "1fb6:87f2", 0x17AA, 0x128E, 0x0344, 0x7CD4
        source_strip_y, quotient, product = 0x12B4, "2fac:7f70", "2fac:800c"
    else:
        switch, sync, shortcut, deferred = (
            "1312:100e", "1583:101e", "1312:0540", "2c5c:000c")
        init_picture, allocation, copy, screen_ptr = "3845:09f2", "3845:029e", 0xA6B0, 0x8916
        control_mode, modal, busy, state_ptr, descriptor, heading_base, state, pending_seg = (
            0xB8C, 0xB94, 0xB96, 0x9E78, 0x1F50, 0x1D6E, 0x9E7E, 0x92B8)
        hide, show, tactical, paint, close, heading, row, refresh, poll = (
            "17f0:04c6", "17f0:0486", "1312:1154", "1583:057c", "1583:0a54",
            "1583:0ea4", "1583:0b40", "352b:003a", "3457:000e")
        report_helpers = ("16c7:0150", "2d3c:0000", "2e41:0b48", "1312:2016", "2d3c:00b8")
        bar, counts, strip, disabled_art, picture = "2e41:0bf6", 0x20AE, 0x1A96, 0x0384, 0x880E
        source_strip_y, quotient, product = 0x1ABC, "39e5:2f4e", "39e5:2fea"

    trace = Trace()
    for target in (hide, show, tactical, close, heading, row, refresh, *report_helpers):
        hook(trace, target, ".byte 0xcb")
    hook(trace, init_picture, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x540],ax; pop bp; .byte 0xcb
    """)
    hook(trace, allocation, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x542],ax;
        mov ax,[bp+8]; mov [0x544],ax; mov ax,[bp+10]; mov [0x546],ax;
        inc word ptr [0x548]; mov ax,1; pop bp; .byte 0xcb
    """)
    hook(trace, paint, f"""
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x54a],ax;
        mov word ptr [{state+0x34:#x}],2; mov word ptr [{state+0x36:#x}],11;
        pop bp; .byte 0xcb
    """)
    hook(trace, poll, """
        push bp; mov bp,sp; push bx; push si; mov bx,[bp+10]; mov si,[0x54c];
        mov word ptr [bx],7; mov ax,[si]; mov [bx+2],ax;
        add si,2; mov [0x54c],si; pop si; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, bar, """
        push bp; mov bp,sp; push bx; mov bx,[bp+6]; shl bx,1; mov ax,[bp+8];
        mov [bx+0x600],ax; pop bx; pop bp; .byte 0xcb
    """)
    copy_callback = """
        push bp; mov bp,sp; push bx; mov bx,[0x54e];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax; mov ax,[bp+12]; mov [bx+6],ax;
        mov ax,[bp+14]; mov [bx+8],ax; mov ax,[bp+16]; mov [bx+10],ax;
        mov ax,[bp+18]; mov [bx+12],ax; mov ax,[bp+20]; mov [bx+14],ax;
        add bx,16; mov [0x54e],bx; pop bx; pop bp; .byte 0xcb
    """
    trace.pointer(copy, 0x780)
    trace.write(0x780, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(copy_callback)[0]))
    trace.write(0x540, bytes(16))
    trace.write(0x54E, words([0x810]))
    trace.write(screen_ptr, words([0x5A0]))
    trace.write(0x5A4, words([630]))
    trace.write(control_mode, words([0]))
    trace.write(modal, words([0]))
    trace.write(busy, words([0]))
    trace.group = "initialize original board menu when leaving the startup controls"
    event(trace, address(switch), [1])
    trace.expect(control_mode, words([1]))
    trace.expect(descriptor + 8, words([state]))
    trace.expect(state_ptr, words([state, descriptor, state]))
    trace.expect(0x540, words([strip, strip, 630, 10, 1]))
    trace.expect(state + 0x20, words([255, 255, 0, 0, 1, 5 if demo else 6, 1]))
    trace.expect(0x54E, words([0x810]))

    trace.group = "refresh a heading when both availability words become zero or recover"
    report_heading = heading_base + 3 * 0x26
    trace.write(source_strip_y - 2, words([12, 160]))
    trace.write(report_heading + 0x12, words([0, 0]))
    event(trace, address(sync), [descriptor])
    trace.expect(report_heading + 0x16, words([0]))
    trace.expect(0x54E, words([0x820]))
    trace.expect(0x810, words([disabled_art, 200, 160, 72, 9, picture, 200, 12]))
    event(trace, address(sync), [descriptor])
    trace.expect(0x54E, words([0x820]))
    trace.write(report_heading + 0x14, words([1]))
    event(trace, address(sync), [descriptor])
    trace.expect(report_heading + 0x16, words([1]))
    trace.expect(0x54E, words([0x830]))
    trace.expect(0x820, words([disabled_art, 200, 160, 72, 9, picture, 200, 12]))
    trace.write(report_heading + 0x12, words([0xFFFF, 0]))

    trace.group = "real Reports accelerator activates Cities and scales all eight bars"
    trace.write(0x54C, words([0x560]))
    trace.write(0x560, words([0x150, 13, 13]))
    trace.write(0x600, bytes(16))
    trace.write(0xBC12, words([0]), pending_seg)
    totals = [0, 1, 7, 12, 19, 21, 79, 80]
    trace.write(counts, words(totals))
    event(trace, address(shortcut), [0x113, 1])
    trace.expect(0x54A, words([3]))
    trace.expect(0x54C, words([0x564]))
    trace.expect(state + 0x2A, words([3, 2]))
    trace.expect(0xBC12, words([0x23]), pending_seg)
    trace.invoke(address(deferred), [], 1)
    trace.expect(0xBC12, words([0]), pending_seg)
    trace.expect(0x600, words([cities * 500 // 80 for cities in totals]))

    def result32(entry, a, b, expected):
        args = words([a & 65535, (a >> 16) & 65535, b & 65535, (b >> 16) & 65535])
        trace.command(9, *address(entry), len(args), args)
        trace.checks.append((trace.group, words([expected & 65535, (expected >> 16) & 65535])))

    for a, b in ((79, 500), (-129, 500), (0x10002, -65534), (0x7FFFFFFF, 19),
                 (-0x80000000, -1), (0x00FFFFFF, 0x40000001)):
        trace.group = f"original 32-bit product of {a} and {b}"
        result32(product, a, b, a * b)
    for a, b in ((0, 80), (39500, 80), (-64500, 80), (0x7FFFFFFF, -31),
                 (0x7FFFFFFF, 0x10001), (-0x80000000, 0x7FFFFFFF), (0x7FFFFFFF, -0x80000000)):
        trace.group = f"original signed quotient of {a} by {b}"
        signed = -1 if (a < 0) != (b < 0) else 1
        result32(quotient, a, b, signed * (abs(a) // abs(b)))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original menu initialization, heading availability, Reports > Cities and runtime arithmetic matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
