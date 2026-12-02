"""Compare original diplomacy, frontier searches, and departure of assembled assaults."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import tempfile

from compare_armies import I
from compare_city_strategy import setup
from compare_computer_strategy import Context, Rules, compare_computer_handoff
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Rules as PlayerRules
from compare_saves import mirror
from compare_world_start import extract
from compare_reinforcements import finish_turn


def compare(lib,research,dosbox,edition,mode):
    demo=int(edition=="demo-1.02")
    _,tables=extract(research/edition/EDITIONS[edition][0])
    rules=Rules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    intact = next(i for i,v in enumerate(player.terrain) if v == 10)
    trace=Trace()
    # The executable still chooses, formats and dispatches its message;
    # consume only the informational display rather than reading a real key.
    message=(0xfb6,0x51de) if demo else (0x19b2,0xa6a)
    trace.command(1,*message,4,b"\xb8\x01\x00\xcb")
    rng=random.Random(2515)
    outcomes=set()
    for k in range(128):
        g,units,tiles=setup(k)
        side=g.prod.player
        g.prod.high=len(units)
        g.turn=4+k%50
        rival=(side+1)%8
        g.dip.human[:]=[rng.randrange(2) for i in range(8)]
        g.dip.target[:]=[(-1 if i%3 else (i+1)%8) for i in range(8)]
        g.dip.target[side]=(-1,rival,(side+5)%8)[k%3]
        g.alive[:]=[int((i+k)%5!=1) for i in range(8)]
        g.alive[side]=1
        g.city_counts[:]=[rng.randrange(20) if g.alive[i] else 0 for i in range(8)]
        if k%9==1: g.city_counts[side]=45
        if k%9==2: g.city_counts[rival]=1
        g.dip.hostility[side][:]=[rng.randrange(-5,18) if k%7 else 4 for i in range(8)]
        if k%11==1: g.dip.hostility[side][:]=[-10]*8
        g.surrender=int(k%4==2)
        plan=(I*85)()
        search=(I*81)(*([56]*80+[6 if k%3 else 0]))
        for j,c in enumerate(g.prod.cities):
            c.owner=(side,rival,(side+2)%8,15,side,15,(side+5)%8)[j%7]
            c.unused82=(side,15,rival)[(k+j)%3]
            c.unused26[:10]=[int(rng.randrange(4)>0) for i in range(10)]
            c.unused26[10:20]=[rng.randrange(1,6) for i in range(10)]
            c.strength[:]=[rng.randrange(1,10) for i in range(10)]
            c.cost[:]=[rng.randrange(1,16) for i in range(10)]
            action=([2,1,3,4,5,2,1] if demo else [3,2,4,5,6,3,1])[j%7] if c.owner==side else 0
            if k%13==2: action=3 if c.owner==side else 0
            plan[j]=action
            target=(j+3)%80 if action in ((4,5) if demo else (5,6)) else -1
            if mode=="launch" and c.owner==side: plan[j]=5 if demo else 6;target=(j+9)%80
            struct.pack_into("<5h",c.end,0,target,(j+k)%5==3,(j+k)%10,(j+k)%7,(j+9)%10)
            if demo:
                tiles[c.y*109+c.x] = intact if (j+k)%9 else 0
            c.vx,c.vy=g.prod.cities[(j//3)*3].x,g.prod.cities[(j//3)*3].y
            player.links[j][:]=[rng.randrange(1,81) if (i+k)%5 else -1 for i in range(6)]
            if j%7==0 and k%7==2: player.links[j][:]=[-1]*6
        for j,u in enumerate(units):
            c=g.prod.cities[(j//2)*4]
            u.owner,u.x,u.y,u.type,u.flags=c.owner,c.x+j%2,c.y,j%16,0x40
            u.destination_x,u.destination_y=-1,-1
        if mode in ("redirect","flight"):
            g.dip.target[side]=rival
            g.alive[rival]=1
            g.dip.human[rival]=1
            g.city_counts[rival]=48
            for idx in (1,2,3,6,10,11): g.prod.cities[idx].owner=rival
            for idx in (1,2,3,6,10,11): player.links[idx][:]=[4,12,-1,-1,-1,-1]
            for idx in (0,1,2):
                u=units[idx]
                c=g.prod.cities[1]
                u.x,u.y,u.owner,u.strength=c.x,c.y,rival,7
        if mode=="vector" and k%7==0:
            home=g.prod.cities[7*(k%11)]
            for idx in range(5):
                plan[idx]=3
                g.prod.cities[idx].vx,g.prod.cities[idx].vy=home.x,home.y
        ai=Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player),ct.byref(g))
        seed=ct.c_uint32(rng.getrandbits(32))
        trace.group=f"{edition} offensive {mode} case {k}"
        mirror(trace.write,g,units,tiles,edition)
        trace.write(0x3456 if demo else 0x3f8a,bytes(player.links))
        trace.write(0x3842 if demo else 0x4376,bytes(player.movement))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        if demo:
            trace.write(0xa24e,bytes(plan)[:160])
            trace.write(0x1b6c,words([k%2]))
            trace.write(0xaabc,words([search[80]]))
        else:
            trace.write(0xb892,words([search[80]]))
            trace.write(0x7e84,words([0]))
            trace.write(0xafbe,bytes(plan)[:160])
            trace.write(0xa13a,bytes(search)[:160])
        if mode=="opponent":
            result=lib.w1_choose_war_opponent(demo,ct.byref(g),side,ct.byref(seed))
            trace.invoke((0xfb6,0xc) if demo else (0x14ef,4),[side],result)
            outcomes.add((result,g.dip.target[side]))
        elif mode=="search":
            source,target=I(-37),I(-17)
            trace.write(0x1440,bytes(source)+bytes(target))
            if demo:
                result=lib.w1_find_demo_frontier_assault(ct.byref(g),ct.byref(ai),plan,search,ct.byref(source),
                                                        ct.byref(target),k%2,k%2,ct.byref(seed))
                trace.invoke((0xfb6,0xbee),[side,0x1440,0x1442,k%2],result)
            else:
                result=lib.w1_find_frontier_assault(ct.byref(g),ct.byref(ai),plan,search,ct.byref(source),
                                                   ct.byref(target),ct.byref(seed))
                trace.invoke((0x14ef,0x1292),[side,0x1440,0x1442],result)
            trace.expect(0x1440,bytes(source)+bytes(target))
            if result:
                if demo:
                    started=lib.w1_start_demo_assault(ct.byref(g),ct.byref(ai),plan,source,target,k%2,ct.byref(seed))
                    trace.invoke((0xfb6,0x3692),[side,source.value,target.value],started)
                else:
                    lib.w1_start_city_assault(ct.byref(g),ct.byref(ai),plan,source,target)
                    trace.invoke((0x17ed,0x1196),[source.value,target.value],1)
            outcomes.add((result,source.value,target.value))
        elif mode=="launch":
            if demo:
                result=lib.w1_launch_demo_assaults(ct.byref(g),ct.byref(ai),plan,ct.byref(seed))
                trace.invoke((0xfb6,0x3740),[],result)
            else:
                lib.w1_launch_ready_assaults(ct.byref(g),ct.byref(ai),plan,ct.byref(seed))
                trace.invoke((0x17ed,0x11c8),[],1)
            outcomes.add(tuple(u.destination_x for u in units))
        elif mode=="vector":
            origin=7*(k%11)
            result=lib.w1_vector_demo_assault_units(ct.byref(g),ct.byref(ai),plan,origin,k%2)
            trace.invoke((0xfb6,0x3da0),[side,origin],result)
            reinforced=lib.w1_reinforce_demo_assaults(ct.byref(g),ct.byref(ai),plan,k%2)
            trace.invoke((0xfb6,0x3d54),[side],reinforced)
            outcomes.add((result,tuple(c.remaining for c in g.prod.cities)))
        elif mode in ("redirect","flight"):
            target=I((1,2,3,6,10,11,k%80)[k%7])
            origin=(0,4,70)[k%3]
            trace.write(0x1440,bytes(target))
            if mode=="redirect":
                result=lib.w1_redirect_demo_assault(ct.byref(g),ct.byref(ai),ct.byref(target),ct.byref(seed))
                trace.invoke((0xfb6,0x432c),[0x1440,origin],result)
            else:
                result=lib.w1_choose_flying_target(ct.byref(g),ct.byref(ai),origin,ct.byref(target),ct.byref(seed))
                trace.invoke((0xfb6,0x40c4),[origin,0x1440],result)
            trace.expect(0x1440,bytes(target))
            outcomes.add((result,target.value))
        if demo:
            trace.expect(0xa24e,bytes(plan)[:160])
        else:
            trace.expect(0xafbe,bytes(plan)[:160])
            trace.expect(0xa13a,bytes(search)[:160])
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        mirror(trace.expect,g,units,tiles,edition)
    trace.execute(dosbox,research,edition)
    assert len(outcomes)>2
    if mode in ("vector","redirect","flight"): assert {r for r,_ in outcomes}=={0,1}
    print(f"{edition}: 128 {mode} decisions, {len(outcomes)} outcomes, {len(trace.checks)} original checks")

def frontier_position(g,units,tiles,player,side,case):
    # Make the neutral cities bordering the computer's home actual enemy
    # holdings. Use the same two-by-two tile IDs and totals as a conquest.
    home_index=next(i for i,c in enumerate(g.prod.cities) if c.owner==side)
    enemy=(side+1)%8
    g.dip.target[side]=enemy
    g.dip.hostility[side][enemy]=20
    for link in player.links[home_index]:
        if link==-1: continue
        c=g.prod.cities[link-1]
        if c.owner!=15: continue
        c.owner=enemy
        g.city_counts[enemy]+=1
        g.income[enemy]+=c.income
        for corner,(dx,dy) in enumerate(zip(g.prod.tx,g.prod.ty)):
            pos=(c.y+dy)*109+c.x+dx
            tiles[pos]=(tiles[pos]&0xf000)|(enemy<<7)|(90+enemy*4+corner)

def handoffs(lib,research,dosbox,w1new,retain,edition="retail-2.10"):
    searched=[]
    def finish(*args):
        plan=finish_turn(*args)
        searched.append(bool(plan[84]))
        return plan
    with tempfile.TemporaryDirectory() as folder:
        compare_computer_handoff(lib,edition,research,dosbox,w1new,Path(folder),finish,complete=True,
                                 all_levels=True,configure_position=frontier_position,retain=retain)
    assert any(searched)
    print(f"{edition}: {sum(searched)} complete handoffs ran the offensive search")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--w1new",type=Path)
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for ed,mode in (("demo-1.02","opponent"),("demo-1.02","search"),("demo-1.02","launch"),("demo-1.02","vector"),
                    ("demo-1.02","redirect"),("demo-1.02","flight"),
                    ("retail-2.10","opponent"),("retail-2.10","search"),
                    ("retail-2.10","launch")):
        compare(lib,args.research.resolve(),args.dosbox.resolve(),ed,mode)
    if args.w1new:
        for ed in EDITIONS:
            handoffs(lib,args.research.resolve(),args.dosbox.resolve(),args.w1new.resolve(),
                     args.output.resolve()/ed if args.output else None,ed)
