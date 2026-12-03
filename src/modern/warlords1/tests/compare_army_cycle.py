"""Replay the Next, Quit and Defend command bar against both DOS editions and both game boards."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, I, VERSIONS
from compare_board_endings import OriginalTurn, raze_capital
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_player_orders import Orders, Rules
from compare_saves import LAYOUT, SavedGame
from compare_turns import enter, setup_trace, Turns, ProductionDialog
from compare_recruitment import Rules as HeroRules, LAYOUT as HERO
from compare_world_start import Setup, extract


class Cycle(ct.Structure):
    _fields_ = [("x", I), ("y", I)]


def check_command_bar(args):
    """Read button rectangles and resolve pointer hits using the original UI code."""
    demo = args.edition == "demo-1.02"
    t = Trace()
    descriptor = 0x1282 if demo else 0x1a8a
    t.invoke(address("1000:4514" if demo else "155c:000e"), [], descriptor)
    t.write(0x9330 if demo else 0x9e74, words([descriptor]))
    t.command(1, *address("1000:58e2" if demo else "169c:004c"), 4, bytes.fromhex("b8 01 00 cb"))
    t.command(1, *address("1000:6d62" if demo else "16e8:1086"), 4, bytes.fromhex("b8 01 00 cb"))
    # The original UI uses the active picture's x/y offset to convert button
    # coordinates to screen coordinates. The command bar is on the main frame.
    t.write(0xa0c6 if demo else 0xae2e,words([0x710]))
    t.write(0x710,bytes(6))
    for button in (5,6,7):
        event(t,address("1000:3c8e" if demo else "1312:1b0e"),[button,0])
    hit = address("1000:3d78" if demo else "1312:1bf8")
    for button in (5,6,7):
        top = 118+16*(button-5)
        for x, y, expected in ((370,top,button),(405,top+14,button),(369,top,0),
                               (406,top,0),(388,top+15,0)):
            t.group = f"original command bar pixel {x},{y}"
            t.write(0x1ba2 if demo else 0x24a8,words([x,y]))
            t.invoke(hit,[],expected)
    t.execute(args.dosbox,args.research,args.edition)


def generate_retail(args, work):
    # Pass five rounds against seven computer opponents, raze the last human capital,
    # then use the game's Escape confirmation to return to human inspection.
    original = OriginalTurn(args, work)
    original.outputs = []
    original.init(single_human=True)
    original.collect()
    previous = "MIXED.SAV"
    for turn in range(1, 6):
        original.resume(previous, 70 + turn)
        t = original.trace
        decline = bytes.fromhex("b8 36 00 50 9a") + words([0x11e0, original.base+0x312]) + bytes.fromhex("83 c4 02 cb")
        t.command(1, 0x312, 0x236e, len(decline), decline)
        original.finish_turn()
        enter(t, original.seg, original.main, original.start, original.reports)
        previous = f"T{turn+1:02}.SAV"
        original.checkpoint(previous)
        original.collect()
        g = original.read(previous)
        assert g.turn == turn + 1 and not g.war_over and g.prod.player == 0
    original.resume(previous, 139)
    raze_capital(original, 0)
    t = original.trace
    hook(t, "16e8:0858", "mov word ptr [0x8c6],1; mov ax,1; .byte 0xcb")
    hook(t, "1312:2016", "push bp; mov bp,sp; cmp word ptr [bp+6],0xb6c; jne done; mov word ptr [0x8c6],1; done: pop bp; mov ax,1; .byte 0xcb")
    original.finish_turn()
    enter(t, original.seg, original.main, original.start, original.reports)
    original.checkpoint("BASE.SAV")
    original.collect()
    return work / "BASE.SAV"


def next_human(args, g, base_file, lib, data, work, image, relocation):
    """Take a real handoff, then press N from the incoming side's original search origin."""
    ed, demo = args.edition, int(args.edition == "demo-1.02")
    load, save, filename, slot, label, *_ = LAYOUT[ed]
    t = Trace()
    seg, main, start, signal, reports, keyboard = setup_trace(t, ed, relocation, image, production_choices=True)
    seed = ct.c_uint32(71)
    t.write(filename, b"BASE.SAV\0")
    t.invoke(load, [], 1)
    t.write(EDITIONS[ed][-1], bytes(seed))
    assert lib.w1_test_load(bytes(base_file), demo, ct.byref(g))
    heroes = HeroRules.from_buffer_copy(data[data.index(b"W1HERO1\0")+8:])
    turns, dialog = Turns(), ProductionDialog()
    lib.w1_open_turns(ct.byref(turns), demo, ct.byref(g), ct.byref(heroes), ct.byref(seed))
    pos = data.index(b"W1REPORT")+10
    text = ct.create_string_buffer(bytes(data[pos:pos+768]))
    assert lib.w1_open_production_dialog(ct.byref(dialog), text)
    turns.production = ct.addressof(dialog)
    t.write(0x958 if demo else 0xb8c, words([1]))
    t.write(0x20c8 if demo else 0x2a04, bytes(2))
    event(t, keyboard, [0x112,0])
    enter(t, seg, main, start, signal)
    phase = lib.w1_end_human_turn(ct.byref(turns))
    responses = bytearray()
    if phase == 1 and turns.offer.decision == 1:
        responses.extend(b"n")
        event(t, HERO[ed][3], [0x36])
        phase = lib.w1_turn_hero_input(ct.byref(turns),0x36,None)
    if phase == 1:
        name = b"Captain"
        responses.extend(name+b"\r")
        t.write(HERO[ed][8], name+b"\0")
        event(t, HERO[ed][3], [0x1e])
        phase = lib.w1_turn_hero_input(ct.byref(turns),0x1e,name)
    enter(t, seg, main, start, reports)
    while phase == 6:
        t.expect(0x600,dialog.message+b"\0")
        if dialog.notice:
            responses.extend(b"\r")
            phase = lib.w1_turn_production_input(ct.byref(turns), 0x1a)
        else:
            responses.extend(b"a")
            event(t, HERO[ed][3], [0x19])
            phase = lib.w1_turn_production_input(ct.byref(turns), 0x19)
    assert phase == 0
    camera = Cycle()
    lib.w1_set_cycle_origin(ct.byref(camera),g.prod.player)
    t.expect(0x2e40 if demo else 0x37ae,bytes(camera))
    event(t,keyboard,[ord("n"),0])
    rules = Rules.from_buffer_copy(data[data.index(b"W1MOVE1\0")+8:])
    orders = Orders()
    lib.w1_open_player_orders(ct.byref(orders),demo,ct.byref(g),ct.byref(rules),ct.byref(seed))
    lib.w1_next_group(ct.byref(orders),ct.byref(camera))
    t.write(label,base_file.read_bytes()[:16])
    t.write(slot,words([0]))
    t.write(filename,b"HANDOFF.SAV\0")
    t.invoke(save,[],1)
    original=t.execute(args.dosbox,args.research,ed,files={"BASE.SAV":base_file.read_bytes()},output_files=["HANDOFF.SAV"])["HANDOFF.SAV"]
    (work/"HANDOFF.SAV").write_bytes(original)
    assert lib.w1_test_save(bytes(work/"NATIVE.SAV"),demo,ct.byref(g))
    assert original==(work/"NATIVE.SAV").read_bytes()
    return original, bytes(responses)


def compare(args):
    work = args.output
    work.mkdir(parents=True, exist_ok=True)
    ed = args.edition
    demo = int(ed == "demo-1.02")
    check_command_bar(args)
    base_file = args.base or generate_retail(args, work)
    original = base_file.read_bytes()
    image = (args.research / ed / EDITIONS[ed][0]).read_bytes()
    tables = work / "SCEN.DAT"
    data = extract(args.research / ed / EDITIONS[ed][0])[1]
    tables.write_bytes(data)
    rules = Rules.from_buffer_copy(data[data.index(b"W1MOVE1\0") + 8:])
    lib = ct.CDLL(str(args.library))
    g, setup, edition = SavedGame(), Setup(), ct.c_int()
    units, tiles = (Army * 2000)(), (ct.c_uint16 * 17004)()
    g.prod.pool, g.prod.tiles = units, tiles
    assert lib.w1_test_read_tables(bytes(tables), ct.byref(edition), ct.byref(g), ct.byref(setup))
    load, save, filename, slot, label, army_segment, _, _, ds = LAYOUT[ed]
    _, _, _, _, _, segment, _, _, _, group, _, leader, members, _ = VERSIONS[ed]
    q = Trace()
    q.capture("pool", army_segment, 2)
    q.execute(args.dosbox, args.research, ed)
    relocation = int.from_bytes(q.captures["pool"], "little") - struct.unpack_from("<H", image, ds + army_segment)[0]
    origin = 0x2e40 if demo else 0x37ae
    dispatcher = address("1000:358a" if demo else "1312:11e0")
    opener = address("1000:ad94" if demo else "1c8b:0004")
    observer = address("1000:3c8e" if demo else "1312:1b0e")
    assert lib.w1_test_load(bytes(base_file), demo, ct.byref(g))
    groups = {(u.x,u.y) for u in units[:g.prod.high] if u.owner == g.prod.player and u.x >= 0 and u.flags & 0x41 == 1}
    count = len(groups)
    assert count >= 3, f"Replay needs multiple active groups. Found {count}."
    cases = []
    commands = ["N", "n", "j", "k", "nnjkn", "n" * (count + 2), "j" * (count + 2), "nk" * (count + 1)]
    checked = 0
    for i, sequence in enumerate(commands + ["NJK", "NKJ"]):
        # The two final cases enter the genuine side-opener helper before cycling.
        reset = i >= len(commands)
        t = Trace()
        _, _, _, _, _, keyboard = setup_trace(t, ed, relocation, image)
        t.command(1, *observer, 4, bytes.fromhex("b8 01 00 cb"))
        t.write(filename, b"BASE.SAV\0")
        t.invoke(load, [], 1)
        t.expect(origin, words([0,0]))
        assert lib.w1_test_load(bytes(base_file), demo, ct.byref(g))
        cycle, orders, seed = Cycle(), Orders(), ct.c_uint32(71)
        lib.w1_open_player_orders(ct.byref(orders), demo, ct.byref(g), ct.byref(rules), ct.byref(seed))
        if reset:
            t.invoke(opener, [], 1)
            lib.w1_set_cycle_origin(ct.byref(cycle), g.prod.player)
            lib.w1_begin_group_cycle(ct.byref(g.prod))
            t.expect(origin, bytes(cycle))
        t.write(0x958 if demo else 0xb8c, words([1]))
        t.write(0x20c8 if demo else 0x2a04, bytes(2))
        def offset(p):
            return ct.addressof(p.contents) - ct.addressof(units) if p else None
        for step, key in enumerate(sequence):
            t.group = f"{ed} path {i} order {step} {key}"
            if key == "N":
                event(t, keyboard, [ord("n"), 0])
            else:
                event(t, dispatcher, ["njk".index(key.lower()) + 5])
            action = {"n":lib.w1_next_group, "j":lib.w1_quit_group, "k":lib.w1_defend_group}[key.lower()]
            action(ct.byref(orders), ct.byref(cycle))
            t.expect(origin, bytes(cycle))
            t.expect_pool_pointers(leader, segment, [offset(orders.selection.leader)])
            t.expect_pool_pointers(members, segment, [offset(p) for p in orders.selection.slot])
            t.expect_pool_pointers(0xa546 if demo else 0xb2b6, segment, [offset(orders.hero)])
            t.expect(group, words([orders.selection.group]))
            checked += 1
        t.expect(0, ct.string_at(units, g.prod.high*24), army_segment)
        name = f"R{i}.SAV"
        t.write(label, original[:16])
        t.write(slot, words([0]))
        t.write(filename, name.encode() + b"\0")
        t.invoke(save, [], 1)
        result = t.execute(args.dosbox, args.research, ed, files={"BASE.SAV": original}, output_files=[name])[name]
        (work / name).write_bytes(result)
        assert lib.w1_test_save(bytes(work / "NATIVE.SAV"), demo, ct.byref(g))
        assert result == (work / "NATIVE.SAV").read_bytes(), (ed,sequence)
        if not reset:
            cases.append((base_file, result, 71, sequence.lower().encode().translate(bytes.maketrans(b"jk",b"\n\v"))))
    after, responses = next_human(args, g, base_file, lib, data, work, image, relocation)
    cases.append((base_file, after, 71, b"\0\x12"+responses+b"n"))
    with (work/"orders.tsv").open("w",encoding="ascii") as record:
        record.write("input\toutput\torders\n")
        for idx, seq in enumerate(commands+["NJK","NKJ"]):
            prefix = "begin side cycle, " if idx >= len(commands) else ""
            names = {"N":"N key","n":"Next","j":"Quit","k":"Defend"}
            record.write(f"{base_file.name}\tR{idx}.SAV\t{prefix}" +
                         ", ".join(names.get(k,names[k.lower()]) for k in seq) + "\n")
        record.write(f"{base_file.name}\tHANDOFF.SAV\tAlt+E, ")
        if responses: record.write(f"dialog keys {responses!r}, ")
        record.write("N key\n")
    if args.windows:
        import win32con
        import win32gui
        from check_board_window import click
        from replay_board_saves import replay
        def play(window, i):
            if i == len(commands):
                win32gui.SendMessage(window, win32con.WM_SYSKEYDOWN, ord("E"), 1 << 29)
                for key in responses:
                    win32gui.SendMessage(window, win32con.WM_CHAR, key, 0)
                click(window, 388, 125)
                return
            for key in commands[i]:
                if key == "N":
                    win32gui.SendMessage(window, win32con.WM_CHAR, ord("n"), 0)
                else:
                    click(window, 388, 125 + 16 * "njk".index(key))
        replay(args.windows, args.dos, tables, args.pictures, args.dosbox, cases, play)
    print(f"{ed}: {count} groups, {checked} cycle commands, 15 original hit tests and {len(commands)+3} entire saves matched."
          + (" Both boards replayed eight input sequences and the next human handoff." if args.windows else ""))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("edition", choices=EDITIONS)
    for name in ("library", "research", "dosbox", "output"):
        p.add_argument(name, type=lambda s: Path(s).resolve())
    for name in ("base", "windows", "dos", "pictures"):
        p.add_argument("--"+name, type=lambda s: Path(s).resolve())
    args = p.parse_args()
    if args.edition == "demo-1.02" and not args.base:
        p.error("Supply a late-game demo save with --base (compare_board_endings.py produces T29.SAV).")
    if any((args.windows,args.dos,args.pictures)) and not all((args.windows,args.dos,args.pictures)):
        p.error("The two graphical executables and pictures must be supplied together.")
    compare(args)
