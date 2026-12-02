"""Play the same first-turn hero move in both GUI builds and both original DOS games."""
import argparse
from pathlib import Path
import struct
import tempfile

from check_board_window import check as windows_board
from check_dos_board import check as dos_board
from compare_gameplay import Trace, words
from compare_player_orders import hardware
from compare_saves import LAYOUT


def compare(edition, windows, dos, tables, pictures, save, dosbox, research):
    demo = edition == "demo-1.02"
    original = save.read_bytes()
    first_army = 18 if demo else 20
    x, y, unit, owner, allowance, moves = struct.unpack_from("<hhbbbb", original, first_army)
    assert unit == 15 and moves == 12, "Use a new first-turn hero save"
    read, write, filename, slot, slot_name, *_ = LAYOUT[edition]
    trace = Trace()
    hardware(trace, demo)
    trace.write(filename, b"FIRST.SAV\0")
    trace.invoke(read, (), 1)
    if not demo:
        trace.write(0x4516, words([-1, -1]))
    trace.invoke((0xfb6, 0x559a) if demo else (0x1b32, 0x36a), (0,), 1)
    trace.invoke((0, 0xb582) if demo else (0xcdf, 0x2d2), (2, 1), 1)
    trace.write(slot, words([0]))
    trace.write(slot_name, original[:16])
    trace.write(filename, b"NEXT.SAV\0")
    trace.invoke(write, (), 1)
    expected = trace.execute(dosbox, research, edition, files={"FIRST.SAV": original},
                             output_files=["NEXT.SAV"])["NEXT.SAV"]
    result = struct.unpack_from("<hhbbbb", expected, first_army)
    assert result[:5] == (x + 1, y, unit, owner, allowance) and 0 < result[5] < moves
    with tempfile.TemporaryDirectory() as tmp:
        output = Path(tmp) / "NEXT.SAV"
        windows_board(windows, tables, pictures, save, order_output=output)
        assert output.read_bytes() == expected, "Windows save differs from the original"
        windows_board(windows, tables, pictures, output)
    assert dos_board(dos, tables, pictures, save, dosbox, issue_order=True) == expected
    assert save.read_bytes() == original
    print(f"{edition}: player moved from ({x},{y}) to ({x+1},{y}) with {result[5]} moves left; "
          f"Windows and DOS saved all {len(expected)} bytes identically to the original")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=LAYOUT)
    for field in ("windows", "dos", "tables", "pictures", "save", "dosbox", "research"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    compare(args.edition, *(getattr(args, name).resolve() for name in
                            ("windows", "dos", "tables", "pictures", "save", "dosbox", "research")))
