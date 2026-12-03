"""Compare hero site rewards, recruited allies, city targeting and complete item/site orders with DOS."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import Army, AP, I, Selection, VERSIONS
from compare_ai_movement import Movement, PathMap, LAYOUT as MOVE
from compare_battlefield import State, Rules, Field, LAYOUT as BATTLE
from compare_demo_hero import HeroAI, Links
from compare_dos import EDITIONS
from compare_gameplay import City, Trace, words, LAYOUT as GAME
from compare_inventory import Site, LAYOUT as OBJECTS
from compare_production import Production
from compare_saves import SavedGame, FIELDS
from compare_strategy import Strategy, PI

U = ct.c_uint32
P = ct.POINTER
class Search(ct.Structure):
    _fields_ = [("ai",P(HeroAI)),("difficulty",PI),("models",AP),("hero",AP),("initial_city",I)]

# Relocatable code addresses, and DS-relative game data.
ENTRIES = {
    "retail-2.10": ((0x207e,0x7d6),(0x207e,0x1320),(0xd88,0x1803),(0x17ed,0x144c),(0x2257,0x4c6),
                    0x939e,0x2442,0x4400),
    "demo-1.02": ((0xfb6,0xa585),(0xfb6,0xb0ba),(0,0xc8a4),(0xfb6,0x3a40),(0xfb6,0xbfc2),
                  0x8864,0x1b3e,0x388e),
}

def replay(lib, edition, research, dosbox):
    demo = int(edition == "demo-1.02")
    guard,spawn,visit,choose,order,model_seg,guard_ds,restricted_ds=ENTRIES[edition]
    tile_seg,army_seg,high_ds,side_ds,upkeep_ds,group_ds,moves_ds,leader_ds,slots_ds,_=VERSIONS[edition][4:]
    _,_,_,_,class_ds,cost_ds,unit_cost_ds,hero_ds,selected_ds,next_ds,display_ds=MOVE[edition]
    _,_,_,_,hero_seg,def_seg,movement_ds,_,_,_,_,links_ds,_,_=BATTLE[edition]
    _,_,item_ds,site_ds,obj_count_ds,_,_,active_ds,hero_count_ds,_,_=OBJECTS[edition]
    trace=Trace()
    trace.capture("segment",army_seg,2)
    trace.capture("templates",0,24*7,model_seg)
    trace.capture("movement",movement_ds,32)
    trace.capture("hero",0x16,20,hero_seg)
    trace.capture("defense",0,22,def_seg)
    trace.execute(dosbox,research,edition)
    segment=struct.unpack("<H",trace.captures["segment"])[0]
    models=(Army*7).from_buffer_copy(trace.captures["templates"])
    movement=(I*16).from_buffer_copy(trace.captures["movement"])
    defense=(I*11).from_buffer_copy(trace.captures["defense"])
    hero_bonus=(I*10).from_buffer_copy(trace.captures["hero"])
    rng=random.Random(171997)
    total=0
    coverage=set()
    # Each scenario starts with a new pool, selection, map, site, and item state.
    for action,ncases in (("guardian",64),("place",48),("city",96),("site",120),("ally_orders",8),("order",80)):
        trace=Trace()
        for k in range(ncases):
            mode=k%12
            kind=8 if action=="ally_orders" else k%9
            side=k%8
            ix,iy=(8,14) if k%13==0 else (43,59)
            if action=="ally_orders":ix,iy=43,59
            if action=="place" and mode==8:ix,iy=0,59
            g,s=SavedGame(),Selection()
            pool=(Army*2000)()
            tiles=(ct.c_uint16*(109*156))()
            terrain=(I*128)(*([7]*128))
            terrain[20]=10
            costs=(I*12)(*([2]*12))
            links=(Links*80)()
            orders=(I*80)(*([-1]*80))
            restricted=(I*7)(*range(2,9))
            guardians=(I*12)(*[4+j%5 for j in range(12)])
            g.prod.pool,g.prod.tiles,g.prod.player,g.prod.high=pool,tiles,side,12
            for i,unit in enumerate(pool[:20]):
                unit.x,unit.y,unit.owner,unit.type=-1,-1,-1,-1
                unit.hp,unit.reserved13,unit.reserved14=1,0x5b,0x121
                unit.destination_x,unit.destination_y=-1,-1
                if i<12:
                    unit.x,unit.y,unit.owner,unit.type=ix+2+i%3,iy+3+i%4,side,1+i%11
                    unit.strength,unit.moves,unit.upkeep,unit.serial=4,12,1,2+i
            hero=pool[2]
            hero.x,hero.y,hero.type,hero.serial,hero.strength=ix,iy,15,12,(1,2,5,8,9)[k%5]
            hero.destination_x,hero.destination_y=100,80
            for i in range(3,3+(k%7)):
                pool[i].x,pool[i].y=ix,iy
            if k%4==1: pool[3].owner=(side+1)%8
            if action == "city" and k % 4 == 2:
                # Mode two scans in reverse. Exercise both sides of the threat
                # threshold and a lone enemy at either end of the army pool.
                variant = (k // 4) % 5
                if variant:
                    enemy = pool[0 if variant <= 2 else 11]
                    enemy.owner = (side + 1) % 8
                    enemy.x, enemy.y = ix + (11 if variant % 2 else 12), iy
            g.inv.active[:]=[1]*40
            g.inv.count=4
            g.prod.upkeep[:]=[63+i for i in range(8)]
            g.dip.human[:]=[i%2 for i in range(8)]
            g.dip.target[:]=[(i+2)%8 for i in range(8)]
            g.surrender=int(action=="city" and k%2)
            for i in range(8):struct.pack_into("<h",g.players,i*20+2,600+30*i)
            for i,it in enumerate(g.inv.items):
                it.x,it.y,it.location,it.carrier=12+i,13+i,3 if i%4==0 else 1,2 if i%3==0 else 6
                it.value,it.effect=1 if k%3 else -2,1 if i%2==0 else 2
            for i,site in enumerate(g.inv.sites):
                site.x,site.y,site.type=3+i%10,91+i//10,3
            index=(1,7,12)[k%3]
            site=g.inv.sites[index]
            site.x,site.y,site.type=ix,iy,kind
            site.reserved[0]=k%14
            site.reserved[1]=5+k%5
            if k%4==0:guardians[site.reserved[1]]=35
            if k%4==1:guardians[site.reserved[1]]=-15
            s.leader=ct.pointer(hero)
            s.slot[0]=s.leader
            s.slot[3]=ct.pointer(pool[3])
            s.moves=g.moves=16
            s.group=1;g.group_count=2
            tiles[iy*109+ix]=0x0800|(side<<7)
            cities=(City*80)()
            levels=(ct.c_int8*80)()
            for i,c in enumerate(g.prod.cities):
                c.x,c.y=5+i%12*7,5+i//12*13
                c.owner=(side if i%3==0 else 15 if i%3==1 else (side+2)%8) if action=="city" else side
                if i==15 and action!="city":c.owner=15
                c.defense=levels[i]=i%10
                cities[i]=City(c.x,c.y,c.owner)
                # Recruits have one eligible city, so the first ally's uninitialized DOS previous-city word cannot alter the winner.
                if action=="city" or i==15:
                    tiles[c.y*109+c.x]=20 if action!="city" or k%7 else 0
                links[i][:]=[1+(i+j)%80 if action=="city" and j%2 else -1 for j in range(6)]
            if action=="ally_orders":
                # Equal unguarded cities; the seeded previous city's link breaks the tie.
                for ordinal in (18,19):
                    c=g.prod.cities[ordinal]
                    c.x,c.y,c.owner=ix+6,iy,15
                    c.defense=levels[ordinal]=0
                    cities[ordinal]=City(c.x,c.y,c.owner)
                    tiles[c.y*109+c.x]=20
                g.prod.cities[15].owner=cities[15].owner=side
                links[5][0]=19+(k%2)
                links[18][0]=19
                links[19][0]=20
            strategy=Strategy(cities,levels,pool,g.prod.high,movement,defense,hero_bonus,ct.pointer(g.inv))
            ai=HeroAI(ct.pointer(strategy),None,tiles,terrain,g.dip.human,g.dip.target,links,orders,restricted,side,0,g.surrender,-1)
            rules=Rules(terrain,movement,hero_bonus,defense,None,None,None)
            war=State(demo,ct.pointer(g),ct.pointer(s),ct.pointer(rules),None)
            search=Search(ct.pointer(ai),guardians,models,ct.pointer(hero),-1)
            if action=="ally_orders":search.initial_city=5
            if action=="site" and k>=90:
                if mode==0: search.hero=AP()
                if mode==1: s.leader=AP()
                if mode==2: site.x+=1
                if mode==3: tiles[iy*109+ix]|=0x8000
            if action=="place" and mode in (8,10):
                # Hostile ownership and a full stack force the random retry.
                for j in range(3,11):pool[j].x,pool[j].y=ix,iy
                tiles[iy*109+ix]=0x0800|(((side+1)%8)<<7)
            pool_bytes = 24 * 20
            if action=="place" and mode==11:
                # No tile within ten diagonal steps accepts a unit. Every rejected attempt
                # still consumes both positional dice, including the tenth.
                ix,iy=43,59
                for j in range(21*21):
                    xx,yy=ix-10+j%21,iy-10+j//21
                    unit=pool[12+j]
                    unit.x,unit.y,unit.type,unit.owner=xx,yy,3,(side+1)%8
                    tiles[yy*109+xx]=0x0800|(((side+1)%8)<<7)
                g.prod.high=12+21*21
                pool_bytes=24*(g.prod.high+2)
            if action=="order":
                is_item=k%2>0
                item=g.inv.items[k%14]
                tx,ty=(ix+int(k%5),iy)
                if is_item:item.x,item.y,item.location=tx,ty,1
                else:site.x,site.y=tx,ty
                if mode in (9,10):
                    # An enemy-owned city interrupts the order. For item orders the original
                    # checks city[item ordinal] (ours); for a site it searches the current tile.
                    tiles[ty*109+tx]=20|(((side+1)%8)<<7)
                hero.destination_x=200+k%14 if is_item else 100+index
                pool[3].x,pool[3].y=ix,iy
                pool[3].owner=side;pool[3].destination_x=hero.destination_x
                if mode==7:s.moves=g.moves=2
            seed=U(rng.getrandbits(32))
            if action=="place" and mode==8:seed.value=1
            trace.group=f"{action} case {k} type {kind} side {side}"
            trace.write(0,bytes(pool)[:pool_bytes],army_seg)
            trace.write(high_ds,words([g.prod.high]));trace.write(side_ds,words([side]))
            trace.write(0x42,bytes(tiles),tile_seg)
            trace.write(hero_ds,words([48,segment]) if search.hero else bytes(4))
            trace.write(leader_ds,words([48,segment]) if s.leader else bytes(4))
            trace.write(slots_ds,words([48,segment])+bytes(8)+words([72,segment])+bytes(16))
            trace.write(group_ds,words([s.group]));trace.write(moves_ds,words([s.moves]))
            trace.write(selected_ds,words([g.group_count]));trace.write(next_ds,bytes(4))
            trace.write(display_ds,words([0]));trace.write(guard_ds,bytes(guardians))
            trace.write(GAME[edition]["cities"],bytes(g.prod.cities))
            trace.write(links_ds,bytes(links));trace.write(restricted_ds,bytes(restricted))
            trace.write(class_ds,bytes(terrain)[:42]);trace.write(cost_ds,bytes(costs))
            trace.write(unit_cost_ds+24*15,bytes(costs));trace.write(obj_count_ds,bytes(2))
            for name,ret,dem in FIELDS:
                if name not in ("inv.sites","inv.items","inv.active","prod.upkeep","players","seer","oracle","surrender","dip.human","dip.target"):continue
                obj=g
                for part in name.split("."):obj=getattr(obj,part)
                trace.write(dem if demo else ret,words([obj]) if isinstance(obj,int) else bytes(obj))
            trace.write(hero_count_ds,words([g.inv.count]))
            trace.write(EDITIONS[edition][-1],bytes(seed))
            if action=="guardian":
                answer=lib.w1_guardian_kills_hero(ct.byref(war),ct.byref(search),ct.byref(site),ct.byref(seed))
                trace.invoke(guard,(site_ds+index*28,),answer)
                coverage.add(("guardian",answer))
            elif action=="place":
                ally=lib.w1_place_site_ally(ct.byref(g.prod),models,k%5,ix,iy,ct.byref(seed))
                trace.command(6,*spawn,6,words([k%5,ix,iy]))
                trace.checks.append((trace.group+" returned army",words([ct.addressof(ally.contents)-ct.addressof(pool) if ally else 0,int(bool(ally))])))
                if not ally:coverage.add(("blocked",))
                if ally and ally.contents.x<0:coverage.add(("wrapped_row",))
                if ally:coverage.add(("scatter",(ally.contents.x,ally.contents.y)!=(ix,iy)))
            elif action=="city":
                result=I((-1,0,45,83)[k%4]);trace.write(0x1480,bytes(result))
                fly=k//3%2;query=k%4
                answer=lib.w1_select_ai_city(demo,ct.byref(ai),side,query,fly,ix,iy,ct.byref(result))
                trace.invoke(choose,(side,query,fly,ix,iy,0x1480),answer)
                trace.expect(0x1480,bytes(result))
                coverage.add(("city",answer))
            elif action in ("site","ally_orders"):
                answer=lib.w1_search_ai_site(ct.byref(war),ct.byref(search),ct.byref(seed))
                entry=visit
                if action=="ally_orders":
                    # Seed the caller-owned stack word before tail-jumping into the intact
                    # original routine. The wrapper occupies an unused adjacent entry in this
                    # short-lived test process. No search, placement or selector code is changed.
                    entry=(visit[0],0xcd01 if demo else 0x1c60)
                    prefix=b"\x55\x89\xe5\xc7\x46\xe8"+words([search.initial_city])+b"\x5d\xe9"
                    wrapper=prefix+words([visit[1]-(entry[1]+len(prefix)+2)])
                    trace.command(1,*entry,len(wrapper),wrapper)
                    ally_orders={int(a.destination_x) for a in pool[12:g.prod.high]}
                    if ally_orders!={18+k%2}:raise AssertionError((k,ally_orders))
                trace.invoke(entry,(),answer)
                coverage.add(("visited",kind,answer))
            else:
                move=Movement(ct.pointer(s),pool,ct.pointer(g.inv),tiles,terrain,costs,g.prod.high,side,2,1,0,0)
                path=PathMap(demo,tiles,terrain,costs,ct.pointer(seed),side,0,0)
                field=Field()
                answer=lib.w1_execute_ai_order(ct.byref(war),ct.byref(move),ct.byref(path),ct.byref(strategy),ct.byref(field),ct.byref(search),ct.byref(seed))
                trace.invoke(order,(0,),answer)
                trace.expect(next_ds,words([move.next_x,move.next_y]))
                trace.expect(moves_ds,words([s.moves]))
            trace.expect(EDITIONS[edition][-1],bytes(seed))
            trace.expect(0,bytes(pool)[:pool_bytes],army_seg)
            trace.expect(0x42,bytes(tiles),tile_seg)
            trace.expect(high_ds,words([g.prod.high]))
            trace.expect(upkeep_ds,bytes(g.prod.upkeep))
            trace.expect(site_ds,bytes(g.inv.sites))
            trace.expect(item_ds,bytes(g.inv.items))
            trace.expect(active_ds,bytes(g.inv.active));trace.expect(hero_count_ds,words([g.inv.count]))
            trace.expect(0x1b72 if demo else 0x2478,words([g.seer,g.oracle]))
            trace.expect(0x17da if demo else 0x20de,bytes(g.players))
        trace.execute(dosbox,research,edition)
        total+=len(trace.checks)
    required={("blocked",),("wrapped_row",)}|{("guardian",i) for i in range(2)}|{("scatter",i) for i in range(2)}|{("city",i) for i in range(2)}|{("visited",i,1) for i in range(9)}
    if not required<=coverage:raise AssertionError(f"Missing outcomes {required-coverage}")
    print(f"{edition}: 416 DOS calls including 80 upper orders; {total} return and state comparisons")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("library",type=Path);p.add_argument("--research",type=Path,required=True);p.add_argument("--dosbox",type=Path,required=True)
    a=p.parse_args()
    lib=ct.CDLL(str(a.library.resolve()))
    for name,args,ret in (
        ("guardian_kills_hero",(P(State),P(Search),P(Site),P(U)),I),
        ("place_site_ally",(P(Production),AP,I,I,I,P(U)),AP),
        ("select_ai_city",(ct.c_int,P(HeroAI),I,I,ct.c_int,I,I,P(I)),I),
        ("search_ai_site",(P(State),P(Search),P(U)),I),
        ("execute_ai_order",(P(State),P(Movement),P(PathMap),P(Strategy),P(Field),P(Search),P(U)),I)):
        fn=getattr(lib,"w1_"+name);fn.argtypes=args;fn.restype=ret
    for edition in ENTRIES:replay(lib,edition,a.research.resolve(),a.dosbox.resolve())
if __name__=="__main__":main()
