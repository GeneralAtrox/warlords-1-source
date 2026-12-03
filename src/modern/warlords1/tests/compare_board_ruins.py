"""Compare original ruin Search saves to the Windows mouse and DOS keyboard interfaces."""
import argparse
import csv
import ctypes as ct
from pathlib import Path
import tempfile

from check_board_window import click
from compare_armies import Army
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_recruitment import LAYOUT as HERO
from compare_ruin_encounters import original_search
from compare_saves import LAYOUT, SavedGame
from compare_world_start import Setup, extract
from replay_board_saves import replay


def compare(args, work):
    ed=args.edition
    demo=int(ed=="demo-1.02")
    lib=ct.CDLL(str(args.library))
    tables=work/"SCEN.DAT"
    tables.write_bytes(extract(args.research/ed/EDITIONS[ed][0])[1])
    game,setup,edition=SavedGame(),Setup(),ct.c_int()
    units,tiles=(Army*2000)(),(ct.c_uint16*(109*156))()
    game.prod.pool,game.prod.tiles=units,tiles
    assert lib.w1_test_read_tables(bytes(tables),ct.byref(edition),ct.byref(game),ct.byref(setup))
    trace=Trace()
    search=original_search(trace,ed)
    load,save,filename,slot,label,*_=LAYOUT[ed]
    # Each row supplies site kind, guardian, seed and (for a modal) choice.
    trials=((0,0,1,None),(4,0,2,None),(4,9,9923,None),(4,9,9,None),
            (5,0,8,True),(5,0,64,False),(6,0,71,True),(6,0,82,False),
            (7,0,13,None),(8,5,71,None),(8,8,6678,None))
    rows,files,expected,actions=[],{},[],[]
    for i,(kind,guard,seed,answer) in enumerate(trials):
        assert lib.w1_test_load(bytes(args.base),demo,ct.byref(game))
        hero=next(u for u in units[:game.prod.high] if u.type==15 and u.owner>=0)
        game.prod.player=hero.owner
        site=game.inv.sites[12]
        old=Army.from_buffer_copy(hero)
        hero.x,hero.y=site.x,site.y
        hero.moves,hero.strength=26,(0 if i==2 else 9 if i==3 else 5)
        site.type=kind
        site.reserved[:]=[3,guard,0]
        lib.w1_refresh_army_tile_occupancy(tiles,units,game.prod.high,ct.byref(old))
        pos=hero.y*109+hero.x
        tiles[pos]=(tiles[pos]&0x787f)|(hero.owner<<7)|0x800
        game.army_offset=0
        game.view.x,game.view.y=hero.x,hero.y
        lib.w1_center_viewport(ct.byref(game.view))
        start,out=work/f"S{i:02}.SAV",f"R{i:02}.SAV"
        assert lib.w1_test_save(bytes(start),demo,ct.byref(game))
        files[start.name]=start.read_bytes()
        trace.group=f"{ed} graphical ruin {i}"
        trace.write(filename,start.name.encode()+b"\0")
        trace.invoke(load,[],1)
        trace.write(EDITIONS[ed][-1],int(seed).to_bytes(4,"little"))
        if not demo: trace.write(0x4516,words([-1,-1]))
        trace.invoke((0xfb6,0x559a) if demo else (0x1b32,0x36a),[0],1)
        trace.invoke(search,[],1)
        keys=b"\rz"
        mouse=[(28+40*(hero.x-game.view.left),15+20*(hero.y-game.view.top)),(560,172)]
        if answer is not None:
            event=(13 if kind==5 else 15)+int(not answer)
            trace.command(10,*HERO[ed][3],2,words([event]))
            # Input on the map and an end-turn shortcut do nothing while a
            # decision is pending. Both frontends must retain the question.
            keys+=b"s\0\x12"+(b"y" if answer else b"n")
            mouse.extend([(150,80),(560,172),(38 if answer else 205,193)])
        trace.write(label,files[start.name][:16])
        trace.write(slot,words([0]))
        trace.write(filename,out.encode()+b"\0")
        trace.invoke(save,[],1)
        expected.append(out)
        actions.append(mouse)
        rows.append((start,out,seed,keys))
    originals=trace.execute(args.dosbox,args.research,ed,files=files,output_files=expected)
    def load_out(path):
        assert lib.w1_test_load(bytes(path),demo,ct.byref(game))
        return sum(u.x >= 0 and u.owner >= 0 for u in units[:game.prod.high])
    for i,(start,out,_,_) in enumerate(rows):
        (work/out).write_bytes(originals[out])
        before=load_out(start)
        after=load_out(work/out)
        if i==2: assert after==before-1 and game.inv.sites[12].reserved[1]==9
        if i==3: assert after==before and game.inv.sites[12].reserved[1]==0
        if i in (9,10): assert after-before==i-8
    with (work/"orders.tsv").open("w",encoding="utf-8",newline="") as f:
        writer=csv.writer(f,delimiter="\t")
        writer.writerow(["start","original","seed","DOS keys (hex)","site kind","guardian","answer"])
        for i,(start,out,seed,keys) in enumerate(rows):
            kind,guard,_,answer=trials[i]
            writer.writerow([start.name,out,seed,keys.hex(),kind,guard,answer])
    def mouse_input(window,index):
        for x,y in actions[index]: click(window,x,y)
    replay(args.windows,args.dos,tables,args.pictures,args.dosbox,
           [(start,originals[out],seed,keys) for start,out,seed,keys in rows],mouse_input)
    print(f"{ed}: both graphical builds matched all {len(trials)} original ruin saves.")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("windows","dos","library","research","pictures","base","dosbox"):
        parser.add_argument(name,type=lambda p:Path(p).resolve())
    parser.add_argument("--edition",choices=EDITIONS,required=True)
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    if args.output:
        args.output.mkdir(parents=True,exist_ok=True)
        compare(args,args.output.resolve())
    else:
        with tempfile.TemporaryDirectory() as directory: compare(args,Path(directory))
