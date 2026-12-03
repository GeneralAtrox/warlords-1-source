"""Replay the original Ctrl+Q dialog without calling the game exit routine."""

import argparse
from pathlib import Path
import struct

from compare_board_options import prepare, write_entry
from compare_city_orders import address, event
from compare_endgame import hook
from compare_gameplay import words
from compare_saves import LAYOUT


def compare(research, dosbox, edition, saved_game):
    demo = edition == "demo-1.02"
    trace, keyboard, image = prepare(research, dosbox, edition)
    load, save, filename, slot, label, *_ = LAYOUT[edition]

    def restore(entry, count):
        seg, off = address(entry)
        pos = struct.unpack_from("<H", image, 8)[0] * 16 + seg * 16 + off
        write_entry(trace, entry, image[pos:pos + count])

    if demo:
        modal, control, focus, old_focus, pointer = (0x960, 0x9330, 0x932C, 0x966, 0x1BA2)
        descriptor, buttons, areas, count, area_count = (0x1282, 0xF60, 0x121E, 0x123E, 0x1240)
        board_state, city_mode, pending_segment = (0x958, 0x20C8, 0x878E)
        route, dispatch, draw_text, open_window, exit_game = (
            "1000:413e", "1fb6:5d2e", "1fb6:ee4e", "1fb6:e9d2", "1000:2360")
        restore("1000:441e", 4)
        restore("1000:8a0a", 4)
        restore("1000:33fa", 4)
        restore("1000:3c8e", 4)
        restore("1fb6:d816", 4)
        normal, transform = "1000:4514", "1fb6:e352"
        normal_buttons = 0xB36
        for entry in ("1000:868e", "1000:3286", "1000:58e2", "1000:8f24", "1fb6:e31e"):
            write_entry(trace, entry, b"\xcb")
        caption = 0x225B
    else:
        modal, control, focus, old_focus, pointer = (0xB94, 0x9E74, 0x9E70, 0xB9A, 0x24A8)
        descriptor, buttons, areas, count, area_count = (0x1A8A, 0x11D6, 0x1972, 0x1A3A, 0x1A3C)
        board_state, city_mode, pending_segment = (0xB8C, 0x2A04, 0x92BA)
        route, dispatch, draw_text, open_window, exit_game = (
            "1312:20d8", "2c5c:000c", "3587:0138", "3552:000c", "1260:033c")
        restore("1312:23b8", 4)
        normal, transform = "155c:000e", "34b7:033c"
        normal_buttons = 0xDA4
        for entry in ("17f0:04c6", "169c:004c", "1888:0fca", "1312:0ed8", "1a12:0214", "34b7:0308"):
            write_entry(trace, entry, b"\xcb")
        caption = 0x2BBD

    restore(route, 5)
    restore(dispatch, 4)
    hook(trace, draw_text, "push bp; mov bp,sp; mov ax,[bp+10]; mov [0x580],ax; pop bp; .byte 0xcb")
    hook(trace, exit_game, f"mov ax,[{modal}]; mov [0x584],ax; inc word ptr [0x582]; .byte 0xcb")
    hook(trace, open_window, """
        push bp; mov bp,sp; push si; mov si,[bp+8];
        mov ax,[si]; mov [0x590],ax;
        mov ax,[si+2]; mov [0x592],ax;
        mov ax,[si+4]; mov [0x594],ax;
        mov ax,[si+6]; mov [0x596],ax;
        mov ax,1; pop si; pop bp; .byte 0xcb
    """)
    hook(trace, transform, """
        push bp; mov bp,sp; push bx; mov bx,[bp+6];
        add word ptr [bx],56; add word ptr [bx+2],49;
        pop bx; pop bp; .byte 0xcb
    """)

    trace.write(0x580, words([0, 0, -1]))
    trace.write(filename, b"BASE.SAV\0")
    trace.invoke(load, [], 1)
    event(trace, address(normal))
    trace.write(control, words([descriptor]))
    trace.write(board_state, words([1]))
    trace.write(city_mode, bytes(2))
    trace.write(modal, bytes(2))
    trace.write(old_focus, words([4]))
    trace.write(focus, words([4]))
    trace.write(0xBC12, bytes(2), pending_segment)

    def open_confirmation():
        event(trace, keyboard, [0x11, 0])
        trace.expect(0xBC12, words([4]), pending_segment)
        trace.expect(modal, bytes(2))
        trace.invoke(address(dispatch), [], 1)
        trace.expect(0xBC12, bytes(2), pending_segment)
        trace.expect(modal, words([1]))
        trace.expect(control, words([descriptor]))
        trace.expect(descriptor, words([buttons, areas, count, area_count]))
        trace.expect(focus, words([1]))
        trace.expect(0x580, words([caption, 0, -1]))
        trace.expect(0x590, words([56, 49, 264, 72]))
        trace.expect(buttons + 22, words([17, 0, 1, 1, 20, 48]))
        trace.expect(buttons + 44, words([18, 0, 1, 1, 200, 48]))
        # The suppressed renderer normally measures the two text buttons.
        for n in (1, 2):
            trace.write(buttons + 22 * n + 12, words([48, 13]))

    trace.group = "Ctrl+Q opens the confirmation and focuses Exit"
    open_confirmation()
    trace.group = "Escape, Y and N leave the confirmation open"
    for key in (27, ord("y"), ord("n")):
        event(trace, keyboard, [key, 0])
        trace.expect(modal, words([1]))
        trace.expect(0x582, bytes(2))

    trace.group = "Tab and Enter activate Cancel and restore board focus"
    event(trace, keyboard, [9, 0])
    trace.expect(focus, words([2]))
    trace.write(pointer, words([257, 98]))
    event(trace, keyboard, [13, 0])
    trace.expect(modal, bytes(2))
    trace.expect(focus, words([4]))
    trace.expect(descriptor, words([normal_buttons]))
    trace.expect(0x582, bytes(2))
    trace.write(slot, words([0]))
    trace.write(label, saved_game[:16])
    trace.write(filename, b"CHECK.SAV\0")
    trace.invoke(save, [], 1)

    trace.group = "Enter on the default Exit calls the game exit routine after dismissing"
    open_confirmation()
    trace.write(pointer, words([77, 98]))
    event(trace, keyboard, [13, 0])
    trace.expect(0x582, words([1, 0]))
    trace.expect(modal, bytes(2))

    out = trace.execute(dosbox, research, edition, files={"BASE.SAV": saved_game}, output_files=["CHECK.SAV"])
    assert out["CHECK.SAV"] == saved_game
    print(f"{edition}: Ctrl+Q, default Exit, Tab/Cancel, Enter and {len(saved_game):,} unchanged save bytes matched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument("demo_save", type=Path)
    parser.add_argument("retail_save", type=Path)
    args = parser.parse_args()
    for edition, path in (("demo-1.02", args.demo_save), ("retail-2.10", args.retail_save)):
        compare(args.research, args.dosbox, edition, path.read_bytes())


if __name__ == "__main__":
    main()
