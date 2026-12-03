"""Replay the computer's city production pass and its post-march home-defense pass."""
import argparse
import ctypes as ct
import random
import struct
import tempfile
from pathlib import Path

from compare_armies import I
from compare_city_strategy import CityRules, review_cities, setup
from compare_computer_strategy import Context, Rules as ComputerRules, compare_computer_handoff
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_marches import MarchState
from compare_player_orders import Rules as PlayerRules
from compare_saves import mirror
from compare_turns import Turns, branch
from compare_world_start import extract


class Supply(ct.Structure):
    _fields_ = [("incoming",ct.c_uint8*80),("roles",ct.c_uint8*80),("strength",I*80),
                ("enhanced",I),("last",I),("offensive",I*81),("have_expansion_movement",I),("expansion_movement",I)]

def compare_idle_special_preference(lib,research,dosbox):
    edition="retail-2.10"
    trace=Trace()
    for k in range(24):
        g,units,tiles=setup(k)
        side=g.prod.player
        g.prod.high=0
        g.difficulty[side]=1+k%3
        g.dip.target[side]=-1
        initial=(255,255,0,1)[k%4]
        ai=Context()
        ai.pref[side].alternate=initial
        seed=ct.c_uint32(53+k)
        turn=Turns()
        turn.game=ct.pointer(g)
        turn.rng=ct.pointer(seed)
        trace.group=f"{edition} idle special orders preference {initial} seed {seed.value}"
        mirror(trace.write,g,units,tiles,edition)
        trace.write(0xacc8,words([0]))
        trace.write(0x3a60+side,bytes([initial]))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        assert lib.w1_prepare_retail_special_orders(ct.byref(turn),ct.byref(ai))==1
        trace.invoke((0xd88,0x000c),[],1)
        trace.expect(0x3a60+side,bytes([ai.pref[side].alternate]))
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        assert ai.pref[side].alternate in (0,1)
    trace.execute(dosbox,research,edition)
    print(f"{edition}: 24 idle special-order preference initializations and retained choices")

def compare(lib,edition,research,dosbox,defense):
    demo=int(edition=="demo-1.02")
    _,tables=extract(research/edition/EDITIONS[edition][0])
    rules=CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    computer=ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    rng=random.Random(2293)
    trace=Trace()
    segment,entry,prolog=(0xfb6,0x2748,0x2750) if demo else (0x17ed,0x6,0xe)
    if defense:
        # DI in retail initially comes from this caller-local word. A city with
        # no available unit can retain the previous iteration's choice.
        frame = bytes.fromhex("a1 40 14 89 46 d8") if not demo else b""
        if frame: trace.command(1,segment,prolog,len(frame),frame)
        branch(trace,segment,prolog+len(frame),0x2cc4 if demo else 0x4f1)
    else:
        branch(trace,segment,prolog,0x2bb3 if demo else 0x427)
        branch(trace,segment,0x2cba if demo else 0x4db,0x2e00 if demo else 0x614)
    changed=vectored=redirected=0
    for k in range(112):
        g,units,tiles=setup(k)
        side=g.prod.player
        g.turn=k%16
        g.difficulty[side]=k%4
        g.enhance[side]=k%3==0
        gold=(0,29,31,49,50,70,200,1300,7000)[k%9]
        struct.pack_into("<h",g.players,side*20+2,gold)
        plan=(I*85)()
        supply=Supply()
        supply.enhanced=k%3==1
        supply.last=3
        for i,c in enumerate(g.prod.cities):
            c.owner=side if i%8==0 or i==45 else (side+1)%8
            c.income=7+k%5
            c.defense=(k+i)%4
            for j in range(10):
                c.unused26[j]=rng.randrange(3)!=0
                c.unused26[10+j]=rng.randrange(1,9)
                c.strength[j]=rng.randrange(1,10)
                c.cost[j]=rng.randrange(3,14)
            c.type=rng.randrange(10)
            c.remaining=(k+i)%4 if (k+i)%3==0 else 0
            c.vector=(i+k)%3!=0
            dest=g.prod.cities[8*((k+i)%10)]
            c.vx,c.vy=dest.x,dest.y
            if k%7==2: c.vx=0
            if k%9==2 and i%16==0: c.unused26[:10]=bytes(10)
            target=21 if i%16==0 else -1
            struct.pack_into("<5h",c.end,0,target,(k//3)%2,(k+i)%10,
                             (k+i)%4 if not demo else rng.randrange(10),0)
            plan[i]=(k+i//8)%8-1
            for offset in (0,1,109,110): tiles[c.y*109+c.x+offset] = 24 | (0x800 if (k+i)%3==0 else 0)
        for i,u in enumerate(units):
            city=g.prod.cities[21+i%3]
            u.owner,u.type,u.x,u.y,u.strength=city.owner,rng.randrange(16),city.x,city.y,rng.randrange(1,10)
        g.prod.high=len(units)
        ai=Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(computer),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(computer),ct.byref(player),ct.byref(g))
        trace.group=f"{edition} {'defense' if defense else 'reinforcements'} position {k}"
        mirror(trace.write,g,units,tiles,edition)
        seed=ct.c_uint32(rng.getrandbits(32))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        if demo: trace.write(0x1b6c,words([supply.enhanced]))
        else:
            trace.write(0x1440,words([supply.last]))
            trace.write(0xa1f8,bytes(supply.incoming))
            trace.write(0xa248,bytes(supply.roles))
            trace.write(0xa298,bytes(supply.strength))
        order_addr=0xa24e if demo else 0xafbe
        trace.write(order_addr,bytes(plan)[:160])
        before=bytes(g.prod.cities)
        earlier=bytes(plan)
        if defense: lib.w1_fill_unguarded_city_production(demo,ct.byref(g),ct.byref(ai),ct.byref(supply))
        else: lib.w1_order_city_reinforcements(demo,ct.byref(g),ct.byref(ai),ct.byref(rules),plan,
                                              ct.byref(supply),ct.byref(seed))
        trace.invoke((segment,entry),[],1)
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        trace.expect(order_addr,bytes(plan)[:160])
        if not demo:
            trace.expect(0xa1f8,bytes(supply.incoming))
            trace.expect(0xa248,bytes(supply.roles))
            trace.expect(0xa298,bytes(supply.strength))
        mirror(trace.expect,g,units,tiles,edition)
        changed+=before!=bytes(g.prod.cities)
        redirected+=earlier!=bytes(plan)
        vectored+=any(c.owner==side and c.remaining>0 and c.vector for c in g.prod.cities)
    trace.execute(dosbox,research,edition)
    assert changed>30
    if not defense: assert vectored>0
    if not demo and not defense: assert redirected
    print(f"{edition}: 112 {'post-march defense' if defense else 'reinforcement'} passes, "
          f"{changed} changed production, {redirected} changed city roles, {len(trace.checks)} checks")

def finish_turn(lib,turns,context,computer,player,tables):
    plan=review_cities(lib,turns,context,computer,player,tables)
    rules=CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    supply=Supply()
    state=MarchState()
    state.ally=state.follow=state.march.last=-1
    state.observe=1
    guards=(I*77)()
    guards[:12]=(I*12).from_buffer_copy(tables[tables.index(b"W1MARCH1")+10:])
    if b"W1HRSORD" in tables:
        guards[12:76]=(I*64).from_buffer_copy(tables[tables.index(b"W1HRSORD")+10:])
        guards[76]=1
    assert lib.w1_issue_computer_production(ct.byref(turns),ct.byref(context),ct.byref(rules),
                                            plan,ct.byref(supply))==12
    phase=lib.w1_complete_computer_marches(ct.byref(turns),ct.byref(context),ct.byref(computer),ct.byref(player),
                                          ct.byref(state),guards,ct.byref(supply),None)
    assert phase in (0,6),phase
    return plan

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    parser.add_argument("--w1new",type=Path)
    parser.add_argument("--output",type=Path,help="Retain local GUI replay saves and an input manifest per edition")
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for edition in ([args.edition] if args.edition else EDITIONS):
        if edition=="retail-2.10": compare_idle_special_preference(lib,args.research.resolve(),args.dosbox.resolve())
        for defense in (False,True): compare(lib,edition,args.research.resolve(),args.dosbox.resolve(),defense)
        if args.w1new:
            with tempfile.TemporaryDirectory() as temp:
                compare_computer_handoff(lib,edition,args.research.resolve(),args.dosbox.resolve(),
                                         args.w1new.resolve(),Path(temp),finish_turn,complete=True,
                                         retain=args.output.resolve()/edition if args.output else None)
