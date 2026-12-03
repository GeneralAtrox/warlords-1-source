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
from compare_board_turns import verify
from compare_city_orders import event, setup
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import LAYOUT as PRODUCTION
from compare_recruitment import LAYOUT as HUMAN
from compare_saves import LAYOUT as SAVES, SavedGame
from compare_world_start import Setup, extract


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
    assert before==initial.read_bytes()
    print(f"{edition}: all {len(sequences)} original city-order saves matched both boards.")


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
