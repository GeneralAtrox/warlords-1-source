"""Compare retail hero, escort and special-army orders with the original DOS functions."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import tempfile

from compare_armies import I
from compare_city_strategy import setup
from compare_computer_strategy import Context, Rules, compare_computer_handoff
from compare_demo_hero import OrderMemory
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Rules as PlayerRules
from compare_reinforcements import finish_turn
from compare_saves import mirror
from compare_world_start import extract


def compare(lib,research,dosbox,entry):
    edition="retail-2.10"
    _,tables=extract(research/edition/EDITIONS[edition][0])
    opening=(I*64).from_buffer_copy(tables[tables.index(b"W1HRSORD")+10:])
    rules=Rules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    movement=list(player.movement)
    movement[2],movement[12],movement[15]=5,5,1
    trace=Trace()
    rng=random.Random(4901)
    outcomes=set()
    for case in range(128):
        mode=case%16
        g,units,tiles=setup(case)
        side=g.prod.player
        home=g.prod.cities[45]
        field=mode in (4,5,6,7)
        g.turn=(1 if entry==0xc and case%8==0 else 4 if mode<=5 else 23)
        g.difficulty[side]=1+case%3
        g.surrender=case%6==0
        g.dip.human[(side+1)%8]=1
        struct.pack_into("<4h",home.end,0,-1,mode in (6,12,13),1,(2,3,5,10)[case%4])
        for j in (8,16,22,32):
            c=g.prod.cities[j]
            c.owner=side
            struct.pack_into("<4h",c.end,0,54,0,2,9)
        g.prod.cities[54].owner=(side+1)%8
        g.prod.cities[55].owner=(side+1)%8
        # At 09b6 the island gate reads the source list again. Cases 12 and
        # 13 differ only in whether the source includes itself.
        player.links[45][:]=[9,17,46 if mode==13 else -1,23,-1,33] if mode<14 else [-1]*6
        if entry==0xa46: player.links[45][:]=[-1]*6
        for i,u in enumerate(units):
            u.owner,u.type,u.x,u.y=(side+2)%8,i%9,73+i%6,83+i%9
            u.strength,u.moves,u.destination_x,u.destination_y=6,12,-1,-1
        g.prod.high=len(units)
        hx,hy=(44,55) if field else (home.x+case%2,home.y)
        for i in (0,1,3):
            u=units[i]
            u.owner,u.type,u.x,u.y=side,(15 if i in (0,1) else 12),hx,hy
        if entry==0x119a: units[0].type=12 if case%2 else 11
        # Leave an escort on a distant city's top-left tile for the summon
        # path. Some cases also have a flying ordinary army beside the hero.
        for j,i in ((8,4),(16,5),(22,6),(32,7)):
            c=g.prod.cities[j]
            units[i].owner,units[i].type,units[i].x,units[i].y=side,2,c.x,c.y
            if case%5==2: units[i].flags=0x40
        if mode in (8,9,12,13):
            units[3].x,units[3].y=75,85
            if mode==9: units[3].destination_x=45
        if mode in (10,11): units[2].owner,units[2].type,units[2].x,units[2].y=side,2,hx,hy
        if mode==2: units[0].flags=0x80
        if mode==1: units[0].destination_x=8
        if mode in (3,7): units[0].secondary_flags=8
        if mode==5: units[3].flags=0x40
        if case%11==0: units[1].x=-1
        for i,site in enumerate(g.inv.sites):
            site.x,site.y,site.type=12+(3*i)%80,10+(7*i)%120,2 if i%5==0 else 1
            if mode>=14: tiles[site.y*109+site.x]|=0x8000
        for i,item in enumerate(g.inv.items):
            item.value=i%4+1
            item.effect=1+i%2
            item.location=0
            item.x,item.y=hx+3+i,hy+4
            if mode in (0,1,2,7,11,15) and i<6:
                item.location=1
                item.x,item.y=home.x+i%2,home.y+(i//2)%2
            if mode in (7,14,15) and i in (8,9):
                item.location,item.carrier=3,0
            if mode in (3,10,11): item.location=1
        ai=Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player))
        ai.movement[:]=movement
        ai.pref[side].alternate=255 if entry==0xc and case%2==0 else case%2
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player),ct.byref(g))
        city=-1 if field else 45
        heroes=6 if case%3==2 else 2
        phase=(I*5)(0,0,0,-77,-23)
        seed=ct.c_uint32(rng.getrandbits(32))
        trace.group=f"retail-2.10 {entry:04x} army decision {case} mode {mode}"
        mirror(trace.write,g,units,tiles,edition)
        trace.write(0x3f8a,bytes(player.links))
        trace.write(0x4376,bytes(ai.movement))
        trace.write(0x3a60+side,bytes([ai.pref[side].alternate]))
        trace.write(0xa056,words([heroes,phase[4] if entry==0xc else city]))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        # DOS reads beyond its ruin table for a still-grounded item order.
        # Give both runs the same original-segment coordinates.
        raw=(ct.c_uint8*65536)()
        maps=(ct.c_uint8*65536)()
        memory=OrderMemory(raw,maps)
        for j in range(14):
            pos=0x7ec6+28*(100+j)
            raw[pos:pos+4]=words([44,64])
            trace.write(pos,words([44,64]))
        args=[0]
        if entry==0xa46:
            args=[0,45]
            result=lib.w1_rally_hero_escort(ct.byref(g),ct.byref(ai),0,45,heroes,ct.byref(seed))
        elif entry==0x03a9:
            result=lib.w1_plan_retail_hero_order(ct.byref(g),ct.byref(ai),0,city,heroes,ct.byref(seed))
        elif entry==0x119a:
            result=lib.w1_plan_retail_special_army(ct.byref(g),ct.byref(ai),0,city,heroes,ct.byref(seed))
        else:
            args=[]
            result=lib.w1_plan_retail_special_orders(ct.byref(g),ct.byref(ai),phase,opening,ct.byref(memory),ct.byref(seed))
            assert result in (0,1)
        trace.invoke((0xd88,entry),args,result)
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        trace.expect(0x3a60+side,bytes([ai.pref[side].alternate]))
        if entry==0xc: trace.expect(0xa056,words([phase[3],phase[4]]))
        mirror(trace.expect,g,units,tiles,edition)
        outcomes.add((result,units[0].destination_x,units[3].destination_x,units[4].destination_x))
    trace.execute(dosbox,research,edition)
    assert len(outcomes)>=3
    print(f"retail-2.10 1d88:{entry:04x}: 128 original decisions, {len(outcomes)} distinct outcomes, {len(trace.checks)} checks")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--w1new",type=Path)
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for entry in (0xa46,0x03a9,0x119a,0xc): compare(lib,args.research.resolve(),args.dosbox.resolve(),entry)
    if args.w1new:
        with tempfile.TemporaryDirectory() as folder:
            compare_computer_handoff(lib,"retail-2.10",args.research.resolve(),args.dosbox.resolve(),
                                     args.w1new.resolve(),Path(folder),finish_turn,complete=True,all_levels=True,
                                     retain=args.output.resolve()/"retail-2.10" if args.output else None)
