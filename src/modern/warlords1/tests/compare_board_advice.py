"""Compare a hero's Seer and Oracle visits through DOS, Windows mouse and DOS keyboard."""
import argparse
import csv
import ctypes as ct
from pathlib import Path
import tempfile

from check_board_window import click
from compare_armies import Army
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_ruin_encounters import original_search
from compare_saves import LAYOUT, SavedGame
from compare_seer_advice import event, cursor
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
    for draw in (("1000:abc0","1000:3c8e") if demo else ("1c65:008f","1312:1b0e")):
        trace.command(1,*address(draw),4,bytes.fromhex("b8 01 00 cb"))
    load,save,filename,slot,label,*_=LAYOUT[ed]
    rows,files,expected,actions=[],{},[],[]
    # Each scrolled list is opened from the original Search and advice buttons.
    trials=((1,0,"x",0),(7,0,"x",0),(1,1,"x",0),(7,1,"x",0),
            (1,0,"i",0),(7,0,"i",4),(1,1,"i",13),(7,1,"i",-1),
            (1,0,"s",1),(7,0,"s",7),(1,1,"s",39),(7,1,"s",-1))
    for i,(site,used,mode,index) in enumerate(trials):
        assert lib.w1_test_load(bytes(args.base),demo,ct.byref(game))
        hero=next(u for u in units[:game.prod.high] if u.type==15 and u.owner>=0)
        old=Army.from_buffer_copy(hero)
        game.prod.player=hero.owner
        spot=game.inv.sites[site]
        assert spot.type==2
        hero.x,hero.y,hero.moves=spot.x,spot.y,1+i
        game.seer,game.oracle=(used,1-used) if site==1 else (1-used,used)
        seed=921+i
        lib.w1_refresh_army_tile_occupancy(tiles,units,game.prod.high,ct.byref(old))
        pos=hero.y*109+hero.x
        tiles[pos]=(tiles[pos]&0x787f)|(hero.owner<<7)|0x800
        game.view.x,game.view.y=hero.x,hero.y
        game.army_offset=0
        lib.w1_center_viewport(ct.byref(game.view))
        start,out=work/f"S{i:02}.SAV",f"R{i:02}.SAV"
        assert lib.w1_test_save(bytes(start),demo,ct.byref(game))
        files[start.name]=start.read_bytes()
        trace.group=f"{ed} board advice {i}"
        trace.write(filename,start.name.encode()+b"\0")
        trace.invoke(load,[],1)
        trace.write(EDITIONS[ed][-1],int(seed).to_bytes(4,"little"))
        if not demo: trace.write(0x4516,words([-1,-1]))
        trace.invoke((0xfb6,0x559a) if demo else (0x1b32,0x36a),[0],1)
        trace.invoke(search,[],1)
        keys=b"\rz"
        mouse=[(28+40*(hero.x-game.view.left),15+20*(hero.y-game.view.top)),(560,172)]
        # A map click / Alt+E must leave the pending advice choice intact.
        mouse.append((100,60))
        keys+=b"\0\x12"
        if mode=="x":
            event(trace,ed,8)
            mouse.append((355,193))
            keys+=b"x"
        else:
            event(trace,ed,9 if mode=="i" else 10)
            keys+=mode.encode()
            mouse.append((42 if mode=="i" else 200,193))
            for button in [19]+[20]*max(0,index):
                event(trace,ed,button)
                keys+=b"[" if button==19 else b"]"
                mouse.append((42 if button==19 else 205,193))
            if index<0:
                event(trace,ed,22)
                keys+=b"x"
                mouse.append((470,193))
            else:
                trace.expect(cursor(ed),words([index]))
                event(trace,ed,21)
                keys+=b"\r"
                mouse.append((355,193))
        trace.write(label,files[start.name][:16])
        trace.write(slot,words([0]))
        trace.write(filename,out.encode()+b"\0")
        trace.invoke(save,[],1)
        rows.append((start,out,seed,keys))
        expected.append(out)
        actions.append(mouse)
    originals=trace.execute(args.dosbox,args.research,ed,files=files,output_files=expected)
    for _,out,_,_ in rows: (work/out).write_bytes(originals[out])
    with (work/"orders.tsv").open("w",encoding="utf-8",newline="") as f:
        writer=csv.writer(f,delimiter="\t")
        writer.writerow(["start","original","seed","DOS keys (hex)","seer/oracle","previously visited","subject","row"])
        for i,(start,out,seed,keys) in enumerate(rows): writer.writerow([start.name,out,seed,keys.hex(),*trials[i]])
    def use_mouse(window,index):
        for x,y in actions[index]: click(window,x,y)
    replay(args.windows,args.dos,tables,args.pictures,args.dosbox,
           [(start,originals[out],seed,keys) for start,out,seed,keys in rows],use_mouse)
    print(f"{ed}: both graphical builds matched all {len(trials)} original Seer/Oracle saves.")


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
