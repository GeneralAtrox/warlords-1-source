"""Compare army selection timing, input position, and Disband with both original DOS releases."""

import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile
import time
from typing import NamedTuple

from compare_armies import Army, VERSIONS
from compare_army_cycle import Cycle
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_player_orders import Orders, PickTiming, Rules, mouse_hardware
from compare_saves import LAYOUT, SavedGame
from compare_turns import setup_trace
from compare_world_start import Setup, extract


class PickCase(NamedTuple):
    name: str
    steps: list
    mode: str
    confirm: bool
    removed: int
    save: bytes


def compare(a):
    ed = a.edition
    demo = int(ed == "demo-1.02")
    lib = ct.CDLL(str(a.library))
    a.output.mkdir(parents=True, exist_ok=True)
    ref = a.research / ed / EDITIONS[ed][0]
    raw = ref.read_bytes()
    tables = extract(ref)[1]
    table = a.output / "SCEN.DAT"
    table.write_bytes(tables)
    rules = Rules.from_buffer_copy(tables, tables.index(b"W1MOVE1\0") + 8)
    g, setup = SavedGame(), Setup()
    pool, tiles = (Army * 2000)(), (ct.c_uint16 * 17004)()
    g.prod.pool, g.prod.tiles = pool, tiles
    assert lib.w1_test_read_tables(bytes(table), ct.byref(ct.c_int()), ct.byref(g), ct.byref(setup))
    load, save, path, slot, label, ps, _, _, ds = LAYOUT[ed]
    initial = a.base.read_bytes()
    q = Trace()
    q.capture("pool", ps, 2)
    q.execute(a.dosbox, a.research, ed)
    base = int.from_bytes(q.captures["pool"], "little") - struct.unpack_from("<H", raw, ds + ps)[0]
    key = address("1000:29c6" if demo else "1312:0540")
    classifier = address("1fb6:b40c" if demo else "31e1:0042")
    mouse_click = address("1fb6:b8e8" if demo else "3232:000e")
    menu = address("1fb6:5d2e" if demo else "2c5c:000c")
    button = address("1000:358a" if demo else "1312:11e0")
    _, _, _, _, _, segword, _, _, _, mode, _, leader, members, view = VERSIONS[ed]
    limits = (15, 14, 13, 12, 8, 6)
    vp = 0x960 if demo else 0xB94

    def restore(entry):
        start = 16 * (struct.unpack_from("<H", raw, 8)[0] + entry[0]) + entry[1]
        t.command(1, *entry, 4, raw[start : start + 4])

    def start():
        nonlocal t
        t = Trace()
        setup_trace(t, ed, base, raw)
        restore(menu)
        restore(address("1000:441e" if demo else "1312:23b8"))
        for adr in (
            ("1000:868e", "1000:32e2", "1000:3c34")
            if demo
            else ("1888:0fca", "1312:0ed8", "1312:1ab4")
        ):
            t.command(1, *address(adr), 4, bytes.fromhex("b8 01 00 cb"))
        t.write(0x718, b"\xcb")
        t.pointer(0xAA06 if demo else 0xB7D8, 0x718)
        hook(t, "1000:413e" if demo else "1312:20d8", f"mov word ptr [{vp}],1; .byte 0xcb")
        if not demo:
            # Control only the emulated hardware inputs; leave all game selection,
            # threshold lookup, calibrator loop and group-flag logic intact.
            hook(
                t,
                "39e5:2ef2",
                "push bp;mov bp,sp;mov bx,[bp+8];mov ax,[0x740];mov [bx],ax;mov ax,[0x742];mov [bx+2],ax;xor ax,ax;pop bp;.byte 0xcb",
            )
            hook(t, "39e5:2ede", "mov ax,[0x744];.byte 0xcb")

    t = None
    start()

    def open_pair():
        nonlocal o, timing
        t.write(path, b"BASE.SAV\0")
        t.invoke(load, [], 1)
        t.write(0x958 if demo else 0xB8C, words([1]))
        t.write(vp, bytes(2))
        t.write(0x20C8 if demo else 0x2A04, bytes(2))
        t.write(EDITIONS[ed][-1], words([71, 0]))
        t.write(mode, bytes(2))
        t.write(leader, bytes(4))
        t.write(members, bytes(32))
        if not demo:
            t.write(0x4512, words([0, 0, -1, -1]))
        assert lib.w1_test_load(bytes(a.base), demo, ct.byref(g))
        o, cycle, seed = Orders(), Cycle(), ct.c_uint32(71)
        lib.w1_open_player_orders(ct.byref(o), demo, ct.byref(g), ct.byref(rules), ct.byref(seed))
        assert lib.w1_next_group(ct.byref(o), ct.byref(cycle))
        event(t, key, [ord("n"), 0])
        event(t, key, [ord("-"), 0])
        lib.w1_deselect_player_army(ct.byref(o))
        event(t, address("1000:8fe0" if demo else "1a12:02d0"))
        t.expect(0xBC2E, words([3]), 0x886E if demo else 0x93A8)
        timing = PickTiming(0, 0, -1, -1, 5, 0)
        return g.view.x, g.view.y

    def verify_pick():
        def offset(p):
            return ct.addressof(p.contents) - ct.addressof(pool) if p else None

        if not demo:
            t.expect(0x4512, struct.pack("<Ihh", timing.previous, timing.x, timing.y))
        t.expect(mode, words([o.selection.group]))
        t.expect_pool_pointers(leader, segword, [offset(o.selection.leader)])
        t.expect_pool_pointers(members, segword, [offset(p) for p in o.selection.slot])
        t.expect_pool_pointers(0xA546 if demo else 0xB2B6, segword, [offset(o.hero)])

    def pick(k, ticks, alt=0, target=None, click=False):
        timing.ticks, timing.alt = ticks, alt
        x, y = target or (g.view.x, g.view.y)
        if not demo:
            t.write(0x740, struct.pack("<IHH", ticks, 8 if alt else 0, 0))
            t.write(0x208A, words([timing.speed]))
        if click:
            t.invoke(mouse_click, [1], 1)
        else:
            event(t, key, [k, 0])
        result = lib.w1_pick_player_army(ct.byref(o), ct.byref(timing), x, y, k, k in (42, 0x144))
        verify_pick()
        return result

    o, timing = Orders(), PickTiming()
    cases = []
    x, y = open_pair()
    for speed in range(7):
        timing.speed = speed
        delta = limits[min(speed, 5)]
        for d in (
            -delta - 1,
            -delta,
            -delta + 1,
            0,
            delta - 1,
            delta,
            delta + 1,
            32767,
            32768,
            65535,
        ):
            t.group = f"speed={speed}, delta={d}"
            timing.x, timing.y = x, y
            timing.previous = 0x2FFFE
            if not demo:
                t.write(0x4512, struct.pack("<Ihh", timing.previous, x, y))
            assert pick(ord("+"), (timing.previous + d) & 0xFFFFFFFF)
            assert bool(o.selection.group) == (
                not demo and (d == 32768 or abs(d if d != 65535 else -1) < delta)
            )
    for k in (42, 0x144):
        for d in (1, 40):
            t.group = f"explicit key={k} followed by {d} ticks"
            pick(k, 74000)
            assert o.selection.group
            pick(0x143, k + d)
            assert bool(o.selection.group) == (not demo and d == 1)
    # With a real mouse, the keyboard's cached Pick reads the current physical
    # pointer. Exercise a legal empty neighbor while the keyboard points at
    # the friendly stack, then the visual edges and normal mouse dispatch.
    mouse_hardware(t, demo, ref)
    restore(address("1fb6:b8aa" if demo else "31e1:04e0"))
    t.command(1, (0x40 - base) & 0xFFFF, 0x17, 1, b"\0")

    def point(px, py):
        t.write(0x1BA2 if demo else 0x24A8, words([px, py]))
        t.invoke(classifier, [], 1)
        cx, cy = ct.c_int16(), ct.c_int16()
        # Compare the game's actual adjusted mouse coordinates, including the
        # sprite-specific hotspot before division. Use the same raw reader
        # on real coast, army, minimap and command-strip pixel boundaries.
        t.invoke(address("1fb6:b3ce" if demo else "31e1:0004"), [0x750, 0x752], 1)
        shape = lib.w1_player_pointer_tile(ct.byref(o), px, py, 0, ct.byref(cx), ct.byref(cy))
        t.expect(0x750, words([px + rules.hotspot[shape][0], py + rules.hotspot[shape][1]]))
        return cx.value, cy.value

    center = ((x - g.view.left) * 40 + 20, (y - g.view.top) * 20 + 10)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        tx, ty = x + dx, y + dy
        if not any(
            (p.x, p.y) == (tx, ty) and p.owner == g.prod.player for p in pool[: g.prod.high]
        ):
            empty = (center[0] + dx * 40, center[1] + dy * 20)
            break
    target = point(*empty)
    assert target != (x, y) and not pick(0x143, 0x5000, target=target)
    target = point(*center)
    assert target == (x, y) and pick(0x143, 0x5001, target=target)
    assert not o.selection.group
    for px, py in (
        (8, 5),
        (9, 6),
        (45, 22),
        (365, 163),
        (367, 5),
        (404, 164),
        (405, 1),
        (623, 164),
        (624, 165),
    ):
        point(px, py)
    t.execute(a.dosbox, a.research, ed, files={"BASE.SAV": initial})

    # Retain original saves after actual menu/confirmation dispatch. Use fresh
    # DOS and native sessions so the cycle cursor and selection cache restart.
    def save_case(i, name, steps, mode):
        start()
        open_pair()
        if mode.startswith("mouse"):
            mouse_hardware(t, demo, ref)
            restore(address("1fb6:b8aa" if demo else "31e1:04e0"))
            t.command(1, (0x40 - base) & 0xFFFF, 0x17, 1, b"\0")
        for k, ticks, alt in steps:
            if mode.startswith("mouse"):
                where = point(*(empty if mode == "mouse-away" else center))
                if mode == "mouse-mask":
                    timing.ticks, timing.alt = ticks, alt
                    if not demo:
                        t.write(0x740, struct.pack("<IHH", ticks, 0, 0))
                        t.write(0x208A, words([timing.speed]))
                    t.invoke(mouse_click, [k], 1)
                    lib.w1_order_player_mouse(ct.byref(o), ct.byref(timing), *center, k)
                    verify_pick()
                    continue
                assert bool(
                    pick(k, ticks, alt, where, mode in ("mouse-fast", "mouse-alt"))
                ) == (mode != "mouse-away")
            else:
                assert pick(k, ticks, alt)
        event(t, key, [ord("q"), 0])
        event(t, menu)
        pending = lib.w1_request_disband(ct.byref(o))
        removed = 0
        if pending:
            assert pending == 1
            event(t, button, [0x30])
            before = sum(u.owner == g.prod.player for u in pool[: g.prod.high])
            lib.w1_disband_selected_armies(ct.byref(o))
            removed = before - sum(u.owner == g.prod.player for u in pool[: g.prod.high])
        t.expect(0, ct.string_at(pool, g.prod.high * 24), ps)
        out = f"P{i}.SAV"
        t.write(label, initial[:16])
        t.write(slot, words([0]))
        t.write(path, out.encode() + b"\0")
        t.invoke(save, [], 1)
        expected = t.execute(
            a.dosbox, a.research, ed, files={"BASE.SAV": initial}, output_files=[out]
        )[out]
        native = a.output / "NATIVE.SAV"
        assert (
            lib.w1_test_save(bytes(native), demo, ct.byref(g)) and native.read_bytes() == expected
        )
        (a.output / out).write_bytes(expected)
        cases.append(PickCase(name, steps, mode, bool(pending), removed, expected))

    save_case(0, "isolated F9", [(0x143, 0x5000, 0)], "keys")
    save_case(1, "rapid F9", [(0x143, 0x5000, 0), (0x143, 0x5001, 0)], "keys")
    save_case(2, "slow plus", [(43, 0x5000, 0), (43, 0x5040, 0)], "slow")
    save_case(3, "Alt pick", [(0x143, 0x5000, 1)], "keys-alt")
    save_case(4, "rapid mouse", [(0, 0x5000, 0), (0, 0x5001, 0)], "mouse-fast")
    save_case(5, "keyboard with mouse elsewhere", [(0x143, 0x5000, 0)], "mouse-away")
    save_case(6, "keyboard with mouse over stack", [(0x143, 0x5000, 0)], "mouse-over")
    save_case(7, "Alt mouse", [(0, 0x5000, 1)], "mouse-alt")
    save_case(8, "secondary click with no selection", [(2, 0x5000, 0)], "mouse-mask")
    save_case(9, "secondary click on selected army", [(1, 0x5000, 0), (2, 0x5040, 0)], "mouse-mask")
    save_case(10, "two-button press on selected army", [(1, 0x5000, 0), (3, 0x5040, 0)], "mouse-mask")
    assert cases[8].removed == 1
    assert (cases[9].removed == 0) == bool(demo)
    assert (cases[10].removed == 0) == (not demo)
    assert cases[0].removed == cases[2].removed == cases[6].removed == 1 and cases[5].removed == 0
    for i in (1, 3, 4, 7):
        assert (cases[i].removed > 1) == (not demo)
    if not demo:
        # BIOS samples at initial entry, the next tick, then after the actual
        # 100,000-iteration loop. The second call must reuse the cached rating.
        c = Trace()
        hook(
            c,
            "39e5:2ef2",
            "push bp;mov bp,sp;push si;mov si,[0x744];shl si,1;shl si,1;mov bx,[bp+8];mov ax,[si+0x748];mov [bx],ax;mov ax,[si+0x74a];mov [bx+2],ax;inc word ptr [0x744];pop si;pop bp;.byte 0xcb",
        )
        for elapsed in (*range(33), 65535):
            c.group = f"calibration elapsed {elapsed}"
            c.write(0x744, bytes(2))
            times = (0xFFFE, 0xFFFE, 0xFFFF, 0xFFFF + elapsed)
            c.write(0x748, struct.pack("<4I", *times))
            c.write(0x794, words([-1]))
            rating = lib.w1_calculate_speed_class(elapsed)
            c.invoke(address("1224:02eb"), [], rating)
            c.expect(0x794, words([rating]))
            c.invoke(address("1224:02eb"), [], rating)
            c.expect(0x744, words([4]))
        c.execute(a.dosbox, a.research, ed)
    if a.windows:
        from board_pick_input import replay_mouse_and_keys

        play(a, table, cases, center, empty)
        replay_mouse_and_keys(a, table, cases, center, empty)
    (a.output / "picks.tsv").write_text(
        "original\tinput\ttroops removed\n"
        + "".join(f"P{i}.SAV\t{r.name}\t{r.removed}\n" for i, r in enumerate(cases))
    )
    print(
        f"{ed}: 70 timed boundaries; explicit key history, mouse hotspot and Alt matched; {len(cases)} complete original Disband saves."
    )


def play(a, table, cases, center, empty):
    import win32con as w, win32gui as gui
    from check_board_window import click, game_window, pointer
    from compare_board_turns import verify

    def windows_inputs(window, r):
        steps, mode, pending = r.steps, r.mode, r.confirm
        for ch in "n-":
            gui.SendMessage(window, w.WM_CHAR, ord(ch), 0)
        if mode.startswith("mouse"):
            _, _, cw, ch = gui.GetClientRect(window)
            width, height = min(cw, ch * 4 // 3), min(ch, cw * 3 // 4)
            px, py = empty if mode == "mouse-away" else center
            pos = ((cw - width) // 2 + (px * width + 639) // 640) | (
                ((ch - height) // 2 + (py * height + 199) // 200) << 16
            )
            gui.SendMessage(window, w.WM_MOUSEMOVE, 0, pos)
        for i, (k, _, alt) in enumerate(steps):
            if mode in ("slow", "mouse-mask") and i:
                time.sleep(1.0)
            if alt:
                gui.SendMessage(window, w.WM_SYSKEYDOWN, w.VK_MENU, 1 << 29)
            if mode in ("mouse-alt", "mouse-fast"):
                click(window, *center)
            elif mode == "mouse-mask":
                down, up = ((w.WM_LBUTTONDOWN, w.WM_LBUTTONUP) if k == 1 else
                            (w.WM_RBUTTONDOWN, w.WM_RBUTTONUP))
                pointer(window, down, k, *center)
                pointer(window, up, 0, *center)
            elif k == 0x143:
                gui.SendMessage(window, w.WM_KEYDOWN, w.VK_F9, 0)
            else:
                gui.SendMessage(window, w.WM_CHAR, k, 0)
            if alt:
                gui.SendMessage(window, w.WM_SYSKEYUP, w.VK_MENU, 1 << 29)
        gui.SendMessage(window, w.WM_CHAR, ord("q"), 0)
        if pending:
            gui.SendMessage(window, w.WM_CHAR, ord("y"), 0)

    for row in cases:
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "WINDOW.SAV"
            with game_window([a.windows, table, a.pictures, a.base, out, "--seed", "71"]) as (
                win,
                process,
            ):
                windows_inputs(win, row)
                gui.SendMessage(win, w.WM_KEYDOWN, w.VK_ESCAPE, 0)
                assert process.wait(timeout=10) == 0, (row.name, process.stderr.read())
            verify(out, row.save)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("edition", choices=EDITIONS)
    for n in ("library", "research", "dosbox", "base", "output"):
        p.add_argument(n, type=lambda v: Path(v).resolve())
    for n in ("windows", "dos", "pictures"):
        p.add_argument("--" + n, type=lambda v: Path(v).resolve())
    a = p.parse_args()
    if any((a.windows, a.dos, a.pictures)) and not all((a.windows, a.dos, a.pictures)):
        p.error("Supply both graphical executables and the pictures directory.")
    compare(a)
