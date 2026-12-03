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
from compare_armies import Army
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


def keyboard_route(args, folder, edition, before, source, target, source_index):
    demo = edition == "demo-1.02"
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
    for index, x, width in ((1, 438, 36), (2, 494, 28), (3, 542, 36), (4, 594, 36)):
        # The original text renderer supplies these runtime button rectangles.
        trace.write(roster_buttons + 22 * index + 8, words([x, 168, width, 12, x+(width-10)//2, 174]))
    trace.write(active, words([desc]))
    trace.write(modal, words([0]))
    trace.write(board_mode, words([1]))
    trace.write(choice_mode, words([0]))
    trace.expect(focus_x, words([source.x]))
    trace.expect(focus_y, words([source.y]))

    trace.group = "F9 opens City Orders at the tactical focus while the city button is pressed"
    trace.expect(buttons + 22 * 2, words([2]))
    trace.write(buttons + 22 * 2 + 4, words([0]))
    event(trace, keyboard, [0x143, 0])
    trace.expect(choice_mode, words([1]))
    trace.expect(current_city, words([base + 100 * source_index]))
    trace.expect(focus_index, words([1]))
    loc = roster_buttons + 22 * 2
    trace.expect(loc, words([27]))
    trace.expect(loc + 4, words([2]))

    trace.group = "Tab and arrows focus disabled and enabled City Orders controls"
    for key, index in ((0x10f, 1), (9, 2), (13, 2), (0x14d, 3), (0x150, 3),
                       (0x14b, 2), (0x14d, 3), (0x10f, 2)):
        event(trace, keyboard, [key, 0])
        trace.expect(focus_index, words([index]))
    trace.expect(loc + 4, words([2]))
    trace.expect(choice_mode, words([1]))

    trace.group = "Enter activates Loc after a unit has been selected"
    event(trace, select, [1, 0])
    trace.expect(loc + 4, words([1]))
    trace.expect(pointer, words([503, 174]))
    event(trace, keyboard, [13, 0])
    trace.expect(loc + 4, words([0]))
    trace.group = "keypad movement and a second F9 send the unit to the focused city"
    dx, dy = target.x-source.x, target.y-source.y
    keys = ("6" if dx >= 0 else "4") * abs(dx) + ("2" if dy >= 0 else "8") * abs(dy)
    for key in keys:
        event(trace, keyboard, [ord(key), 0])
    trace.expect(focus_x, words([target.x]))
    trace.expect(focus_y, words([target.y]))
    event(trace, keyboard, [0x143, 0])
    trace.expect(base + 100 * source_index + City.vector.offset, words([1, target.x, target.y]))
    trace.write(filename, b"KEYBOARD.SAV\0")
    trace.write(slot, words([0]))
    trace.write(label, before[:16])
    trace.invoke(save, [], 1)
    result = trace.execute(args.dosbox, args.research, edition, files={"START.SAV": before},
                           output_files=("KEYBOARD.SAV",))["KEYBOARD.SAV"]
    (folder / "KEYS.BIN").write_bytes(b"u\0\x43\0\x0f\t\r\0\x4d\0\x50\0\x4b\0\x4d\0\x0f2\r" + keys.encode("ascii") + b"\0\x43\x1b")
    output = folder / "KEYWIN.SAV"
    with game_window([args.windows, folder/"SCEN.DAT", folder, folder/"START.SAV", output, "--seed", "71"]) as (window, process):
        win32gui.SendMessage(window,win32con.WM_CHAR,ord("u"),0)
        win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_F9,0)
        for key in "\t\r":
            win32gui.SendMessage(window, win32con.WM_CHAR, ord(key), 0)
        for key in (win32con.VK_RIGHT, win32con.VK_DOWN, win32con.VK_LEFT):
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, key, 0)
        for key in "2\r" + keys:
            win32gui.SendMessage(window,win32con.WM_CHAR,ord(key),0)
        win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_F9,0)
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
    keyboard_expected = keyboard_route(args, folder, edition, before, city, target, src)
    dos_batch.extend(["WARLORDS SCEN.DAT . START.SAV KEYDOS.SAV --seed 71 <KEYS.BIN", "if errorlevel 1 goto done"])
    # Verify actual mouse hit targets on the map, roster, controls and minimap.
    for i,sequence in enumerate(sequences):
        output=folder/f"W{i}.SAV"
        with game_window([args.windows,tables,folder,initial,output,"--seed","71"]) as (window,process):
            for action,*slots in sequence:
                click(window,388,65)
                click(window,411+2*city.x,7+city.y)
                if slots:
                    click(window,95,49+13*slots[0])
                    click(window,95,49+13*slots[0])
                    click(window,268,116)
                if args.screenshots and i==0:
                    args.screenshots.mkdir(parents=True,exist_ok=True)
                    capture(window).save(args.screenshots/(edition+"-city.png"))
                click(window,{"build":36,"vector":187,"stop":345,"exit":477}[action],193)
                if action=="vector":
                    click(window,411+2*target.x,7+target.y)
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
    verify(folder/"KEYDOS.SAV",keyboard_expected)
    assert before==initial.read_bytes()
    print(f"{edition}: all {len(sequences)+1} original city-order saves matched both boards, including the F9 route.")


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
