"""Exercise original battle-window lifetime, the window stack and BIOS key reads."""

import argparse
from pathlib import Path
import struct

from keystone import Ks, KS_ARCH_X86, KS_MODE_16

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_saves import LAYOUT


def assemble(code):
    return bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(code)[0])


def compare_window(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        create, close, set_window, get_window, push_window, pop_window = (
            "1fb6:e9d2", "1fb6:eb30", "1fb6:eba0", "1fb6:ebce", "1fb6:ebd2", "1fb6:ec0c")
        build_context, select_context, dispose_context = ("1fb6:e080", "1fb6:e210", "1fb6:e1aa")
        hide, show = "1000:7222", "1000:71e2"
        stack, selected, fallback = 0x7B66, 0x9712, 0x9F6C
    else:
        create, close, set_window, get_window, push_window, pop_window = (
            "3552:000c", "3552:016a", "3552:01da", "3552:0208", "3552:020c", "3552:0246")
        build_context, select_context, dispose_context = ("34b7:006a", "34b7:01fa", "34b7:0194")
        hide, show = "17f0:04c6", "17f0:0486"
        stack, selected, fallback = 0x8698, 0xA4FC, 0xACCE

    trace = Trace()
    window, style, rectangle, callback, stack_base = 0x560, 0x600, 0x640, 0x680, 0x700
    for target in (hide, show):
        hook(trace, target, ".byte 0xcb")
    hook(trace, select_context, """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x540],ax; pop bp; .byte 0xcb
    """)
    hook(trace, build_context, """
        push bp; mov bp,sp; push bx; push si; mov bx,[0x542]; mov si,[bp+10];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+12]; mov [bx+2],ax;
        mov ax,[si]; mov [bx+4],ax; mov ax,[si+2]; mov [bx+6],ax;
        mov ax,[si+4]; mov [bx+8],ax; mov ax,[si+6]; mov [bx+10],ax;
        add bx,12; mov [0x542],bx;
        mov ax,1; pop si; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, dispose_context, """
        push bp; mov bp,sp; push bx; mov bx,[0x546];
        mov ax,[bp+6]; mov [bx],ax; add bx,2; mov [0x546],bx;
        pop bx; pop bp; .byte 0xcb
    """)
    # The actual style hook receives create, layout, paint, finish, and close
    # phases. During layout it expands the locally copied outer rectangle.
    trace.pointer(style + 2, callback)
    trace.write(callback, assemble("""
        push bp; mov bp,sp; push bx; mov bx,[0x544];
        mov ax,[bp+10]; mov [bx],ax; add bx,2; mov [0x544],bx;
        cmp ax,4; jne finished;
        mov bx,[bp+12]; sub word ptr [bx],1; sub word ptr [bx+2],2;
        add word ptr [bx+4],2; add word ptr [bx+6],4;
        finished: pop bx; pop bp; .byte 0xcb
    """))
    trace.write(0x542, words([0x750, 0x780, 0x790]))
    trace.write(stack, words([stack_base]))
    trace.write(selected, bytes(2))
    trace.write(window, b"\xa5" * 0x92)
    trace.write(rectangle, words([100, 70, 240, 59]))

    trace.group = "open frame and client, preserving the caller rectangle"
    trace.invoke(address(create), [window, rectangle, 0, style, 1], window)
    trace.expect(window + 0x88, words([0, style, 0, 0, 1]))
    trace.expect(rectangle, words([100, 70, 240, 59]))
    trace.expect(0x750, words([window + 64, 0, 99, 68, 242, 63, window, 0, 100, 70, 240, 59]))
    trace.expect(0x780, words([0, 4, 2, 3]))
    trace.expect(0x540, words([window]))
    trace.expect(stack, words([stack_base + 2]))
    trace.invoke(address(get_window), [], window)

    trace.group = "nested context activation and restoration"
    trace.invoke(address(set_window), [0x6A0], window)
    trace.expect(0x540, words([0x6A0]))
    event(trace, address(push_window), [0x6C0])
    trace.expect(stack_base, words([0, 0x6A0]))
    trace.invoke(address(get_window), [], 0x6C0)
    event(trace, address(pop_window))
    trace.expect(0x540, words([0x6A0]))
    trace.invoke(address(set_window), [window], 0x6A0)
    trace.invoke(address(get_window), [], window)

    trace.group = "close restores the previous display context and releases both drawing contexts"
    event(trace, address(close), [window])
    trace.expect(0x780, words([0, 4, 2, 3, 1]))
    trace.expect(0x790, words([window, window + 64]))
    trace.expect(0x540, words([fallback]))
    trace.expect(stack, words([stack_base]))
    trace.invoke(address(get_window), [], 0)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original window construction, nested activation and release matched.")


def compare_drawing_context(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        initialize, release, select, current, push, pop = (
            "1fb6:e080", "1fb6:e1aa", "1fb6:e210", "1fb6:e22a", "1fb6:e22e", "1fb6:e268")
        point_to_window, rectangle_to_window = "1fb6:e338", "1fb6:e36c"
        selected, stack, fallback = 0xA0C6, 0x7ABA, 0x9F6C
    else:
        initialize, release, select, current, push, pop = (
            "34b7:006a", "34b7:0194", "34b7:01fa", "34b7:0214", "34b7:0218", "34b7:0252")
        point_to_window, rectangle_to_window = "34b7:0322", "34b7:0356"
        selected, stack, fallback = 0xAE2E, 0x85EC, 0xACCE
    trace = Trace()
    first, second, rectangle, point, stack_base = 0x560, 0x5A0, 0x640, 0x650, 0x780
    trace.write(first, b"\xa5" * 64)
    trace.write(second, b"\x5a" * 64)
    trace.write(rectangle, words([17, 23, 97, 75]))
    trace.write(fallback, words([0x8130]))
    trace.group = "initialize a supplied context with explicit and default pictures"
    trace.invoke(address(initialize), [first, 0x6970, rectangle, 0], first)
    trace.invoke(address(initialize), [second, 0, rectangle, 0], second)
    for context, picture in ((first, 0x6970), (second, 0x8130)):
        trace.expect(context, words([picture, 17, 23, 97, 75, 17, 23, 97, 75]) + bytes(40) + words([15, 0, 0]))
    event(trace, address(release), [first])
    trace.expect(first, words([0x6970, 17, 23, 97, 75]))

    trace.group = "select, push and restore the separate drawing context stack"
    trace.write(stack, words([stack_base]))
    trace.write(selected, words([0]))
    trace.invoke(address(select), [first], 0)
    trace.invoke(address(current), [], first)
    event(trace, address(push), [second])
    trace.expect(stack_base, words([first]))
    trace.expect(stack, words([stack_base + 2]))
    trace.invoke(address(current), [], second)
    event(trace, address(pop))
    trace.expect(stack, words([stack_base]))
    trace.invoke(address(current), [], first)

    trace.group = "convert screen coordinates to window coordinates"
    trace.write(point, words([15, 37]))
    trace.write(rectangle, words([80, 55, 27, 29]))
    event(trace, address(point_to_window), [point])
    event(trace, address(rectangle_to_window), [rectangle])
    trace.expect(point, words([0xFFFE, 14]))
    trace.expect(rectangle, words([63, 32, 27, 29]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original drawing context initialization, stack and coordinates matched.")


def compare_menu_hit_tests(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        hit, hide, heading, row = "1000:727a", "1000:7254", "1000:5338", "1000:51d6"
        pointer, depth, redraw_guard, state, table = 0x1BA2, 0x1BAA, 0x1BAE, 0x9334, 0x9336
    else:
        hit, hide, heading, row = "17f0:051e", "17f0:04f8", "1583:0c32", "1583:0ad0"
        pointer, depth, redraw_guard, state, table = 0x24A8, 0x24B0, 0x24B4, 0x9E78, 0x9E7A
    trace = Trace()
    rectangle, menu_state, menu_table, headings = 0x560, 0x580, 0x620, 0x640
    trace.write(rectangle, words([20, 30, 7, 9]))
    trace.group = "pointer rectangle includes top and left, excludes bottom and right"
    for x, y, inside in ((20, 30, 1), (26, 38, 1), (27, 30, 0), (20, 39, 0), (19, 30, 0), (20, 29, 0)):
        trace.write(pointer, words([x, y]))
        trace.invoke(address(hit), [rectangle], inside)

    trace.group = "only increment an existing hide depth inside a guarded redraw"
    for x, guard, previous, expected in ((20, 1, 1, 2), (27, 1, 1, 1), (20, 0, 1, 1), (20, 1, 0, 0)):
        trace.write(pointer, words([x, 30]))
        trace.write(depth, words([previous]))
        trace.write(redraw_guard, words([guard]))
        event(trace, address(hide), [rectangle])
        trace.expect(depth, words([expected]))

    trace.group = "headings by pointer and by stored keyboard selection"
    trace.write(state, words([menu_state]))
    trace.write(table, words([menu_table]))
    trace.write(menu_table, words([headings, 0, 2]))
    trace.write(menu_state, bytes(0x70))
    trace.write(headings, words([3, 0, 0, 12, 5, 20, 8]))
    trace.write(headings + 0x26, words([7, 0, 0, 23, 5, 20, 8]))
    for x, y, expected in ((12, 5, 3), (23, 5, 7), (42, 12, 7), (43, 12, 0xFF), (23, 13, 0xFF)):
        trace.write(pointer, words([x, y]))
        trace.invoke(address(heading), [], expected)
    trace.write(menu_state + 0x24, words([2, 3]))
    trace.invoke(address(heading), [], 3)

    trace.group = "dropdown rows include their origin and exclude their lower edge"
    trace.write(headings + 0x0E, words([23, 27]))
    trace.write(headings + 0x1E, words([42]))
    trace.write(menu_state + 0x32, words([5, 17, 29] + [200] * 28))
    for x, y, expected in ((23, 32, 0), (35, 40, 0), (35, 41, 0xFF), (35, 44, 1), (64, 56, 2), (65, 56, 0xFF)):
        trace.write(pointer, words([x, y]))
        trace.invoke(address(row), [0], expected)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: pointer rectangle, redraw guard and menu heading and row selection matched.")


def compare_elapsed_pacing_clock(research, dosbox, edition):
    demo = edition == "demo-1.02"
    clock, sample = ("2fac:7b1a", "2fac:7716") if demo else ("39e5:2ade", "39e5:26da")
    baseline = 0x846C if demo else 0x8F96
    trace = Trace()
    hook(trace, sample, """
        push bp; mov bp,sp; push bx; mov bx,[bp+6];
        mov ax,[0x550]; mov [bx],ax;
        mov ax,[0x552]; mov [bx+2],ax;
        mov ax,[0x554]; mov [bx+4],ax;
        pop bx; pop bp; .byte 0xcb
    """)
    trace.write(baseline, words([0xAAAA, 0xFFFE, 1, 180]))
    for stamp, millis, expected in ((0x1FFFE, 180, 0), (0x1FFFE, 240, 60), (0x20000, 220, 2040),
                                    (0x1FFFD, 220, -960), (0x20040, 180, 464)):
        trace.group = f"relative DOS clock at second {stamp:#x}, subsecond {millis}"
        trace.write(0x550, words([stamp & 0xFFFF, stamp >> 16, millis]))
        trace.invoke(address(clock), [], expected & 0xFFFF)
        trace.expect(baseline, words([0, 0xFFFE, 1, 180]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original pacing clock elapsed milliseconds and word rollover matched.")


def compare_gameplay_dialogs(research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        altar, throne, disband = "1000:7942", "1000:79d0", "1000:7cb6"
        hide, show, center, create = "1000:7222", "1000:71e2", "1000:8a0a", "1fb6:e9d2"
        reset, button, font, draw = "1000:33fa", "1000:3c8e", "1fb6:e386", "1fb6:ee4e"
        surrender = "1000:8482"
        surrender_text = (0x254D, 0x255E, 0x2582, 0x25A4, 0x25C3, 0x25E6, 0x2608)
        window, group = 0xA922, 0x2E0E
        altar_text, throne_text, disband_text = (0x21D7, 0x21F3), (0x2215, 0x222B, 0x2239), (0x22DF, 0x22C9)
    else:
        altar, throne, disband = "1888:025a", "1888:02e8", "1888:05ce"
        hide, show, center, create = "17f0:04c6", "17f0:0486", "1888:14da", "3552:000c"
        reset, button, font, draw = "1312:104e", "1312:1b0e", "34b7:0370", "3587:0138"
        surrender = "1888:0dbe"
        surrender_text = (0x2E9F, 0x2EB0, 0x2ED4, 0x2EF6, 0x2F15, 0x2F38, 0x2F5A)
        window, group = 0xB6F8, 0x377C
        altar_text, throne_text, disband_text = (0x2B39, 0x2B55), (0x2B77, 0x2B8D, 0x2B9B), (0x2C41, 0x2C2B)

    trace = Trace()
    for entry in (hide, show, reset, font):
        hook(trace, entry, ".byte 0xcb")
    hook(trace, center, "mov ax,0x5a0; .byte 0xcb")
    hook(trace, create, """
        push bp; mov bp,sp; mov ax,[bp+8]; mov [0x544],ax;
        mov ax,0x5c0; pop bp; .byte 0xcb
    """)
    hook(trace, button, """
        push bp; mov bp,sp; push bx; mov bx,[0x540];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        add bx,4; mov [0x540],bx; pop bx; pop bp; .byte 0xcb
    """)
    hook(trace, draw, """
        push bp; mov bp,sp; push bx; mov bx,[0x542];
        mov ax,[bp+6]; mov [bx],ax; mov ax,[bp+8]; mov [bx+2],ax;
        mov ax,[bp+10]; mov [bx+4],ax;
        add bx,6; mov [0x542],bx; pop bx; pop bp; .byte 0xcb
    """)
    for detail, target, buttons, coordinates, text, grouped in (
        ("altar", altar, (13, 14), ((8, 10), (8, 30)), altar_text, 0),
        ("throne", throne, (15, 16), ((8, 6), (8, 16), (8, 30)), throne_text, 0),
        ("single army disband", disband, (48, 49), ((56, 20),), disband_text[:1], 0),
        ("group disband", disband, (48, 49), ((40, 20),), disband_text[1:], 1),
        ("surrender", surrender, (55, 56), ((64, 6), (8, 20), (8, 32), (8, 44), (8, 56), (8, 68), (8, 80)),
         surrender_text, 0),
    ):
        trace.group = f"open {detail} confirmation window"
        trace.write(group, words([grouped]))
        trace.write(0x540, words([0x580, 0x590, 0]))
        event(trace, address(target))
        trace.expect(window, words([0x5C0]))
        trace.expect(0x544, words([0x5A0]))
        trace.expect(0x540, words([0x588, 0x590 + 6 * len(text)]))
        trace.expect(0x580, words([buttons[0], 1, buttons[1], 1]))
        trace.expect(0x590, words([word for (x, y), label in zip(coordinates, text) for word in (x, y, label)]))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: altar, throne, disband and surrender confirmations matched.")


def compare_keyboard(research, dosbox, edition):
    bios_key = "2fac:7f1a" if edition == "demo-1.02" else "39e5:2ede"
    trace = Trace()
    trace.group = "poll without consuming, then read the original BIOS key"
    # Only the emulated BIOS keyboard queue is written.
    trace.write(0x530, bytes.fromhex("b8 00 05 b9 61 1e cd 16 cb"))
    event(trace, (0xFFFF, 0x530))
    trace.invoke(address(bios_key), [1], 0x1E61)
    trace.invoke(address(bios_key), [1], 0x1E61)
    trace.invoke(address(bios_key), [0], 0x1E61)
    trace.invoke(address(bios_key), [1], 0)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: BIOS key poll, non-consuming reread, consume and empty queue matched.")


def compare_stack_allocation(research, dosbox, edition):
    local_frame = "2fac:5392" if edition == "demo-1.02" else "39e5:0264"
    _, _, _, _, _, pool, _, _, ds = LAYOUT[edition]
    image = (research / edition / EDITIONS[edition][0]).read_bytes()
    lookup = Trace()
    lookup.capture("pool segment", pool, 2)
    lookup.execute(dosbox, research, edition)
    load_segment = int.from_bytes(lookup.captures["pool segment"], "little") - struct.unpack_from("<H", image, ds + pool)[0]
    segment, offset = address(local_frame)

    trace = Trace()
    trace.write(0x52C, words([offset, segment + load_segment]))
    trace.write(0x550, assemble("""
        push bp; mov bp,sp; push si; mov si,sp; mov ax,[0x530];
        .byte 0xff,0x1e,0x2c,0x05
        mov ax,si; sub ax,sp; lea sp,[bp-2]; pop si; pop bp; .byte 0xcb
    """))
    for size in (0, 8, 64, 160):
        trace.group = f"reserve {size} bytes on the original function stack"
        trace.write(0x530, words([size]))
        trace.invoke((0xFFFF, 0x550), [], size)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: original compiler stack helper allocated four frame sizes.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    args = parser.parse_args()
    for edition in EDITIONS:
        compare_window(args.research, args.dosbox, edition)
        compare_drawing_context(args.research, args.dosbox, edition)
        compare_menu_hit_tests(args.research, args.dosbox, edition)
        compare_elapsed_pacing_clock(args.research, args.dosbox, edition)
        compare_gameplay_dialogs(args.research, args.dosbox, edition)
        compare_keyboard(args.research, args.dosbox, edition)
        compare_stack_allocation(args.research, args.dosbox, edition)


if __name__ == "__main__":
    main()
