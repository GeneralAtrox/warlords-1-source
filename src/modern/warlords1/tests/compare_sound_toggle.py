"""Check the Sound and Observe options through the original keyboard decoder."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile

from compare_city_orders import event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT
from compare_turns import setup_trace


def compare(library, research, dosbox, edition, option, graphical=None):
    demo = edition == "demo-1.02"
    image = (research / edition / EDITIONS[edition][0]).read_bytes()
    _, _, _, _, _, pool, _, _, ds = LAYOUT[edition]
    lookup = Trace()
    lookup.capture("pool", pool, 2)
    lookup.execute(dosbox, research, edition)
    base = int.from_bytes(lookup.captures["pool"], "little") - struct.unpack_from("<H", image, ds+pool)[0]
    trace = Trace()
    *_, keyboard = setup_trace(trace, edition, base, image)
    if option == "sound":
        flag, menu = (0x17a8,0x146e) if demo else (0x208c,0x1cc6)
        on_action, off_action = (0x169d,0x1692) if demo else (0x1f65,0x1f5a)
        scan, key, native = 0x32, "M", library.w1_toggle_sound
    else:
        flag, menu = (0x17a6,0x1468) if demo else (0x2086,0x1cc0)
        on_action, off_action = (0x1453,0x1446) if demo else (0x1cab,0x1c9e)
        scan, key, native = 0x18, "O", library.w1_toggle_observe
    assert struct.unpack_from("<H",image,ds+flag)[0] == 1
    trace.write(0x958 if demo else 0xb8c, words([1]))
    trace.write(0x960 if demo else 0xb94, bytes(2))
    native.argtypes = [ct.POINTER(ct.c_int16)]
    native.restype = ct.c_char_p
    for initial in (-1, 0, 1, 2):
        state = ct.c_int16(initial)
        trace.write(flag, words([initial]))
        for _ in range(3):
            action = native(ct.byref(state))
            event(trace, keyboard, [0x100+scan,0])
            trace.expect(flag, words([state.value]))
            location = off_action if state.value else on_action
            trace.expect(menu, words([location]))
            trace.expect(location, action + b"\0")
    trace.execute(dosbox, research, edition)
    print(edition, option, "12 keyboard toggles matched the original state and next menu action")

    if graphical:
        from check_board_window import capture
        from compare_world_start import extract
        from replay_board_saves import replay
        import win32con
        import win32gui

        save, pictures, windows, dos = graphical
        read, write, filename, slot, label, *_ = LAYOUT[edition]
        before = save.read_bytes()
        t = Trace()
        *_, keyboard = setup_trace(t, edition, base, image)
        t.write(filename, b"BASE.SAV\0")
        t.invoke(read, [], 1)
        for _ in range(3):
            event(t, keyboard, [0x100+scan,0])
        t.write(label, before[:16])
        t.write(slot, words([0]))
        t.write(filename,b"AFTER.SAV\0")
        t.invoke(write,[],1)
        expected = t.execute(dosbox,research,edition,files={"BASE.SAV":before},
                             output_files=["AFTER.SAV"])["AFTER.SAV"]

        def play(window, _):
            screens = []
            for repeat in (False,True,False,False):
                flags = (1<<29) | ((1<<30) if repeat else 0)
                win32gui.SendMessage(window,win32con.WM_SYSKEYDOWN,ord(key),flags)
                win32gui.SendMessage(window,win32con.WM_SYSCHAR,ord(key.lower()),flags)
                screens.append(capture(window).tobytes())
            assert screens[0] == screens[1] == screens[3] and screens[0] != screens[2]

        with tempfile.TemporaryDirectory() as tmp:
            tables = Path(tmp)/"SCEN.DAT"
            tables.write_bytes(extract(research/edition/EDITIONS[edition][0])[1])
            replay(windows,dos,tables,pictures,dosbox,[(save,expected,71,bytes([0,scan])*3)],play)
        print(edition, option, "Windows toggles and DOS/Windows complete saves matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library","research","dosbox"):
        parser.add_argument(name,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    parser.add_argument("--graphical",type=lambda s: Path(s).resolve(),nargs=4,
                        metavar=("SAVE","PICTURES","WINDOWS","DOS"))
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for version in ([args.edition] if args.edition else EDITIONS):
        for option in ("sound","observe"):
            compare(lib,args.research.resolve(),args.dosbox.resolve(),version,option,args.graphical)
