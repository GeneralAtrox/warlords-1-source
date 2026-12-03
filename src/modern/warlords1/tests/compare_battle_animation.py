"""Compare original formation coordinates and the complete casualty playback sequence."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import I, Report, Trace, words


class Point(ct.Structure):
    _fields_ = [("x", I), ("y", I)]


Sound = ct.CFUNCTYPE(None, ct.c_void_p)
Wait = ct.CFUNCTYPE(None, ct.c_void_p, I)
Flash = ct.CFUNCTYPE(None, ct.c_void_p, Point)


class Animation(ct.Structure):
    _fields_ = [("sound", Sound), ("wait", Wait), ("flash", Flash)]


def event_recorder(trace, entry, kind, details=""):
    # Each event is seven words. Preserve registers used by the DOS caller.
    hook(trace, entry, f"""
        push bp; mov bp,sp; pusha; push es; push ds; pop es
        mov di,[0x600]; cld; mov ax,{kind}; stosw; {details}
        mov [0x600],di; pop es; popa; pop bp; mov ax,1; .byte 0xcb
    """)


def compare(lib, research, dosbox, edition):
    demo = edition == "demo-1.02"
    if demo:
        formations, opener, animate = "1000:9c7c", "1000:89d4", "1000:9ae4"
        masked, restore, sound, wait = "1fb6:e442", "1fb6:e406", "1000:1ddc", "1000:acf0"
        attackers, defenders, casualties, friendly_sound = 0x87A2, 0x87A6, 0x87A4, 0x17A8
        xcoords, ycoords, city = 0xA016, 0xA068, 0xA066
    else:
        formations, opener, animate = "1ae7:021c", "1888:1394", "1ae7:0084"
        masked, restore, sound, wait = "34ef:00ac", "34ef:0070", "1224:0004", "1c65:01bf"
        attackers, defenders, casualties, friendly_sound = 0x92CC, 0x92D0, 0x92CE, 0x208C
        xcoords, ycoords, city = 0xAD7C, 0xADCE, 0xADCC
    layout = Trace()
    hook(layout, opener, "mov ax,1; .byte 0xcb")
    hook(layout, masked, "mov ax,1; .byte 0xcb")
    layout.write(city, words([0x650]))
    lib.w1_battle_formation_point.argtypes = [ct.c_int, ct.c_int, ct.c_int]
    lib.w1_battle_formation_point.restype = Point
    layouts = [(na, nd, neutral) for na in range(1, 9) for nd in (0, 1, 3, 8, 9, 18, 32) for neutral in (0, 1)]
    for na, nd, neutral in layouts:
        layout.group = f"formation {na} attackers, {nd} defenders, neutral={neutral}"
        layout.write(0xBC1E, words([na]), attackers)
        layout.write(0x851A, words([nd]), defenders)
        layout.write(0x668, bytes([nd]))
        layout.invoke(address(formations), [neutral], 1)
        lines = [(-1, -1)] * 40
        for attacking, count in [(0, nd), (1, na)]:
            for i in range(count):
                point = lib.w1_battle_formation_point(attacking, count, i)
                lines[32*attacking+i] = (point.x, point.y)
        layout.expect(xcoords, words(x for x,y in lines))
        layout.expect(ycoords, words(y for x,y in lines))
    layout.execute(dosbox, research, edition)

    lib.w1_animate_battle_casualties.argtypes = [ct.POINTER(Report), ct.c_int, ct.c_int,
                                               ct.c_int, ct.c_int, ct.POINTER(Animation), ct.c_void_p]
    lib.w1_animate_battle_casualties.restype = None
    trace = Trace()
    event_recorder(trace, sound, 1, "add di,12;")
    event_recorder(trace, wait, 2, "mov ax,[bp+6]; stosw; add di,10;")
    rectangle = """
        mov ax,[bp+10]; stosw; mov ax,[bp+12]; stosw
        mov si,[bp+8]; mov cx,4; rep movsw;
    """
    event_recorder(trace, masked, 3, rectangle)
    event_recorder(trace, restore, 4, rectangle)
    trace.write(city, words([0x650]))
    cases = [
        (3, 8, -1, 1, ()), (4, 12, -1, 0, (0, 1, 0, 0, 1, 0)),
        (6, 16, -1, 1, tuple([0]*10+[1,1])), (8, 3, -1, 1, tuple([1]*8)),
        (1, 0, 1, 1, ()), (4, 9, 1, 1, ()), (4, 9, 1, 0, ()),
        (6, 12, 0, 1, ()), (6, 12, 0, 0, ()),
    ]
    for na, nd, result, audio, losses in cases:
        trace.group = f"playback {na} attackers, {nd} defenders, result={result}, sound={audio}"
        trace.write(0x600, words([0x700]))
        trace.write(0x700, bytes(0x420))
        trace.write(friendly_sound, words([audio]))
        trace.write(0x668, bytes([nd]))
        trace.write(0xBC1E, words([na]), attackers)
        trace.write(0xBC30, words(losses), attackers)
        trace.write(0x20, words([len(losses)]), casualties)
        def play_sound(_):
            expected.extend((1, 0, 0, 0, 0, 0, 0))

        def wait_ticks(_, ticks):
            expected.extend((2, ticks, 0, 0, 0, 0, 0))

        def flash(_, point):
            expected.extend((3, point.x, point.y, 64, 126, 32, 14))
            wait_ticks(None, 5)
            expected.extend((4, point.x, point.y, 600, 0, 32, 14))

        # The originals read the layout described above. Use their computed
        # coordinates for this independent timing check rather than the sample table.
        coordinates = [(-1, -1)] * 40
        for attacking, count in [(0, nd), (1, na)]:
            for i in range(count):
                row = i // 8
                column = i % 8
                row_count = min(8, count-row*8)
                coordinates[32*attacking+i] = (132-16*row_count+32*column, 69 if attacking else 3+15*row)
        trace.write(xcoords, words(x for x,y in coordinates))
        trace.write(ycoords, words(y for x,y in coordinates))
        event(trace, address(animate), [int(result >= 0), max(0, result)])

        expected = []
        ops = Animation(Sound(play_sound), Wait(wait_ticks), Flash(flash))
        report = Report(count=len(losses), order=(ct.c_uint8 * 40)(*losses))
        lib.w1_animate_battle_casualties(ct.byref(report), na, nd, result, audio, ct.byref(ops), None)
        trace.expect(0x600, words([0x700 + len(expected)*2]))
        if expected:
            trace.expect(0x700, words(expected))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: {len(layouts)} formations and {len(cases)} complete casualty sequences matched DOS.")


def replay_battle(lib, args, edition, base, pictures):
    import tempfile
    import time
    import win32con
    import win32gui
    from PIL import Image
    from board_pick_input import dos_input
    from check_board_window import capture, click
    from compare_armies import Army
    from compare_board_options import prepare
    from compare_player_orders import Rules
    from compare_saves import LAYOUT, SavedGame
    from compare_world_start import Setup, extract
    from replay_board_saves import replay

    demo = edition == "demo-1.02"
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        data = extract(args.research/edition/EDITIONS[edition][0])[1]
        scenario = folder/"SCEN.DAT"
        scenario.write_bytes(data)
        rules = Rules.from_buffer_copy(data, data.index(b"W1MOVE1\0")+8)
        game, setup = SavedGame(), Setup()
        pool, tiles = (Army*2000)(), (ct.c_uint16*(109*156))()
        game.prod.pool, game.prod.tiles = pool, tiles
        assert lib.w1_test_read_tables(bytes(scenario), ct.byref(ct.c_int()), ct.byref(game), ct.byref(setup))
        assert lib.w1_test_load(bytes(base), demo, ct.byref(game))
        terrain = next(i for i,c in enumerate(rules.terrain) if 0 <= c < 10 and 0 < rules.costs[0][c] < 66)
        x, y = 40, 50
        game.view.x, game.view.y = x, y
        lib.w1_center_viewport(ct.byref(game.view))
        game.army_offset = 0
        game.prod.high = 2
        side = game.prod.player
        enemy = (side + 1) % 8
        for i, owner, strength in ((0, side, 8), (1, enemy, 2)):
            unit = Army(x=x+i, y=y, owner=owner, type=0, hp=1,
                        max_moves=12, moves=12, strength=strength, flags=1)
            pool[i] = unit
        for i in range(len(tiles)):
            tiles[i] &= ~0x800
        tiles[y*109+x] = 0x800 | (side << 7) | terrain
        tiles[y*109+x+1] = 0x800 | (enemy << 7) | terrain
        start = folder/"START.SAV"
        assert lib.w1_test_save(bytes(start), demo, ct.byref(game))
        before = start.read_bytes()

        trace, keyboard, _ = prepare(args.research, args.dosbox, edition)
        load, save, path, slot, label, *_ = LAYOUT[edition]
        trace.write(path, b"START.SAV\0")
        trace.invoke(load, [], 1)
        trace.write(EDITIONS[edition][-1], words([71, 0]))
        trace.write(0x958 if demo else 0xB8C, words([1]))
        trace.invoke(address("1fb6:559a" if demo else "2b32:036a"), [0], 1)
        event(trace, keyboard, [ord("6"), 0])
        trace.write(path, b"AFTER.SAV\0")
        trace.write(slot, words([0]))
        trace.write(label, before[:16])
        trace.invoke(save, [], 1)
        expected = trace.execute(args.dosbox, args.research, edition, files={"START.SAV": before},
                                 output_files=("AFTER.SAV",))["AFTER.SAV"]
        assert expected != before

        sx, sy = 28+40*(x-game.view.left), 15+20*(y-game.view.top)
        tx = sx+40

        def play(window, _):
            click(window, sx, sy)
            previous = capture(window).resize((640,200), Image.Resampling.NEAREST).crop((70,79,300,110))
            _, _, cw, ch = win32gui.GetClientRect(window)
            width, height = min(cw, ch*4//3), min(ch, cw*3//4)
            px = (cw-width)//2 + (tx*width+639)//640
            py = (ch-height)//2 + (sy*height+199)//200
            win32gui.PostMessage(window, win32con.WM_LBUTTONDOWN, 1, px | py<<16)
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                view = capture(window).resize((640,200), Image.Resampling.NEAREST).crop((70,79,300,110))
                if view.tobytes() != previous.tobytes() and len(view.getcolors() or []) == 1:
                    break
                time.sleep(.025)
            else:
                raise AssertionError("The human battle formation was not displayed.")
            # Allow the battle waits to finish before the replay requests its save.
            time.sleep(1.5)

        bios = dos_input([(15, 0, 1, 0, sx, sy), (18, 0, 0, 0, sx, sy),
                         (24, 0, 1, 0, tx, sy), (26, 0, 0, 0, tx, sy),
                         (75, 0x011b, 0, 0, tx, sy)], (sx, sy))
        replay(args.windows, args.dos, scenario, pictures, args.dosbox,
               [(start, expected, 71, b"")], play, dos_mouse={0:bios})
    print(f"{edition}: human battle presentation and the resulting full saves matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    for name in ("windows", "dos", "demo-base", "retail-base", "demo-pictures", "retail-pictures"):
        parser.add_argument("--"+name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    graphical = (args.windows, args.dos, args.demo_base, args.retail_base,
                 args.demo_pictures, args.retail_pictures)
    if any(graphical) and not all(graphical):
        parser.error("Supply both graphical builds and both editions' base saves and pictures.")
    library = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        compare(library, args.research, args.dosbox, edition)
        if args.windows:
            demo = edition == "demo-1.02"
            replay_battle(library, args, edition, args.demo_base if demo else args.retail_base,
                          args.demo_pictures if demo else args.retail_pictures)
