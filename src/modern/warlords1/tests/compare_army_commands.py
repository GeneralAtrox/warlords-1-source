"""Replay original Disband, Capital, Center and Deselect controls on genuine Illuria saves."""

import argparse
import ctypes as ct
import heapq
from pathlib import Path
import struct

from compare_armies import Army, VERSIONS
from compare_army_cycle import Cycle
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Orders, Rules
from compare_saves import SavedGame, LAYOUT
from compare_turns import setup_trace
from compare_world_start import Setup, extract

VECTORS = ((0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1))
DIRECTIONS = "89632147"


def rendezvous(g, o, units, tiles, rules):
    """Find legal one-tile orders for this hero to join a friendly unit."""
    hero = o.selection.leader.contents
    friendly = {
        (a.x, a.y)
        for a in units[: g.prod.high]
        if a.owner == g.prod.player and 0 <= a.x and a.type != 15
    }
    queue = [(0, "", hero.x, hero.y)]
    best = {}
    while queue:
        spent, steps, x, y = heapq.heappop(queue)
        if best.get((x, y), 100) <= spent:
            continue
        best[x, y] = spent
        if (x, y) in friendly and steps:
            return steps
        for i, (dx, dy) in enumerate(VECTORS):
            nx, ny = x + dx, y + dy
            if not (0 <= nx < 109 and 0 <= ny < 156):
                continue
            tile = tiles[ny * 109 + nx]
            terrain = rules.terrain[tile & 127]
            if (
                (tile & 0x800 or terrain == 10) and (tile >> 7) & 15 != g.prod.player
            ) or terrain in (1, 2, 3):
                continue
            cost = rules.costs[15][terrain]
            if cost >= 66 or spent + cost >= hero.moves:
                continue
            heapq.heappush(queue, (spent + cost, steps + DIRECTIONS[i], nx, ny))
    raise ValueError("No friendly troop within the hero's current moves")


def compare(a):
    ed, demo = a.edition, int(a.edition == "demo-1.02")
    lib = ct.CDLL(str(a.library))
    work = a.output
    work.mkdir(parents=True, exist_ok=True)
    ref = a.research / ed / EDITIONS[ed][0]
    image = ref.read_bytes()
    data = extract(ref)[1]
    table = work / "SCEN.DAT"
    table.write_bytes(data)
    rules = Rules.from_buffer_copy(data, data.index(b"W1MOVE1\0") + 8)
    g, setup = SavedGame(), Setup()
    units, tiles = (Army * 2000)(), (ct.c_uint16 * 17004)()
    g.prod.pool, g.prod.tiles = units, tiles
    assert lib.w1_test_read_tables(bytes(table), ct.byref(ct.c_int()), ct.byref(g), ct.byref(setup))

    def reset():
        assert lib.w1_test_load(bytes(a.base), demo, ct.byref(g))
        o, cycle, seed = Orders(), Cycle(), ct.c_uint32(71)
        lib.w1_open_player_orders(ct.byref(o), demo, ct.byref(g), ct.byref(rules), ct.byref(seed))
        return o, cycle, seed

    o, cycle, seed = reset()
    names = {}
    for i in range(1, g.prod.high + 1):
        lib.w1_next_group(ct.byref(o), ct.byref(cycle))
        group = [p.contents.type for p in o.selection.slot if p]
        if group == [15]:
            names.setdefault("hero", i)
        if 15 in group and len(group) > 1:
            names.setdefault("mixed", i)
        if 15 not in group and len(group) > 1:
            names.setdefault("pair", i)
        if 15 not in group:
            names.setdefault("ordinary", i)
        if {"hero", "mixed", "pair", "ordinary"} <= names.keys():
            break
    assert {"hero", "pair", "ordinary"} <= names.keys()
    # Keep the starting bytes untouched. If a mixed group does not already
    # exist, issue legal directional orders on the original board to form one.
    n = lambda kind: "n" * names[kind]
    if "mixed" in names:
        mixed = n("mixed")
    else:
        o, cycle, seed = reset()
        for _ in range(names["hero"]):
            lib.w1_next_group(ct.byref(o), ct.byref(cycle))
        path = rendezvous(g, o, units, tiles, rules)
        for direction in path:
            assert lib.w1_step_player_army(ct.byref(o), DIRECTIONS.index(direction))
        target = o.selection.leader.contents.x, o.selection.leader.contents.y
        for steps in range(1, g.prod.high + 1):
            assert lib.w1_next_group(ct.byref(o), ct.byref(cycle))
            u = o.selection.leader.contents
            if (u.x, u.y) == target:
                assert o.selection.group and o.hero
                break
        else:
            raise ValueError("Moved hero did not reappear in the army cycle")
        mixed = n("hero") + path + "n" * steps
    settings = [
        ("empty", "qc -q"),
        ("hero protected", n("hero") + "q!"),
        ("decline", n("pair") + "qN"),
        ("whole stack", n("pair") + "qY"),
        ("one troop", n("pair") + "TqY"),
        ("heroes survive", mixed + "qY"),
        ("center preserves selection", n("ordinary") + "c "),
        ("deselect keeps camera", n("pair") + "c-q"),
        ("center command button", n("pair") + "c@"),
        ("F9 single troop", n("pair") + "-JqY"),
        ("F10 whole stack", n("pair") + "-KqY"),
    ]
    read, write, path, slot, label, pool_seg, _, _, ds = LAYOUT[ed]
    q = Trace()
    q.capture("seg", pool_seg, 2)
    q.execute(a.dosbox, a.research, ed)
    base = (
        int.from_bytes(q.captures["seg"], "little")
        - struct.unpack_from("<H", image, ds + pool_seg)[0]
    )
    key = address("1000:29c6" if demo else "1312:0540")
    menu = address("1fb6:5d2e" if demo else "2c5c:000c")
    button = address("1000:358a" if demo else "1312:11e0")
    closer = address("1000:441e" if demo else "1312:23b8")
    _, _, _, _, _, segword, _, _, _, group_mode, _, leader, members, _ = VERSIONS[ed]
    chooser = address("1fb6:559a" if demo else "2b32:036a")
    viewport = 0x960 if demo else 0xB94
    initial = a.base.read_bytes()
    for idx, (case, actions) in enumerate(settings):
        t = Trace()
        setup_trace(t, ed, base, image)

        def restore(entry):
            at = 16 * struct.unpack_from("<H", image, 8)[0] + 16 * entry[0] + entry[1]
            t.command(1, *entry, 4, image[at : at + 4])

        restore(menu)
        restore(closer)
        # Capture the original confirmation ID, retain the nonzero modal flag,
        # and acknowledge the informational hero warning as the GUI would.
        from compare_endgame import hook

        hook(
            t,
            "1000:413e" if demo else "1312:20d8",
            f"push bp;mov bp,sp;mov ax,[bp+6];mov [0x700],ax;mov word ptr [{viewport}],1;pop bp;.byte 0xcb",
        )
        hook(
            t,
            "1000:4086" if demo else "1312:2016",
            "push bp;mov bp,sp;mov ax,[bp+6];mov [0x702],ax;pop bp;.byte 0xcb",
        )
        for target in ("1000:868e", "1000:32e2") if demo else ("1888:0fca", "1312:0ed8"):
            t.command(1, *address(target), 4, bytes.fromhex("b8 01 00 cb"))
        t.write(path, b"BASE.SAV\0")
        t.invoke(read, [], 1)
        t.write(0x958 if demo else 0xB8C, words([1]))
        t.write(0x20C8 if demo else 0x2A04, bytes(2))
        t.write(viewport, bytes(2))
        t.write(0x700, bytes(4))
        if not demo:
            t.write(0x4516, words([-1, -1]))
        t.write(EDITIONS[ed][-1], words([71, 0]))
        o, cycle, seed = reset()
        pending = 0
        removed = 0
        for action in actions:
            t.group = f"{case}, {action!r}"
            if action == "n":
                event(t, key, [ord("n"), 0])
                lib.w1_next_group(ct.byref(o), ct.byref(cycle))
            elif action in "qc":
                event(t, key, [ord(action), 0])
                t.expect(
                    0xBC12, words([0x1D if action == "q" else 0x1B]), 0x878E if demo else 0x92B8
                )
                event(t, menu)
                if action == "c":
                    lib.w1_focus_player_capital(ct.byref(g))
                else:
                    pending = lib.w1_request_disband(ct.byref(o))
                    t.expect(0x700, words([10 if pending == 1 else 0]))
                    if pending == 2:
                        ptr = image.index(b"You cannot disband heroes!", ds) - ds
                        t.expect(0x702, words([ptr]))
            elif action in "YN":
                assert pending == 1
                event(t, button, [0x30 if action == "Y" else 0x31])
                if action == "Y":
                    before = sum(u.owner == g.prod.player for u in units[: g.prod.high])
                    lib.w1_disband_selected_armies(ct.byref(o))
                    removed = before - sum(u.owner == g.prod.player for u in units[: g.prod.high])
                pending = 0
            elif action == "!":
                assert pending == 2
                pending = 0
            elif action in "JK":
                # The normal redraw classifies the keyboard cursor after minus
                # clears the leader. The fixture skips the blit in that redraw.
                t.command(
                    1,
                    *address("1000:3c34" if demo else "1312:1ab4"),
                    4,
                    bytes.fromhex("b8 01 00 cb"),
                )
                t.write(0x718, b"\xcb")
                t.pointer(0xAA06 if demo else 0xB7D8, 0x718)
                event(t, address("1000:8fe0" if demo else "1a12:02d0"))
                t.expect(0xBC2E, words([3]), 0x886E if demo else 0x93A8)
                event(t, key, [0x143 if action == "J" else 0x144, 0])
                assert lib.w1_select_player_tile(ct.byref(o), g.view.x, g.view.y, action == "K")
            elif action == "T":
                # Select one friendly troop through the original picker. The
                # existing graphical board exposes this on Enter or a tile click.
                t.invoke(chooser, [0], 1)
                assert lib.w1_order_player_tile(ct.byref(o), g.view.x, g.view.y, 0)
            elif action == " " or action == "@":
                if action == " ":
                    event(t, key, [32, 0])
                else:
                    event(t, button, [4])
                lib.w1_center_selected_army(ct.byref(g.view), o.selection.leader)
            elif action == "-":
                event(t, key, [ord("-"), 0])
                lib.w1_deselect_player_army(ct.byref(o))
            else:
                d = DIRECTIONS.index(action)
                event(t, key, [ord(action), 0])
                assert lib.w1_step_player_army(ct.byref(o), d)
        if case in ("whole stack", "heroes survive"):
            assert removed
        if case in ("one troop", "F9 single troop"):
            assert removed == 1
        if case == "F10 whole stack":
            assert removed > 1
        if case == "heroes survive":
            assert any(
                unit.type == 15
                and unit.owner == g.prod.player
                and unit.x == g.view.x
                and unit.y == g.view.y
                for unit in units[: g.prod.high]
            )
        t.expect(0, ct.string_at(units, g.prod.high * 24), pool_seg)
        t.expect(viewport, bytes(2))

        def offset(p):
            return ct.addressof(p.contents) - ct.addressof(units) if p else None

        t.expect(group_mode, words([o.selection.group]))
        t.expect_pool_pointers(leader, segword, [offset(o.selection.leader)])
        t.expect_pool_pointers(members, segword, [offset(p) for p in o.selection.slot])
        t.expect_pool_pointers(0xA546 if demo else 0xB2B6, segword, [offset(o.hero)])
        out = f"R{idx}.SAV"
        t.write(label, initial[:16])
        t.write(slot, words([0]))
        t.write(path, out.encode() + b"\0")
        t.invoke(write, [], 1)
        result = t.execute(
            a.dosbox, a.research, ed, files={"BASE.SAV": initial}, output_files=[out]
        )[out]
        assert lib.w1_test_save(bytes(work / "NATIVE.SAV"), demo, ct.byref(g))
        (work / out).write_bytes(result)
        actual = (work / "NATIVE.SAV").read_bytes()
        if actual != result:
            at = next(i for i, (v, w) in enumerate(zip(actual, result)) if v != w)
            raise AssertionError((ed, case, at, actual[at : at + 8], result[at : at + 8]))
    if a.windows:
        import win32con, win32gui
        from check_board_window import click
        from replay_board_saves import replay

        cases = []
        for i, (_, orders) in enumerate(settings):
            keys = orders.lower().replace("t", "\r").replace("!", "\r").replace("@", " ").encode()
            keys = keys.replace(b"j", b"\x00C").replace(b"k", b"\x00D")
            cases.append((a.base, (work / f"R{i}.SAV").read_bytes(), 71, keys))

        def play(window, i):
            for k in settings[i][1]:
                if k == "n":
                    click(window, 388, 125)
                elif k == "@":
                    click(window, 388, 108)
                elif k == "!":
                    click(window, 50, 193)
                elif k in "JK":
                    win32gui.SendMessage(
                        window,
                        win32con.WM_KEYDOWN,
                        win32con.VK_F9 if k == "J" else win32con.VK_F10,
                        0,
                    )
                elif k == "T":
                    win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RETURN, 0)
                elif k == "q" and settings[i][0] in ("decline", "heroes survive"):
                    click(window, 570, 183)
                elif k == "Y":
                    click(window, 45, 193)
                elif k == "N":
                    click(window, 190, 193)
                elif k in DIRECTIONS:
                    win32gui.SendMessage(
                        window, win32con.WM_KEYDOWN, win32con.VK_NUMPAD0 + int(k), 0
                    )
                else:
                    win32gui.SendMessage(window, win32con.WM_CHAR, ord(k), 0)

        replay(a.windows, a.dos, table, a.pictures, a.dosbox, cases, play)
    (work / "orders.tsv").write_text(
        "case\tfile\tinput\n"
        + "".join(f"{case}\tR{i}.SAV\t{keys}\n" for i, (case, keys) in enumerate(settings))
    )
    print(
        f"{ed}: eleven complete original camera and disband saves matched, including a mixed hero stack."
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("edition", choices=EDITIONS)
    for n in ("library", "research", "dosbox", "base", "output"):
        p.add_argument(n, type=lambda v: Path(v).resolve())
    for n in ("windows", "dos", "pictures"):
        p.add_argument("--" + n, type=lambda v: Path(v).resolve())
    args = p.parse_args()
    if any((args.windows, args.dos, args.pictures)) and not all(
        (args.windows, args.dos, args.pictures)
    ):
        p.error("Supply both builds and original pictures together.")
    compare(args)
