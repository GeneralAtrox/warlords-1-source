"""Verify original map-page keys and saved camera positions on both Warlords boards."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile

from compare_armies import VERSIONS, View
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_saves import LAYOUT
from compare_turns import setup_trace
from compare_world_start import extract


def compare(edition, library, research, dosbox, base, windows, dos, pictures):
    import win32con
    import win32gui
    from replay_board_saves import replay

    demo = edition == "demo-1.02"
    keys = (0x149, 0x151, 0x147, 0x14f)
    win_keys = (win32con.VK_PRIOR, win32con.VK_NEXT, win32con.VK_HOME, win32con.VK_END)
    lib = ct.CDLL(str(library))
    read, write, filename, slot, label, seg, _, _, ds = LAYOUT[edition]
    _, _, _, _, _, _, _, _, _, _, _, leader, _, view_words = VERSIONS[edition]
    binary = research / edition / EDITIONS[edition][0]
    image = binary.read_bytes()
    t = Trace()
    t.capture("pool", seg, 2)
    t.execute(dosbox, research, edition)
    relocation = int.from_bytes(t.captures["pool"], "little") - struct.unpack_from("<H", image, ds+seg)[0]
    native = lib.w1_page_map
    native.argtypes = [ct.POINTER(View), ct.c_int]
    t = Trace()
    *_, keyboard = setup_trace(t, edition, relocation, image)
    t.write(leader, bytes(4))
    # Load the genuine map pool before exercising the original board repaint.
    initial = base.read_bytes()
    t.write(filename, b"BASE.SAV\0")
    t.invoke(read, [], 1)
    t.write(leader, bytes(4))
    t.write(0x958 if demo else 0xb8c, words([1]))
    cases = 0
    for x, y in ((0,0),(1,1),(4,4),(8,7),(9,8),(10,9),(40,50),(97,145),
                 (98,146),(99,147),(100,148),(107,154),(108,155)):
        for direction, key in enumerate(keys):
            view = View(x=x, y=y)
            lib.w1_center_viewport(ct.byref(view))
            for location, (name, _) in zip(view_words, View._fields_):
                t.write(location, words([getattr(view, name)]))
            t.group = f"{edition} {x},{y} scan {key:x}"
            event(t, keyboard, [key, 0])
            native(ct.byref(view), direction)
            for location, (name, _) in zip(view_words, View._fields_):
                t.expect(location, words([getattr(view, name)]))
            cases += 1
    t.execute(dosbox, research, edition, files={"BASE.SAV":initial})
    outputs = []
    sequences = ((2,), (3,), (0,), (1,), (0,2,2,3,1), ("n",2,0,3,1),
                 ("n",2,"-",3,1))
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        tables = folder / "SCEN.DAT"
        tables.write_bytes(extract(binary)[1])
        for i, sequence in enumerate(sequences):
            trace = Trace()
            *_, handler = setup_trace(trace, edition, relocation, image)
            trace.write(filename, b"BASE.SAV\0")
            trace.invoke(read, [], 1)
            trace.write(leader, bytes(4))
            trace.write(0x958 if demo else 0xb8c, words([1]))
            inputs = bytearray()
            for action in sequence:
                code = ord(action) if isinstance(action, str) else keys[action]
                event(trace, handler, [code, 0])
                inputs.extend((0, code & 255) if code > 255 else (code,))
            trace.write(label, initial[:16])
            trace.write(slot, words([0]))
            trace.write(filename, b"AFTER.SAV\0")
            trace.invoke(write, [], 1)
            result = trace.execute(dosbox, research, edition, files={"BASE.SAV":initial},
                                   output_files=["AFTER.SAV"])["AFTER.SAV"]
            outputs.append((base, result, 71, bytes(inputs)))
        def play(window, index):
            for action in sequences[index]:
                if isinstance(action, str):
                    win32gui.SendMessage(window, win32con.WM_CHAR, ord(action), 0)
                else:
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win_keys[action], 0)
        replay(windows, dos, tables, pictures, dosbox, outputs, play)
    print(f"{edition}: {cases} keyboard and viewport comparisons, 7 complete saves matched Windows and DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=EDITIONS)
    for name in ("library", "research", "dosbox", "base", "windows", "dos", "pictures"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    compare(**vars(parser.parse_args()))
