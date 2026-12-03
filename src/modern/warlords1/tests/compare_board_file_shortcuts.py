"""Verify the original DOS Alt+L and Alt+S board commands and slot transitions."""

import argparse
from pathlib import Path
import struct

from compare_board_options import prepare, write_entry
from compare_city_orders import address, event
from compare_endgame import hook
from compare_gameplay import words
from compare_saves import LAYOUT

RETAIL = "retail-2.10"
DEMO = "demo-1.02"


def compare_demo(research, dosbox):
    trace, keyboard, _ = prepare(research, dosbox, DEMO)
    hook(trace, "1000:4086", "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x580],ax; pop bp; .byte 0xcb")
    hook(trace, "1fb6:6c00", "inc word ptr [0x582]; .byte 0xcb")
    trace.write(0x958, words([1]))
    trace.write(0x20C8, bytes(2))
    trace.write(0x960, bytes(2))
    trace.write(0x582, bytes(2))
    for n, (scan, message) in enumerate(((0x126, 0x96E), (0x11F, 0x98C)), 1):
        trace.group = f"demo key {scan:#x}"
        event(trace, keyboard, [scan, 0])
        trace.expect(0x580, words([message, n]))
        trace.expect(0x960, bytes(2))
    trace.execute(dosbox, research, DEMO)
    print("Demo: Alt+L and Alt+S select separate unavailable notices and redraw the command panel.")


def compare_retail(research, dosbox, source):
    trace, keyboard, image = prepare(research, dosbox, RETAIL)
    modal, controls, mode = 0xB94, 0x9E74, 0x95FA
    panel, gold = 0xECE, 0x20E0
    far_globals, panel_mode = 0x92BA, 0xBC14
    load, save, file_name, slot, label, *_ = LAYOUT[RETAIL]
    for entry in ("3552:000c", "17f0:04c6", "17f0:0486", "169c:004c", "1888:0fca",
                  "1312:0ed8", "34b7:0370", "3587:020e", "34ef:023a", "1312:2016", "1a12:0214"):
        write_entry(trace, entry, b"\xb8\x01\x00\xcb")
    seg, offset = address("1312:23b8")
    pos = struct.unpack_from("<H", image, 8)[0] * 16 + seg * 16 + offset
    write_entry(trace, "1312:23b8", image[pos:pos + 4])
    hook(trace, "1000:059c", """
        push bp; mov bp,sp; mov ax,[bp+6]; mov [0x580],ax;
        inc word ptr [0x582]; pop bp; .byte 0xcb
    """)
    for entry, count_offset in (("16c7:0150", 0x584), ("2d3c:00b8", 0x586), ("19d8:0038", 0x588)):
        hook(trace, entry, f"inc word ptr [{count_offset}]; .byte 0xcb")
    hook(trace, "16e8:0504", """
        push bp; mov bp,sp; push bx; mov bx,[bp+6];
        mov word ptr [bx],0x454e; mov word ptr [bx+2],0x0057;
        mov ax,13; pop bx; pop bp; .byte 0xcb
    """)

    def button(control_id):
        event(trace, address("1312:11e0"), [control_id])

    def expect_button(index, control_id, enabled):
        trace.expect(panel + 22 * index, words([control_id, 0, enabled, 1]))

    def expect_closed():
        trace.expect(modal, bytes(2))
        trace.expect(controls, words([0x1A8A]))
        trace.expect(0x1A8A, words([0xDA4, 0xE54, 0xFF0, 0xFEE]))

    trace.write(0x580, bytes(10))
    trace.write(0xB8C, words([1]))
    trace.write(0x2A04, bytes(2))
    trace.write(modal, bytes(2))
    trace.write(0xACD4, words([640, 200]))
    trace.write(0xB2E8, b"\0")
    event(trace, address("1000:008e"))
    trace.write(file_name, b"WAR1.SAV\0")
    trace.invoke(load, [], 1)
    trace.capture("saved gold", gold, 2)
    trace.write(gold, words([-101]))

    trace.group = "Alt+L selects load mode and only compatible existing rows"
    event(trace, keyboard, [0x126, 0])
    trace.expect(modal, words([1]))
    trace.expect(controls, words([0x1A8A]))
    trace.expect(0x1A8A, words([panel, 0x1972, 0xFEC, 0x1A6E]))
    trace.expect(mode, words([0]))
    trace.expect(slot, words([-1]))
    expect_button(1, 0x20, 1)
    expect_button(3, 0x22, 0)
    for i in range(8):
        expect_button(5 + i, 0x24 + i, int(i == 0))

    trace.group = "Escape leaves the dialog open and Cancel returns without loading"
    event(trace, keyboard, [27, 0])
    trace.expect(modal, words([1]))
    button(0x20)
    expect_closed()
    trace.expect(gold, words([-101]))
    trace.expect(0x580, words([2, 1, 0, 0, 0]))

    trace.group = "Alt+L loads a chosen campaign and removes the prior army selection"
    event(trace, keyboard, [0x126, 0])
    button(0x24)
    trace.expect(slot, words([0]))
    trace.expect(mode, words([0]))
    expect_button(3, 0x22, 1)
    trace.write(0xB2E2, words([0x600, 0xFFFF]))
    button(0x22)
    expect_closed()
    trace.expect(0xB2E2, bytes(4))
    trace.expect(panel_mode, words([999]), far_globals)
    trace.expect(0x580, words([2, 2, 1, 1, 1]))
    trace.capture("loaded gold", gold, 2)
    trace.write(slot, words([0]))
    trace.write(label, source[:16])
    trace.write(file_name, b"CHECK.SAV\0")
    trace.invoke(save, [], 1)

    trace.group = "Alt+S arms save rows and writes a named campaign through Save"
    event(trace, keyboard, [0x11F, 0])
    trace.expect(modal, words([1]))
    trace.expect(mode, words([1]))
    event(trace, keyboard, [27, 0])
    trace.expect(modal, words([1]))
    for i in range(8):
        expect_button(5 + i, 0x24 + i, 1)
    button(0x26)
    trace.expect(slot, words([2]))
    expect_button(2, 0x21, 1)
    trace.write(panel_mode, words([5]), far_globals)
    button(0x21)
    expect_closed()
    trace.expect(panel_mode, words([5]), far_globals)
    trace.expect(0x580, words([2, 3, 1, 1, 1]))

    files = {"WAR1.SAV": source, "WAR2.SAV": b"OTHER".ljust(16, b"\0") + words([1999])}
    out = trace.execute(dosbox, research, RETAIL, files=files, output_files=["CHECK.SAV", "WAR3.SAV"])
    assert trace.captures["saved gold"] == trace.captures["loaded gold"]
    assert out["CHECK.SAV"] == source
    assert out["WAR3.SAV"][:4] == b"NEW\0"
    assert out["WAR3.SAV"][16:] == source[16:]
    print(f"Retail: original Alt+L/Alt+S dispatch, eligibility, Cancel, Load/Save and all {len(source):,} save bytes matched.")
    return out["WAR3.SAV"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--research", required=True, type=Path, help="Warlords 1 decompilation directory")
    parser.add_argument("--dosbox", required=True, type=Path, help="background DOSBox launcher")
    parser.add_argument("save", type=Path, help="an original retail campaign save")
    args = parser.parse_args()
    compare_demo(args.research, args.dosbox)
    compare_retail(args.research, args.dosbox, args.save.read_bytes())


if __name__ == "__main__":
    main()
