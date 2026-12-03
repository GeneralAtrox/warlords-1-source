"""Compare strategic focus steps, sprite coordinates, waits and viewport words with DOS."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_armies import I, View, VERSIONS
from compare_city_orders import address
from compare_endgame import hook
from compare_gameplay import Trace, words


class Marker(ct.Structure):
    _fields_ = [("x", I), ("y", I)]


Step = ct.CFUNCTYPE(None, ct.c_void_p, Marker, Marker)


def compare(lib, research, dosbox, edition):
    demo = edition == "demo-1.02"
    source = "1000:a8d4" if demo else "1b90:0aee"
    marker = 0xa0be if demo else 0xae26
    copy = 0x99c0 if demo else 0xa6b0
    draw = "1fb6:e442" if demo else "34ef:00ac"
    wait = "1fb6:f7dc" if demo else "366c:0006"
    lib.w1_center_board_focus.argtypes = [ct.POINTER(View), ct.POINTER(Marker), I, I, Step, ct.c_void_p]
    t = Trace()
    for entry in (("1000:7222", "1000:71e2") if demo else ("17f0:04c6", "17f0:0486")):
        hook(t, entry, ".byte 0xcb")
    t.pointer(copy, 0x560)
    t.write(0x560, b"\xcb")
    hook(t, wait, "inc word ptr [0x548]; .byte 0xcb")
    hook(t, draw, """
        push bp; mov bp,sp; push bx; mov bx,[0x540];
        mov ax,[bp+10]; mov [bx],ax; mov ax,[bp+12]; mov [bx+2],ax;
        add bx,4; mov [0x540],bx; pop bx; pop bp; .byte 0xcb
    """)
    for start, target in [((0,0),(4,4)), ((0,0),(13,19)), ((40,30),(3,1)),
                          ((100,148),(112,156)), ((20,30),(-2,-2)), ((209,152),(230,171))]:
        t.group = f"{edition} marker {start} to focus {target}"
        view, pos, steps = View(), Marker(*start), []
        def track(_, old, new):
            steps.append(((old.x, old.y), (new.x, new.y)))
        assert lib.w1_center_board_focus(ct.byref(view), ct.byref(pos), *target, Step(track), None) == 1
        assert all(old == (start if i == 0 else steps[i-1][1]) for i, (old, _) in enumerate(steps))
        t.write(marker, words(start))
        t.write(0x540, words([0x600]))
        t.write(0x548, words([0]))
        t.invoke(address(source), list(target), 1)
        t.expect(marker, words([pos.x,pos.y]))
        t.expect(0x540, words([0x600 + 4 * len(steps)]))
        t.expect(0x548, words([2 * len(steps)]))
        if steps:
            t.expect(0x600, words(n for _, (mx,my) in steps for n in (411 + 2*mx, 7 + my)))
        for location, (field, _) in zip(VERSIONS[edition][-1], View._fields_):
            t.expect(location, words([getattr(view, field)]))
    t.execute(dosbox, research, edition)
    print(f"{edition}: original marker steps, draw positions, retrace calls and viewport matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    for edition in VERSIONS:
        compare(ct.CDLL(str(args.library.resolve())), args.research, args.dosbox, edition)
