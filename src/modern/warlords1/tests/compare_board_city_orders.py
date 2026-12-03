"""Play city orders on both shipping boards and compare each save with its DOS original."""
import argparse
import ctypes as ct
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from zipfile import ZipFile

import win32con
import win32gui
from check_board_window import capture, click, game_window
from compare_armies import Army, View
from compare_board_options import prepare
from compare_board_turns import verify
from compare_city_orders import address, event, setup
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_production import City, LAYOUT as PRODUCTION
from compare_recruitment import LAYOUT as HUMAN
from compare_saves import LAYOUT as SAVES, SavedGame
from compare_world_start import Setup, extract



def rejected_city_click(args, folder, edition, before, trace, keyboard, button_state, active, desc,
                        choice_mode, invalid, city_hotspot=False):
    from board_pick_input import dos_input
    from replay_board_saves import replay

    if edition == "demo-1.02":
        tactical, read_pointer = "1fb6:b8e8", "1fb6:b3ce"
        classifier, draw_cursor = "1fb6:b40c", "1000:6fe6"
        pointer, shape = 0x1BA2, 0x77F8
    else:
        tactical, read_pointer = "3232:000e", "31e1:0004"
        classifier, draw_cursor = "31e1:0042", "17f0:028a"
        pointer, shape = 0x24A8, 0x8326
    px, py, _, _ = invalid
    sprite, dx, dy = (13, 7, 16) if city_hotspot else (0, 0, 0)
    trace.group = "Tactical city selection applies the active cursor hotspot"
    hook(trace, draw_cursor, ".byte 0xcb")
    trace.write(pointer, words([px, py]))
    trace.invoke(address(classifier), [], 1)
    trace.expect(shape, words([sprite]))
    trace.invoke(address(read_pointer), [0x750, 0x752], 1)
    trace.expect(0x750, words([px+dx, py+dy]))
    trace.group = "An invalid tactical press releases the city-pick button"
    trace.invoke(address(tactical), [1], 1)
    trace.expect(button_state, words([1]))
    trace.expect(active, words([desc]))
    trace.expect(choice_mode, words([0]))
    trace.group = "Next selects an army after the rejected city click"
    for _ in range(2):
        event(trace, keyboard, [ord("n"), 0])
    _, save, filename, slot, label, *_ = SAVES[edition]
    trace.write(filename, b"REJECT.SAV\0")
    trace.write(slot, words([0]))
    trace.write(label, before[:16])
    trace.invoke(save, [], 1)
    original = trace.execute(args.dosbox, args.research, edition, files={"START.SAV": before},
                             output_files=("REJECT.SAV",))["REJECT.SAV"]

    def play(window, _):
        win32gui.SendMessage(window, win32con.WM_CHAR, ord("u"), 0)
        click(window, px, py)
        for _ in range(2):
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("n"), 0)

    inputs = [(15, 0x1675, 0, 0), (18, 0, 1, 0), (20, 0, 0, 0),
              (23, 0x316e, 0, 0), (26, 0x316e, 0, 0), (33, 0x011b, 0, 0)]
    replay(args.windows, args.dos, folder/"SCEN.DAT", folder, args.dosbox,
           [(folder/"START.SAV", original, 71, b"")], play,
           dos_mouse={0: dos_input(inputs, (px, py))})
    return original


def compare_city_overview(args, folder, edition, before, trace, phase, target,
                          focus_x, focus_y, choice_mode, button_state, source_city):
    from board_pick_input import dos_input
    from compare_board_pointer_menu import trace_strategic_pointer
    from replay_board_saves import replay

    # The original mouse sprite offsets the overview position before conversion.
    px, py = 398 + 2*target.x, target.y
    trace_strategic_pointer(trace, edition, px, py, normal_controls=phase == 0)
    trace.expect(focus_x, words([target.x]))
    trace.expect(focus_y, words([target.y]))
    trace.expect(choice_mode, words([int(phase != 0)]))
    trace.expect(button_state, words([0 if phase != 1 else 2]))
    trace.expect(source_city + City.vector.offset, words([0]))
    _, save, filename, slot, label, *_ = SAVES[edition]
    trace.write(filename, b"OVERVIEW.SAV\0")
    trace.write(slot, words([0]))
    trace.write(label, before[:16])
    trace.invoke(save, [], 1)
    original = trace.execute(args.dosbox, args.research, edition, files={"START.SAV": before},
                             output_files=("OVERVIEW.SAV",))["OVERVIEW.SAV"]

    def play(window, _):
        win32gui.SendMessage(window, win32con.WM_CHAR, ord("u"), 0)
        if phase != 0:
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_F9, 0)
        if phase == 2:
            for key in "2v":
                win32gui.SendMessage(window, win32con.WM_CHAR, ord(key), 0)
        click(window, px, py)
        win32gui.SendMessage(window, win32con.WM_CHAR, 27, 0)

    keys = [0x1675]
    if phase != 0:
        keys.append(0x4300)
    if phase == 2:
        keys.extend((0x0332, 0x2f76))
    inputs = [(15+3*i, key, 0, 0) for i,key in enumerate(keys)]
    delay = inputs[-1][0]
    inputs.extend(((delay+4, 0, 1, 0), (delay+6, 0, 0, 0),
                   (delay+11, 0x011b, 0, 0), (delay+15, 0x011b, 0, 0)))
    replay(args.windows, args.dos, folder/"SCEN.DAT", folder, args.dosbox,
           [(folder/"START.SAV", original, 71, b"")], play,
           dos_mouse={0: dos_input(inputs, (px, py))})


def keyboard_route(args, folder, edition, before, source, target, source_index, index, invalid):
    demo = edition == "demo-1.02"
    confirm = ord("+") if index == 1 else 0x143
    pages = (0x14f, 0x151, 0x147, 0x149, 0x14f) if index == 1 else ()
    trace, keyboard, executable = prepare(args.research, args.dosbox, edition)
    _, select, _ = setup(trace, edition, keep_focus=True)
    load, save, filename, slot, label, *_ = SAVES[edition]
    base = PRODUCTION[edition][2]
    if demo:
        normal, open_city, has_mouse = "1000:4514", "1000:42d0", "1000:6d62"
        desc, active, buttons, choice_mode, modal, board_mode = 0x1282, 0x9330, 0xB36, 0x20C8, 0x960, 0x958
        roster_buttons, focus_x, focus_y, current_city = 0x1144, 0xA194, 0xA198, 0x67E8
        focus_index, pointer, window_context = 0x932C, 0x1BA2, 0xA0C6
        warp, draw_button, clear_caption = "2fac:0044", "1000:58e2", "1fb6:6b48"
        restore = open_city, "1000:33fa", "1000:3c8e", "1fb6:d816"
    else:
        normal, open_city, has_mouse = "155c:000e", "1312:226a", "17f0:0006"
        desc, active, buttons, choice_mode, modal, board_mode = 0x1A8A, 0x9E74, 0xDA4, 0x2A04, 0xB94, 0xB8C
        roster_buttons, focus_x, focus_y, current_city = 0x1886, 0xAF00, 0xAF04, 0x737E
        focus_index, pointer, window_context = 0x9E70, 0x24A8, 0xAE2E
        warp, draw_button, clear_caption = "36e6:0044", "169c:004c", "2d3c:0000"
        restore = (open_city,)
    if 2 <= index <= 6:
        # The keyboard fixture otherwise bypasses pointer coordinate reads and classification.
        restore += (("1fb6:b3ce", "1fb6:b40c") if demo else ("31e1:0004", "31e1:0042"))
    if index in (2, 6):
        restore += ("1fb6:b8aa" if demo else "31e1:04e0",)
    for entry in restore:
        seg, offset = address(entry)
        start = 16 * (struct.unpack_from("<H", executable, 8)[0] + seg) + offset
        trace.command(1, seg, offset, 4, executable[start:start+4])
    hook(trace, has_mouse, "xor ax,ax; .byte 0xcb")
    for drawing in (draw_button, clear_caption):
        hook(trace, drawing, "mov ax,1; .byte 0xcb")
    # All review buttons share one row. Substitute the DOS mouse driver's X store.
    hook(trace, warp, f"push bp; mov bp,sp; mov ax,[bp+6]; mov [{pointer}],ax; pop bp; .byte 0xcb")
    trace.write(filename, b"START.SAV\0")
    trace.invoke(load, [], 1)
    trace.invoke(address(normal), [], desc)
    trace.write(window_context, words([0x580]))
    trace.write(0x580, bytes(8))
    trace.write(pointer, words([0, 174]))
    for button_index, x, width in ((1, 438, 36), (2, 494, 28), (3, 542, 36), (4, 594, 36)):
        # The original text renderer supplies these runtime button rectangles.
        trace.write(roster_buttons + 22 * button_index + 8, words([x, 168, width, 12, x+(width-10)//2, 174]))
    trace.write(active, words([desc]))
    trace.write(modal, words([0]))
    trace.write(board_mode, words([1]))
    trace.write(choice_mode, words([0]))
    trace.expect(focus_x, words([source.x]))
    trace.expect(focus_y, words([source.y]))

    trace.group = "The confirmation key opens City Orders at the focused city"
    trace.expect(buttons + 22 * 2, words([2]))
    button_state = buttons + 22 * 2 + 4
    trace.write(button_state, words([0]))
    if index == 3:
        return compare_city_overview(args, folder, edition, before, trace, 0, target,
                                     focus_x, focus_y, choice_mode, button_state, base+100*source_index)
    if index in (2, 6):
        return rejected_city_click(args, folder, edition, before, trace, keyboard, button_state,
                                   active, desc, choice_mode, invalid, city_hotspot=index == 6)
    _, _, away, toward = invalid
    rejected_keys = [ord(away), confirm, ord(toward)] if index == 1 else []
    if rejected_keys:
        trace.group = "An invalid keyboard selection leaves the city-pick button pressed"
        for key in rejected_keys:
            event(trace, keyboard, [key, 0])
            trace.expect(button_state, words([0]))
            trace.expect(choice_mode, words([0]))
    event(trace, keyboard, [confirm, 0])
    trace.expect(choice_mode, words([1]))
    trace.expect(current_city, words([base + 100 * source_index]))
    trace.expect(focus_index, words([1]))
    loc = roster_buttons + 22 * 2
    trace.expect(loc, words([27]))
    trace.expect(loc + 4, words([2]))
    if index == 4:
        return compare_city_overview(args, folder, edition, before, trace, 1, target,
                                     focus_x, focus_y, choice_mode, loc+4, base+100*source_index)

    trace.group = "Tab and arrows focus disabled and enabled City Orders controls"
    for key, focus in ((0x10f, 1), (9, 2), (13, 2), (0x14d, 3), (0x150, 3),
                       (0x14b, 2), (0x14d, 3), (0x10f, 2)):
        event(trace, keyboard, [key, 0])
        trace.expect(focus_index, words([focus]))
    trace.expect(loc + 4, words([2]))
    trace.expect(choice_mode, words([1]))

    trace.group = "Enter activates Loc after a unit has been selected"
    event(trace, select, [1, 0])
    trace.expect(loc + 4, words([1]))
    trace.expect(pointer, words([503, 174]))
    event(trace, keyboard, [13, 0])
    trace.expect(loc + 4, words([0]))
    if index == 5:
        return compare_city_overview(args, folder, edition, before, trace, 2, target,
                                     focus_x, focus_y, choice_mode, loc+4, base+100*source_index)
    if rejected_keys:
        trace.group = "An invalid destination leaves Loc pressed"
        for key in rejected_keys:
            event(trace, keyboard, [key, 0])
            trace.expect(loc + 4, words([0]))
            trace.expect(choice_mode, words([1]))
    source_address = base + 100 * source_index
    if index == 7:
        trace.group = "F5 reselects the first unit and ends the open vector pick"
        event(trace, keyboard, [0x13f, 0])
        trace.expect(0x7e, words([0]), 0x8858 if demo else 0x9392)
        trace.expect(loc + 4, words([1]))
        trace.expect(choice_mode, words([1]))
        trace.group = "The reselected unit can be produced locally"
        for key in (confirm, 0x14b, 13):
            event(trace, keyboard, [key, 0])
        trace.expect(source_address + City.type.offset,
                     words([next(i for i,v in enumerate(source.unused26[:10]) if v)]))
        trace.expect(source_address + City.vector.offset, words([0]))
        order_keys = [0x13f, confirm, 0x14b, 13]
    elif index in (8, 9):
        trace.group = "Enter leaves the pressed Loc control and its order unchanged"
        event(trace, keyboard, [13, 0])
        trace.expect(loc + 4, words([0]))
        trace.expect(source_address + City.remaining.offset, words([source.remaining]))
        trace.expect(source_address + City.vector.offset, words([0]))
        stop = index == 8
        next_control = 9 if stop else 0x14b
        trace.group = "Stop and Prod remain available during destination selection"
        event(trace, keyboard, [next_control, 0])
        trace.expect(focus_index, words([3 if stop else 1]))
        event(trace, keyboard, [13, 0])
        if stop:
            trace.expect(source_address + City.remaining.offset, words([0]))
        else:
            roster_types = [i for i,v in enumerate(source.unused26[:10]) if v]
            trace.expect(source_address + City.type.offset, words([roster_types[1]]))
        trace.expect(source_address + City.vector.offset, words([0]))
        order_keys = [13, next_control, 13]
    else:
        trace.group = "page and keypad movement send the unit to the focused city"
        camera = View(x=source.x, y=source.y)
        if pages:
            lib = ct.CDLL(str(args.library))
            direction = {0x149: 0, 0x151: 1, 0x147: 2, 0x14f: 3}
            for key in pages:
                event(trace, keyboard, [key, 0])
                lib.w1_page_map(ct.byref(camera), direction[key])
                trace.expect(focus_x, words([camera.x]))
                trace.expect(focus_y, words([camera.y]))
            assert camera.x != source.x or camera.y != source.y
        dx, dy = target.x-camera.x, target.y-camera.y
        keys = ("6" if dx >= 0 else "4") * abs(dx) + ("2" if dy >= 0 else "8") * abs(dy)
        for key in keys:
            event(trace, keyboard, [ord(key), 0])
        trace.expect(focus_x, words([target.x]))
        trace.expect(focus_y, words([target.y]))
        event(trace, keyboard, [confirm, 0])
        trace.expect(base + 100 * source_index + City.vector.offset, words([1, target.x, target.y]))
        order_keys = [*pages, *map(ord, keys), confirm]
    trace.write(filename, b"KEYBOARD.SAV\0")
    trace.write(slot, words([0]))
    trace.write(label, before[:16])
    trace.invoke(save, [], 1)
    result = trace.execute(args.dosbox, args.research, edition, files={"START.SAV": before},
                           output_files=("KEYBOARD.SAV",))["KEYBOARD.SAV"]
    commands = [ord("u"), *rejected_keys, confirm, 0x10f, 9, 13, 0x14d, 0x150, 0x14b,
                ord("2"), 13, *rejected_keys, *order_keys]
    dos_keys = bytearray()
    for key in commands:
        dos_keys.extend((0, key & 255) if key > 255 else (key,))
    (folder / f"KBD{index}.BIN").write_bytes(dos_keys + b"\x1b")
    output = folder / f"KEYWIN{index}.SAV"
    windows_keys = {0x13f: win32con.VK_F5, 0x143: win32con.VK_F9, 0x14d: win32con.VK_RIGHT,
                    0x150: win32con.VK_DOWN, 0x14b: win32con.VK_LEFT,
                    0x147: win32con.VK_HOME, 0x149: win32con.VK_PRIOR,
                    0x14f: win32con.VK_END, 0x151: win32con.VK_NEXT}
    with game_window([args.windows, folder/"SCEN.DAT", folder, folder/"START.SAV", output, "--seed", "71"]) as (window, process):
        for key in (commands[:-1] if index in (8, 9) else commands):
            if key == 0x10f:
                continue  # The DOS replay uses the BIOS code for Shift+Tab.
            if key in windows_keys:
                win32gui.SendMessage(window, win32con.WM_KEYDOWN, windows_keys[key], (key & 255) << 16)
            else:
                win32gui.SendMessage(window, win32con.WM_CHAR, key, 0)
        if index in (8, 9):
            click(window, 345 if index == 8 else 36, 193)
        win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_ESCAPE,0)
        assert process.wait(timeout=10)==0, process.stderr.read()
    verify(output,result)
    return result


def compare(args, edition, folder):
    demo = int(edition == "demo-1.02")
    references = args.research.parent/"references"
    if demo:
        with ZipFile(references/"WARLRD.ZIP") as archive:
            map_data = archive.read("ILLURIA.MAP")
            for asset in ("MAIN","STRAT","SCENERY","ARMIES","CURS","FONTS","FANT"):
                (folder/(asset+".LBM")).write_bytes(archive.read(asset+".LBM"))
    else:
        map_data = (references/"local-builds/retail-dos-2.10/ILLURIA.MAP").read_bytes()
        for asset in ("MAIN","STRAT","SCENERY","ARMIES","CURS","FONTS","FANT","WLC"):
            shutil.copyfile(args.pictures/(asset+".PCK"),folder/(asset+".PCK"))
    tables = folder/"SCEN.DAT"
    tables.write_bytes(extract(args.research/edition/EDITIONS[edition][0])[1])
    (folder/"ILLURIA.MAP").write_bytes(map_data)
    subprocess.run([args.w1new,tables,folder/"ILLURIA.MAP","71",folder/"BASE.SAV",
                    "--first-turn","0","human","Alaric"],check=True,stdout=subprocess.DEVNULL)
    game, scenario = SavedGame(), Setup()
    armies, tiles = (Army*2000)(), (ct.c_uint16*(109*156))()
    game.prod.pool,game.prod.tiles=armies,tiles
    lib=ct.CDLL(str(args.library))
    ed=ct.c_int()
    assert lib.w1_test_read_tables(bytes(tables),ct.byref(ed),ct.byref(game),ct.byref(scenario))
    assert lib.w1_test_load(bytes(folder/"BASE.SAV"),demo,ct.byref(game))
    src=next(i for i,c in enumerate(game.prod.cities) if c.owner==0)
    dest=next(i for i,c in enumerate(game.prod.cities) if c.owner==15 and tiles[c.y*109+c.x]&127 in range(0x56,0x7a))
    city,target=game.prod.cities[src],game.prod.cities[dest]
    city.remaining,city.elapsed=3,1
    target.owner,game.city_counts[0],game.enhance[0]=0,2,1-demo
    struct.pack_into("<h",game.players,2,200)
    initial=folder/"START.SAV"
    assert lib.w1_test_save(bytes(initial),demo,ct.byref(game))
    before=initial.read_bytes()
    trace=Trace()
    opening,select,place=setup(trace,edition)
    load,save,filename,slot,label,*_=SAVES[edition]
    base=PRODUCTION[edition][2]
    events=HUMAN[edition][3]
    # Independent input programs all begin at the same stored position.
    sequences=((("build",0),), (("build",1),), (("build",0),("stop",)),
               (("vector",1),), (("vector",1),("build",0)), (("build",2),("exit",)))
    key_steps={"build":"b","stop":"s","exit":"x","vector":"v]\r"}
    dos_batch=["@echo off"]
    expected=[]
    for i,sequence in enumerate(sequences):
        trace.write(filename,b"START.SAV\0")
        trace.invoke(load,[],1)
        keys="pp"  # Open and dismiss the Production report before issuing orders.
        for action,*slots in sequence:
            trace.invoke(opening,[base+100*src],1)
            keys+="u\r"
            if slots:
                event(trace,select,[slots[0],0])
                # The first case keeps the numeric shortcut. The DOS replay
                # also drives the extended keyboard codes for F5 through F7.
                pick = str(slots[0]+1) if i==0 else chr(0)+chr(0x3f+slots[0])
                keys+=pick*2+"\r"
            event(trace,events,[{"build":0x1a,"vector":0x1b,"stop":0x1c,"exit":0x1d}[action]])
            if action=="vector": event(trace,place,[target.x,target.y])
            keys+=key_steps[action]
        dest_file=f"R{i}.SAV"
        expected.append(dest_file)
        trace.write(filename,dest_file.encode()+b"\0")
        trace.write(slot,words([0]))
        trace.write(label,bytes(game.name))
        trace.invoke(save,[],1)
        (folder/f"K{i}.BIN").write_bytes(keys.encode()+b"\x1b")
        dos_batch.extend([f"WARLORDS SCEN.DAT . START.SAV D{i}.SAV --seed 71 <K{i}.BIN","if errorlevel 1 goto done"])
    original=trace.execute(args.dosbox,args.research,edition,files={"START.SAV":before},output_files=expected)
    nearby = ((-1, 0, "4", "6"), (0, -1, "8", "2"))
    for dx, dy, away, toward in nearby:
        x, y = city.x + dx, city.y + dy
        if 0 <= x < 109 and 0 <= y < 156 and not 0x56 <= tiles[y*109+x] & 127 <= 0x79:
            invalid = (28+40*(x-game.view.left), 15+20*(y-game.view.top), away, toward)
            break
    else:
        raise AssertionError("The city needs a neighboring non-city tile.")
    keyboard_expected = {i: keyboard_route(args, folder, edition, before, city, target, src, i, invalid)
                         for i in (0, 1, 7, 8, 9)}
    rejected = keyboard_route(args, folder, edition, before, city, target, src, 2, invalid)
    assert rejected != before
    for i in (3, 4, 5):
        keyboard_route(args, folder, edition, before, city, target, src, i, invalid)
    # The lower bank of a friendly city visibly covers this pixel. Its 16-pixel
    # hotspot lands on the next row outside the city.
    lower_city, below = (city.y+1)*109+city.x, (city.y+2)*109+city.x
    assert 0x56 <= tiles[lower_city] & 127 <= 0x79
    assert (tiles[lower_city] >> 7) & 15 == 0
    assert not 0x56 <= tiles[below] & 127 <= 0x79
    raw = (28+40*(city.x-game.view.left), 12+20*(city.y+1-game.view.top), "", "")
    assert keyboard_route(args, folder, edition, before, city, target, src, 6, raw) == rejected
    for i in keyboard_expected:
        dos_batch.extend([f"WARLORDS SCEN.DAT . START.SAV KEYDOS{i}.SAV --seed 71 <KBD{i}.BIN",
                          "if errorlevel 1 goto done"])
    # Verify actual mouse hit targets on the map, roster, controls and minimap.
    for i,sequence in enumerate(sequences):
        output=folder/f"W{i}.SAV"
        with game_window([args.windows,tables,folder,initial,output,"--seed","71"]) as (window,process):
            for action,*slots in sequence:
                click(window,388,65)
                click(window,28+40*(city.x-game.view.left),15+20*(city.y-game.view.top))
                if slots:
                    click(window,95,49+13*slots[0])
                    click(window,95,49+13*slots[0])
                    click(window,268,116)
                if args.screenshots and i==0:
                    args.screenshots.mkdir(parents=True,exist_ok=True)
                    capture(window).save(args.screenshots/(edition+"-city.png"))
                click(window,{"build":36,"vector":187,"stop":345,"exit":477}[action],193)
                if action=="vector":
                    for key in "]\r":
                        win32gui.SendMessage(window, win32con.WM_CHAR, ord(key), 0)
            win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_ESCAPE,0)
            assert process.wait(timeout=10)==0, process.stderr.read()
        verify(output,original[expected[i]])
    shutil.copyfile(args.dos,folder/"WARLORDS.EXE")
    (folder/"RUN.BAT").write_bytes(("\r\n".join(dos_batch+["echo PASS>PASS.TXT",":done",""])).encode())
    config=folder/"dosbox.conf"
    config.write_text("[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
                      "[autoexec]\nmount c .\nc:\ncall run.bat\nexit\n")
    subprocess.run([args.dosbox,"-noconsole","-conf",config],cwd=folder,check=True,timeout=120,
                   env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"),
                   creationflags=subprocess.CREATE_NO_WINDOW)
    assert (folder/"PASS.TXT").is_file()
    for i,name in enumerate(expected): verify(folder/f"D{i}.SAV",original[name])
    for i, save_bytes in keyboard_expected.items():
        verify(folder/f"KEYDOS{i}.SAV", save_bytes)
    assert before==initial.read_bytes()
    print(f"{edition}: all {len(sequences)+len(keyboard_expected)+5} original city-order saves matched both boards, including rejection, overview navigation, and F9 and + routes.")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("library","w1new","windows","dos","research","pictures","dosbox"):
        p.add_argument(name,type=Path)
    p.add_argument("--screenshots",type=Path)
    a=p.parse_args()
    for key,value in vars(a).items():
        if value is not None: setattr(a,key,value.resolve())
    for edition in EDITIONS:
        with tempfile.TemporaryDirectory() as work: compare(a,edition,Path(work))
