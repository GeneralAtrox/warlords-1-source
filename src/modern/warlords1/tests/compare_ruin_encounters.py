"""Play the original Search command and altar/throne responses against native gameplay."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, I, VERSIONS
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_inventory import LAYOUT as ITEMS
from compare_player_orders import Orders, Rules, hardware
from compare_player_search import Search, search_entries, set_army_pointer
from compare_recruitment import Rules as HeroRules, LAYOUT as HERO
from compare_saves import SavedGame, mirror
from compare_world_start import extract


class Encounter(ct.Structure):
    _fields_=[("outcome",ct.c_int),("site",I),("guardian",I),("amount",I)]


def original_search(trace, ed):
    demo=int(ed=="demo-1.02")
    probe,_,_=search_entries(trace,ed)
    hardware(trace,demo)
    # Gameplay sends the original button events separately. Skip drawing,
    # sound and the blocking presentation loop while obtaining DOS saves.
    draws=("1000:7222 1000:df39 1000:d19c 1000:413e 1000:43d4 1000:441e 1000:71e2" if demo else
           "17f0:04c6 2289:090f 12ab:0048 1312:20d8 1312:23b8 1312:236e 17f0:0486")
    for a in draws.split(): trace.command(1,*address(a),4,bytes.fromhex("b8 01 00 cb"))
    return probe


def compare(lib,ed,research,dosbox):
    demo=int(ed=="demo-1.02")
    _,tables=extract(research/ed/EDITIONS[ed][0])
    heroes=HeroRules.from_buffer_copy(tables[tables.index(b"W1HERO1\0")+8:])
    guards=(I*12).from_buffer_copy(tables[tables.index(b"W1MARCH1")+10:])
    rules=Rules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    site_tile=next(i for i,value in enumerate(rules.terrain) if value==11)
    tile_seg,army_seg,_,_,_,group,_,active,slots,_=VERSIONS[ed][4:]
    hero_pointer=0xa546 if demo else 0xb2b6
    trace=Trace()
    probe=original_search(trace,ed)
    checks=set()
    for k in range(192):
        g,order,initial,result=SavedGame(),Orders(),Search(),Encounter()
        pool=(Army*32)()
        tiles=(ct.c_uint16*(109*156))()
        seed=ct.c_uint32((k*151718429+57)&0xffffffff)
        index,kind=12,(0,4,5,6,7,8)[k%6]
        x,y=30,40
        side=k%8
        g.prod.pool,g.prod.tiles,g.prod.high,g.prod.player=pool,tiles,12,side
        hero=pool[2]
        for i,u in enumerate(pool):
            u.x,u.y,u.owner,u.type=x+4+(i%2),y+1,side,2
            if i>=g.prod.high:u.x=u.y=u.owner=u.type=-1
            u.hp,u.moves,u.strength,u.upkeep,u.destination_x,u.destination_y=1,29,3,4,-1,-1
        for i in range(2,3+(k%5)): pool[i].x,pool[i].y=x,y
        hero.type,hero.serial,hero.strength=15,2,(0,1,4,7,8,9)[k//6%6]
        g.inv.active[2]=1;g.inv.count=1
        g.inv.items[0].location,g.inv.items[0].carrier,g.inv.items[0].effect=3,2,1
        g.inv.items[0].value=(k//5)%3
        g.prod.upkeep[side]=50
        struct.pack_into("<h",g.players,side*20+2,535)
        spot=g.inv.sites[index]
        spot.x,spot.y,spot.type=x,y,kind
        spot.reserved[0]=3
        spot.reserved[1]=(5+(k//6)%6) if kind==8 else (0,0,3,10)[k//6%4]
        for i,u in enumerate(pool[:g.prod.high]):
            tiles[u.y*109+u.x]|=0x800|(side<<7)
        tiles[y*109+x]|=site_tile
        order.game,order.rules,order.edition,order.rng=ct.pointer(g),ct.pointer(rules),demo,ct.pointer(seed)
        order.selection.leader=order.hero=ct.pointer(hero)
        order.selection.group=int(k%4!=0)
        g.moves=order.selection.moves=26
        g.army_offset=2*ct.sizeof(Army)
        for i in range(8):
            if i<2: order.selection.slot[i]=ct.pointer(pool[i+2])
        trace.group=f"{ed} ruin Search {k} type {kind}"
        mirror(trace.write,g,pool,tiles,ed)
        trace.write(ITEMS[ed][8],words([g.inv.count]))
        trace.write(EDITIONS[ed][-1],bytes(seed))
        trace.write(group,words([order.selection.group]))
        set_army_pointer(trace,army_seg,active,2)
        set_army_pointer(trace,army_seg,hero_pointer,2)
        for i in range(8): set_army_pointer(trace,army_seg,slots+i*4,i+2 if i<2 else None)
        assert lib.w1_search_player_tile(ct.byref(order),ct.byref(initial))==4 and initial.site==index
        outcome=lib.w1_enter_hero_ruin(ct.byref(order),index,guards,heroes.models,ct.byref(result))
        trace.invoke(probe,[],1)
        if outcome in (6,7):
            accept=int((k//6)%2==0)
            event=(13 if outcome==6 else 15)+(1-accept)
            trace.command(10,*HERO[ed][3],2,words([event]))
            outcome=lib.w1_answer_hero_ruin(ct.byref(order),ct.byref(result),accept)
        checks.add((kind,outcome,result.amount))
        trace.expect(EDITIONS[ed][-1],bytes(seed))
        trace.expect(ITEMS[ed][8],words([g.inv.count]))
        mirror(trace.expect,g,pool,tiles,ed)
    trace.execute(dosbox,research,ed)
    assert {outcome for _,outcome,_ in checks}=={1,2,3,4,5,8,9}
    print(f"{ed}: 192 Search encounters, {len(checks)} distinct reward/choice outcomes, {len(trace.checks)} checks")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for arg in ("library","research","dosbox"): parser.add_argument(arg,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for ed in ([args.edition] if args.edition else EDITIONS):
        compare(lib,ed,args.research.resolve(),args.dosbox.resolve())
