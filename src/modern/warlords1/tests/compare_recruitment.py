"""Replay hero offers, hire/decline/name input, creation and the gameplay portion of both turn openers."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import sys

from compare_armies import Army, AP, I, VERSIONS
from compare_demo_hero import HeroAI
from compare_exploration import Ruin, Item, Preferences
from compare_strategy import Targets, Strategy
from compare_dos import EDITIONS
from compare_gameplay import Trace, words, LAYOUT as GAME
from compare_inventory import LAYOUT as OBJECTS
from compare_saves import FIELDS, SavedGame, LAYOUT as SAVES
sys.path.insert(0,str(Path(__file__).resolve().parents[4]/"tools"))
from prepare_scenario import extract

P=ct.POINTER
U=ct.c_uint32
class Rules(ct.Structure):
    _fields_=[("names",(ct.c_char*16)*64),("suffixes",(ct.c_char*6)*11),("computer",ct.c_char*18),
              ("movement",I*16),("counts",I*8),("models",Army*6)]
class Offer(ct.Structure):
    _fields_=[(s,I) for s in ("price","existing","city","x","y","supervisor")]+[
        ("recruit",AP),("decision",ct.c_int),("name",ct.c_char*24)]

LAYOUT={
    "retail-2.10": ((0x1cad,6),(0x1cad,0x438),(0x888,0xfe2),(0x312,0x11e0),(0xa12,0x7e),(0x174c,0),
                    0x65e6,0xa344,0xa880,0x2080),
    "demo-1.02": ((0xfb6,0x6238),(0xfb6,0x669c),(0,0x86a6),(0,0x358a),(0,0x8daa),(0xfb6,0x1d28),
                  0x5a50,0x953c,0x9b72,0x17a0),
}

def setup_display(trace,demo,load_segment,name_entry):
    # The DOS event loop has no video driver in this fixture. Supply immediate
    # returns only for display/input callbacks (the original naming code still rolls).
    if demo:
        graphics=[(0,x) for x in (0x7222,0x8a0a,0x33fa,0x3c8e,0x61e0,0x71e2,
                 0x5c1c,0x5cb8,0x8f24,0x8a68,0x4086,0x43d4,0x441e)]
        graphics += [(0xfb6,x) for x in (0xe9d2,0xd816,0xe5d0,0xe386,0xee4e,0x7f28,0x6c00,0xb8aa,0xb40c,0x1f1c)]
        modal=(0,0x413e)
        later=[(0xfb6,0x204a),(0xfb6,0x2748)]
    else:
        graphics=[(0x6c7,0x150),(0x6c7,0x1ec),(0x1e41,0x32c),(0x312,0x2016),
                  (0x312,0x236e),(0x1d3c,0xb8),(0x21e1,0x4e0),(0xa12,0x214),
                  (0x9d8,0x38),(0x24b7,0x370),(0x21e1,0x42),(0x174c,0x1ea),(0x312,0x23b8)]
        modal=(0x312,0x20d8)
        later=[(0x174c,0x318),(0x17ed,6)]
    for entry in graphics:
        trace.command(1,*entry,4,b"\xb8\x01\x00\xcb")
    # For modal 7 jump to the original name chooser, bypassing the drawing/event loop.
    trace.command(1,*modal,5,b"\xea"+words([name_entry[1],load_segment+name_entry[0]]))
    return later

def compare(lib,edition,research,dosbox):
    demo=int(edition=="demo-1.02")
    offer_entry,create,name_entry,events,human_turn,ai_turn,price,had,name_buf,super_ds=LAYOUT[edition]
    tile_seg,army_seg,high,side_ds,upkeep,_,_,leader,_,view=VERSIONS[edition][4:]
    exe=research/edition/EDITIONS[edition][0]
    image=exe.read_bytes()
    _,table=extract(exe)
    blob=table[table.index(b"W1HERO1\0")+8:]
    rules=Rules.from_buffer_copy(blob)
    native=Trace()
    native.capture("segment",army_seg,2)
    native.execute(dosbox,research,edition)
    segment=struct.unpack("<H",native.captures["segment"])[0]
    ds=SAVES[edition][-1]
    load_segment=segment-struct.unpack_from("<H",image,ds+army_seg)[0]
    rng=random.Random(96312)
    coverage=set()
    comparisons=0
    for action,n in (("movement",16),("name",72),("creation",96),("paid_cpu",16),("offer",128),("human_start",24),("computer_start",24)):
        trace=Trace()
        follow=setup_display(trace,demo,load_segment,name_entry)
        if action=="computer_start":
            # This comparison ends after recruitment; the original's later production
            # and strategic AI entries are excluded explicitly here.
            for entry in follow:trace.command(1,*entry,4,b"\xb8\x01\x00\xcb")
        for k in range(n):
            seed=U(rng.getrandbits(32))
            g=SavedGame()
            pool=(Army*2000)()
            tiles=(ct.c_uint16*(109*156))()
            side=k%8
            human=(k%2==0 if action not in ("human_start","computer_start") else action=="human_start")
            g.prod.pool,g.prod.tiles,g.prod.player,g.prod.high=pool,tiles,side,44
            g.prod.tx[:]=[0,1,0,1];g.prod.ty[:]=[0,0,1,1]
            for i,u in enumerate(pool[:54]):
                u.type=u.x=u.y=u.owner=-1
                u.destination_x,u.destination_y=44,67
                u.reserved13,u.reserved14,u.reserved17=0x73,66,0x45
                if i<36:
                    u.x,u.y,u.type,u.owner=90+i%2,110+i%3,i%12,(side+i)%8
                    u.strength,u.moves,u.max_moves,u.flags,u.secondary_flags=4,1+i%6,8,0xc3,7
            g.turn=1 if action.endswith("_start") or k%4<2 else 7
            g.dip.human[side]=human
            g.difficulty[side]=k%4
            g.inv.count=4;g.inv.active[:]=[int(j<k%8) for j in range(40)]
            for i,city in enumerate(g.prod.cities):
                city.x,city.y=7+(i%10)*8,7+(i//10)*14
                city.owner=side if i<(40 if k%9==0 else 6) else 15
                city.income,city.defense=8,2
                struct.pack_into("<hh",g.prod.cities,i*100+90,-1 if i%3==0 else 10,2)
                struct.pack_into("<h",g.prod.cities,i*100+94,i%15)
            g.city_counts[side]=sum(c.owner==side for c in g.prod.cities)
            struct.pack_into("<5h",g.players,side*20,side,160 if k%5==0 else 2500,0,g.prod.cities[2].x,g.prod.cities[2].y)
            if k%9==7 and action=="human_start":
                g.prod.cities[2].owner=15
                g.city_counts[side]-=1
            offer=Offer()
            offer.city=4;offer.x=42;offer.y=62;offer.price=320;offer.existing=int(k%3==0)
            if action=="movement" or action.endswith("_start"):
                pool[3].owner,pool[3].x,pool[3].y=side,-1,-1
                pool[3].flags,pool[3].moves=0x40,k%9-4
            if action=="creation":
                # Exercise all four eligible city squares and the full-garrison case.
                city=g.prod.cities[offer.city]
                occupied=k%5
                for i in range(occupied*8):
                    t=i//8
                    pool[i].x,pool[i].y=city.x+g.prod.tx[t],city.y+g.prod.ty[t]
                    pool[i].owner=side
                # With a previous hero the original CPU assigns follow-up orders. The
                # standalone payment cases here use a human side when that path is due.
                if g.turn>1 and offer.existing:g.dip.human[side]=1
            if action=="offer":
                if k%11==0:g.surrender=1
                if k%13==0:
                    for i in range(40):pool[i].owner,pool[i].type=side if i<2 else (side+1)%8,15
                elif k%7==0:
                    for i in range(6):pool[i].owner,pool[i].type=side,15
                elif k%3==0 and (human or g.turn==1):pool[1].owner,pool[1].type=side,15
                if g.turn!=1 and k%3==0:
                    # Make the appearance check succeed for a range of hiring decisions.
                    seed.value=k
            if action=="name":
                if k<2:seed.value=(20057,30091)[k]
                g.suffix=k%11;g.used_names[:]=[int(k%6==0 or j%5!=k%5) for j in range(100)]
            ai_pointer=None
            if action=="paid_cpu":
                # An experienced computer side hires a hero and assigns an actual ruin order.
                g.turn=7;g.dip.human[side]=0;g.difficulty[side]=2;offer.existing=1
                pool[0].type=15;pool[0].owner=side
                ruins,pref,items=(Ruin*40)(),Preferences(),(Item*14)()
                for j,ruin in enumerate(ruins):
                    ruin.x,ruin.y,ruin.type,ruin.explored=41+j,8,2,int(j!=k)
                    if j==k:ruin.x,ruin.y=g.prod.cities[4].x+2,g.prod.cities[4].y
                    g.inv.sites[j].x,g.inv.sites[j].y,g.inv.sites[j].type=ruin.x,ruin.y,ruin.type
                    tiles[ruin.y*109+ruin.x]=0x8000 if ruin.explored else 0
                # Sites have distinct coordinates even when j==0.
                if k!=0:
                    ruins[0].x=g.inv.sites[0].x=27;tiles[8*109+27]=0x8000
                strategy=Strategy(None,None,pool,g.prod.high,rules.movement,None,None,ct.pointer(g.inv))
                targets=Targets(ruins,ct.pointer(pref),items,0,0)
                ai=HeroAI(ct.pointer(strategy),ct.pointer(targets),tiles,None,g.dip.human,g.dip.target,
                          None,None,None,side,2,0,-1)
                ai_pointer=ct.pointer(ai)
                # Pick a seed which leaves the hero without an entourage.
                seed.value=next(v for v in range(7000+500*k,150000) if ((v*214013+2531011)>>16&32767)>26000)
                trace.write(0x7398 if demo else 0x7ec6,bytes(g.inv.sites))
                trace.write((0x30f2 if demo else 0x3a60)+side,bytes(1))
                trace.write((0x30fa if demo else 0x3a68)+6*side,bytes(6))
            entered=("SUPERVISOR" if k%17==0 else "Ailith"+str(k)).encode()
            trace.group=f"{action} {k} turn {g.turn} human {human}"
            trace.write(0,bytes(pool)[:54*24],army_seg);trace.write(0x42,bytes(tiles),tile_seg)
            trace.write(high,words([g.prod.high]));trace.write(side_ds,words([side]))
            trace.write(leader,bytes(4));trace.write(GAME[edition]["cities"],bytes(g.prod.cities))
            trace.write(OBJECTS[edition][8],words([g.inv.count]))
            trace.write(price,words([offer.price]));trace.write(had,words([offer.existing,offer.city,0,0,offer.x,offer.y]))
            trace.write(super_ds,bytes(2));trace.write(name_buf,bytes(24))
            for field,rs,dd in FIELDS:
                fields=("prod.upkeep","income","city_counts","players","inv.active","dip.human","turn","surrender",
                        "difficulty","used_names","suffix","hero_names","view.x","view.y","view.left","view.right","view.top","view.bottom")
                if field not in fields or (demo and dd is None):continue
                v=g
                for part in field.split("."):v=getattr(v,part)
                data=words([v]) if isinstance(v,int) else bytes(v)
                if field=="hero_names" and demo:data=data[:720]
                trace.write(dd if demo else rs,data)
            trace.write(EDITIONS[edition][-1],bytes(seed))
            if action=="movement":
                answer=lib.w1_refresh_side_movement(demo,ct.byref(g))
                trace.invoke((0,0x8d3c) if demo else (0xa12,0),(),answer)
            elif action=="name":
                buf=ct.create_string_buffer(24)
                lib.w1_suggest_hero_name(demo,ct.byref(g),ct.byref(rules),buf,ct.byref(seed))
                trace.command(10,*name_entry,0)
                trace.expect(name_buf,buf.value+b"\0")
            elif action in ("creation","paid_cpu"):
                lib.w1_create_named_hero(demo,ct.byref(g),ct.byref(rules),ct.byref(offer),entered,ai_pointer,ct.byref(seed))
                trace.write(0x1470,entered+b"\0")
                trace.command(10,*create,2,words([0x1470]))
                coverage.add(("placement",bool(offer.recruit)))
                if action=="paid_cpu" and offer.recruit.contents.destination_x != 100+k:
                    raise ValueError(f"Expected ruin order {100+k}, got {offer.recruit.contents.destination_x}")
            else:
                if action=="offer":
                    result=lib.w1_offer_hero(demo,ct.byref(g),ct.byref(rules),ct.byref(offer),None,ct.byref(seed))
                    trace.invoke(offer_entry,(),result)
                else:
                    lib.w1_begin_first_turn(demo,ct.byref(g),ct.byref(rules),ct.byref(offer),side,ct.byref(seed))
                    trace.invoke(human_turn if human else ai_turn,(side,),1)
                if offer.decision==1:
                    accept=(k//4)%2==0
                    lib.w1_handle_hero_input(demo,ct.byref(g),ct.byref(rules),ct.byref(offer),0x35 if accept else 0x36,None,ct.byref(seed))
                    trace.command(10,*events,2,words([0x35 if accept else 0x36]))
                    coverage.add(("choice",accept))
                if offer.decision==2:
                    trace.expect(name_buf,bytes(offer.name)+b"\0")
                    lib.w1_handle_hero_input(demo,ct.byref(g),ct.byref(rules),ct.byref(offer),0x1e,entered,ct.byref(seed))
                    trace.write(name_buf,entered+b"\0");trace.command(10,*events,2,words([0x1e]))
            trace.expect(EDITIONS[edition][-1],bytes(seed))
            trace.expect(had,words([offer.existing,offer.city]))
            trace.expect(price,words([offer.price]));trace.expect(super_ds,words([offer.supervisor]))
            trace.expect(had+8,words([offer.x,offer.y]))
            trace.expect(0,bytes(pool)[:54*24],army_seg);trace.expect(high,words([g.prod.high]))
            trace.expect(0x42,bytes(tiles),tile_seg)
            trace.expect(0x1b72 if demo else 0x2478,words([g.seer,g.oracle]))
            trace.expect(OBJECTS[edition][7],bytes(g.inv.active));trace.expect(OBJECTS[edition][8],words([g.inv.count]))
            trace.expect(0xbeb4 if demo else 0xcc88,bytes(g.hero_names)[:720 if demo else 800])
            trace.expect(0x17da if demo else 0x20de,bytes(g.players))
            trace.expect(upkeep,bytes(g.prod.upkeep));trace.expect(0x17ca if demo else 0x20ce,bytes(g.income))
            for num,coord in enumerate(("x","y","left","right","top","bottom")):
                trace.expect(view[num],words([getattr(g.view,coord)]))
            if not demo:
                trace.expect(0xb32e,bytes(g.used_names));trace.expect(0xae24,words([g.suffix]))
        trace.execute(dosbox,research,edition)
        comparisons+=len(trace.checks)
    if not {("placement",False),("placement",True),("choice",False),("choice",True)}<=coverage:raise AssertionError(coverage)
    print(f"{edition}: 376 primary cases, 24 human and 24 computer turn starts included; {comparisons} comparisons")

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("library",type=Path)
    parser.add_argument("--dosbox",type=Path,required=True);parser.add_argument("--research",type=Path,required=True)
    a=parser.parse_args();lib=ct.CDLL(str(a.library.resolve()))
    common=(ct.c_int,P(SavedGame),P(Rules))
    for name,params,ret in (
        ("refresh_side_movement",(ct.c_int,P(SavedGame)),I),("suggest_hero_name",(*common,ct.c_void_p,P(U)),None),("create_named_hero",(*common,P(Offer),ct.c_char_p,P(HeroAI),P(U)),None),
        ("offer_hero",(*common,P(Offer),P(HeroAI),P(U)),I),("begin_first_turn",(*common,P(Offer),I,P(U)),ct.c_int),
        ("handle_hero_input",(*common,P(Offer),ct.c_int,ct.c_char_p,P(U)),ct.c_int)):
        fn=getattr(lib,"w1_"+name);fn.argtypes=params;fn.restype=ret
    for edition in LAYOUT:compare(lib,edition,a.research.resolve(),a.dosbox.resolve())
if __name__=="__main__":main()
