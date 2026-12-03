"""Run the original selected-stack attack from preparation through city capture or defeat."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import AP, Army, I, Selection, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Combatant, LAYOUT as GAME, Report, Trace, words
from compare_inventory import LAYOUT as INVENTORY
from compare_ai_movement import Movement,PathMap,LAYOUT as MOVEMENT
from compare_strategy import Strategy
from compare_gameplay import City as CityPoint
from compare_production import LAYOUT as PRODUCTION
from compare_saves import SavedGame, FIELDS

PI = ct.POINTER(I)
class Rules(ct.Structure):
    _fields_ = [(k,PI) for k in ("terrain","movement","hero","defense","unit","side","links")]
class State(ct.Structure):
    _fields_ = [("edition",ct.c_int),("game",ct.POINTER(SavedGame)),("selection",ct.POINTER(Selection)),
                ("rules",ct.POINTER(Rules)),("priorities",PI),("message",ct.c_void_p),("display",ct.c_void_p),("hero",AP),("present_combat",ct.c_void_p)]
class Field(ct.Structure):
    _fields_ = [("attackers",AP*8),("defenders",AP*32),("attack",Combatant*8),("defend",Combatant*32),
                ("na",I),("nd",I),("side",I),("enemy",I),("city",I),("n",I),
                ("x",I*4),("y",I*4),("tiles",ct.c_uint16*4),("report",Report)]

LAYOUT={
    "retail-2.10":((0x13cd,0xc),(0x1289,0x119e),0x9344,0x933e,0x9340,0x9342,
                    0x4376,0x3934,0x3dce,0xd1c2,0xb2b6,0x3f8a,0xa13a,0xad5e),
    "demo-1.02":((0,0xea30),(0,0xe79b),0x880e,0x8808,0x880a,0x880c,
                  0x3842,0x2fc6,0x32ae,0x17a6,0xa546,0x3456,0,0x9ffc)
}

def compare(lib,edition,dosbox,research):
    demo=int(edition=="demo-1.02")
    prep,assault,unit_seg,side_seg,hero_seg,def_seg,movement_ds,classes,corners,observe,hero_ptr,link_ds,priorities_ds,count_ds=LAYOUT[edition]
    tileseg,armyseg,highest,player_ds,upkeep_ds,group_ds,moves_ds,leader_ds,slots_ds,_=VERSIONS[edition][4:]
    trace = Trace()
    trace.capture("segment",armyseg,2)
    trace.capture("unit",0x2a,384,unit_seg)
    trace.capture("side",0x1aa,384,side_seg)
    trace.capture("hero",0x16,20,hero_seg)
    trace.capture("defense",0,22,def_seg)
    trace.capture("movement",movement_ds,32)
    trace.capture("corners",corners,16)
    trace.execute(dosbox,research,edition)
    basis=trace.captures
    segment=int.from_bytes(basis["segment"],"little")
    values=lambda k:(I*(len(basis[k])//2)).from_buffer_copy(basis[k])
    terrain=(I*128)(*([7]*128))
    for i in range(2,10): terrain[i]=9
    terrain[10]=6; terrain[11]=2; terrain[12]=11
    for i in range(90,122): terrain[i]=10
    links=(I*(80*6))(*([-1]*480))
    for i in range(6): links[6*11+i]=i+1
    rules=Rules(terrain,values("movement"),values("hero"),values("defense"),values("unit"),values("side"),links)
    rng=random.Random(2991)
    ix,iy=45,54
    trace=Trace()
    outcome=set()
    integrated=set()
    neutral_wins=set()
    for k in range(264):
        neutral = k >= 240
        side=k%8; enemy=(side+1)%8
        game,selection=SavedGame(),Selection()
        pool=(Army*46)()
        tiles=(ct.c_uint16*(109*156))()
        priorities=(I*80)(*([v%3 for v in range(80)]))
        world=game.prod
        world.player=side;world.tiles=tiles;world.pool=pool;world.high=len(pool)
        corners_xy=struct.unpack("<8h",basis["corners"])
        world.tx[:],world.ty[:]=corners_xy[:4],corners_xy[4:]
        for i,city in enumerate(world.cities):
            city.x,city.y=5+(i%10)*6,4+(i//10)*6
            city.owner=(enemy,side,15)[i%3]
            city.income,city.defense,city.unused82=31,4,side if k%4 else 15
            city.remaining,city.type=7,4
        castle=world.cities[11]
        castle.x,castle.y,castle.owner=ix,iy,enemy
        castle.vector,castle.vx,castle.vy=1,4,9
        world.cities[32].vector,world.cities[32].vx,world.cities[32].vy=1,ix,iy
        if neutral:
            enemy=15
            castle.owner=15
            castle.defense=0 if k%2 else 10
        is_city=neutral or (k%5)<2
        kind=(0,0,2,11,12)[k%5]
        for j in range(4):
            xx,yy=ix+world.tx[j],iy+world.ty[j]
            tiles[yy*109+xx]=((90 if neutral else 90+enemy*4+j) if is_city else kind) | (enemy<<7) | 0x0800
        x,y=ix,iy
        atk=1 if k%3==0 else 2+k%7
        defenders=(0,1,3,4,8,16,32)[k%7] if is_city else k%9
        if neutral: defenders,atk=0,1
        selection.group = atk>1
        for i,unit in enumerate(pool):
            unit.x,unit.y,unit.owner,unit.type=84+i%4,86+i%4,side,1
            unit.hp,unit.strength,unit.moves,unit.serial=rng.randint(0,2),rng.randrange(2,8),8,i%39
            unit.upkeep=1+i%4
            if i < atk:
                unit.x,unit.y,unit.type=ix-1,iy,(15,5,8,9,10,12,13,14)[(i+k)%8]
                selection.slot[i]=ct.pointer(unit)
            elif i<atk+defenders:
                idx=(i-atk)//8 if is_city else 0
                unit.x,unit.y,unit.owner=ix+world.tx[idx],iy+world.ty[idx],enemy
                unit.type=(5,15,8,9,12,6,13,14)[(i+k)%8]
            if k%3==1: unit.strength=8 if i<atk else 2
            if k%3==2: unit.strength=2 if i<atk else 8
        for i in range(atk):
            pool[i].destination_x, pool[i].destination_y = 11, 8
            if k>=120: pool[i].x -= k%3
        selection.leader=ct.pointer(pool[0]); selection.moves=game.moves=14
        game.turn = 1 if k%4 else 23

        game.group_count=atk
        game.intense=k%2
        for i in range(8):
            game.income[i],game.city_counts[i],world.upkeep[i]=rng.randrange(40,300),2+i,80
            game.difficulty[i]=3 if k%2 else 1
            capital=(ix,iy) if k%2==0 else (ix+4,iy+9)
            struct.pack_into("<5h",game.players,i*20,i,231+3*i,0,*capital)
        for i,item in enumerate(game.inv.items):
            item.effect,item.value,item.location,item.carrier=1+i%2,1,3,i%len(pool)
        game.inv.active[:]=[1]*40;game.inv.count=20
        war=State(demo,ct.pointer(game),ct.pointer(selection),ct.pointer(rules),priorities)
        seed=ct.c_uint32(rng.getrandbits(32))
        trace.group=f"attack {k} side={side}, city={is_city}, armies={atk} v {defenders}"
        trace.write(0,bytes(pool),armyseg);trace.write(0x42,bytes(tiles),tileseg)
        trace.write(GAME[edition]["cities"],bytes(world.cities))
        # Only the genuine 126 class words fit before the tower coordinate table.
        trace.write(classes,bytes(terrain)[:244])
        trace.write(highest,words([len(pool)]));trace.write(player_ds,words([side]))
        trace.write(group_ds,words([selection.group]));trace.write(moves_ds,words([selection.moves]))
        trace.write(count_ds,words([atk]));trace.write(leader_ds,words([0,segment]))
        trace.write(slots_ds,b"".join(words([24*i,segment]) if i<atk else bytes(4) for i in range(8)))
        trace.write(hero_ptr,bytes(4))
        if k==240:
            # Neutral victory always redraws the minimap through uninitialized video-driver
            # pointers in this gameplay-only process. Suppress only that graphics entry.
            # The 240 earlier scenarios ran the original preparations, fights and orders untouched.
            draw = (0,0x5c1c) if demo else (0x6c7,0x150)
            trace.command(1,*draw,4,b"\xb8\x01\x00\xcb")
        trace.write(observe,words([0]))
        trace.write(0xa8f6 if demo else 0xb6d4,words([game.turn]))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        trace.write(INVENTORY[edition][7],bytes(game.inv.active))
        trace.write(INVENTORY[edition][8],words([game.inv.count]))
        trace.write(INVENTORY[edition][4],bytes(2))
        for field,rs,ds in FIELDS:
            if field not in ("prod.upkeep","income","city_counts","players","inv.items","dip.human","dip.hostility","intense","difficulty"):continue
            v=game
            for n in field.split("."):v=getattr(v,n)
            if field=="intense":v=I(v)
            address=ds if demo else rs
            if address is not None: trace.write(address,bytes(v))
        if not demo:
            trace.write(link_ds,bytes(links));trace.write(priorities_ds,bytes(priorities))
        b=Field()
        b.city=-1
        lib.w1_prepare_battle(ct.byref(war),x,y,ct.byref(b))
        trace.invoke(prep,(x,y,0,segment),1)
        far=GAME[edition]["es_words"]
        def army_offsets(ptrs,n):
            return [ct.addressof(ptrs[j].contents)-ct.addressof(pool) for j in range(n)]
        for members,units,n,sideidx in [(b.attack,b.attackers,b.na,0),(b.defend,b.defenders,b.nd,1)]:
            trace.expect(0x851a if sideidx else 0xbc1e,words([n]),far+(6 if sideidx else 4))
            trace.expect(0x8530 if sideidx else 0xbc62,words([members[j].strength for j in range(n)]),far+(8 if sideidx else 10))
            trace.expect(0xbb80 if sideidx else 0,words([members[j].hp for j in range(n)]),far+(18 if sideidx else 12))
            if n: trace.expect_pool_pointers(GAME[edition]["defenders" if sideidx else "attackers"],armyseg,army_offsets(units,n))
        if k < 120:
            lib.w1_attack_ai_target(ct.byref(war),ct.byref(b),ct.byref(seed),x,y)
            trace.invoke(assault,(x,y),1)
        else:
            _,_,_,_,_,costs,unitcost,_,_,nextxy,_=MOVEMENT[edition]
            move_costs=(I*12)(*([2]*12))
            trace.write(costs,bytes(move_costs))
            trace.write(unitcost+24*pool[0].type,bytes(move_costs))
            trace.write(nextxy,bytes(4))
            move=Movement(ct.pointer(selection),pool,ct.pointer(game.inv),tiles,terrain,move_costs,
                          len(pool),side,atk,0,0,0)
            path=PathMap(demo,tiles,terrain,move_costs,ct.pointer(seed),side,k%2,0)
            cities=(CityPoint*80)(*[CityPoint(c.x,c.y,c.owner) for c in world.cities])
            levels=(ct.c_int8*80)(*[c.defense for c in world.cities])
            strat=Strategy(cities,levels,pool,len(pool),rules.movement,rules.defense,rules.hero,ct.pointer(game.inv))
            answer=lib.w1_execute_ai_city_order(ct.byref(war),ct.byref(move),ct.byref(path),
                                                 ct.byref(strat),ct.byref(b),ct.byref(seed))
            trace.invoke((0xfb6,0xbfc2) if demo else (0x2257,0x4c6),(k%2,),answer)
            trace.expect(nextxy,words([move.next_x,move.next_y]))
            integrated.add((is_city,bool(selection.leader),castle.owner==side))
            if neutral: neutral_wins.add(castle.owner==side)

        trace.expect(EDITIONS[edition][-1],bytes(seed))
        trace.expect(0,bytes(pool),armyseg);trace.expect(0x42,bytes(tiles),tileseg)
        trace.expect(GAME[edition]["cities"],bytes(world.cities))
        trace.expect(count_ds,words([game.group_count]));trace.expect(moves_ds,words([selection.moves]))
        for field,rs,ds in FIELDS:
            if field not in ("prod.upkeep","income","city_counts","players","inv.items","dip.hostility"):continue
            v=game
            for n in field.split("."):v=getattr(v,n)
            trace.expect(ds if demo else rs,bytes(v))
        trace.expect(INVENTORY[edition][7],bytes(game.inv.active))
        trace.expect(INVENTORY[edition][8],words([game.inv.count]))
        if not demo:trace.expect(priorities_ds,bytes(priorities))
        offsets=army_offsets(selection.slot,game.group_count)+[None]*(8-game.group_count)
        trace.expect_pool_pointers(slots_ds,armyseg,offsets)
        outcome.add((is_city,bool(selection.leader),bool(defenders)))
    if not demo:
        decisions=set()
        for k in range(36):
            game=SavedGame()
            troops=(Army*15)()
            sel=Selection()
            world=game.prod
            world.pool,world.high,world.player=troops,len(troops),0
            for i,c in enumerate(world.cities):
                c.x,c.y,c.owner,c.defense=100,140,15,1
            for i,(cx,cy,owner) in enumerate(((10,10,0),(30,10,7),(40,10,7),(48,10,6))):
                c=world.cities[i]; c.x,c.y,c.owner,c.defense,c.unused82=cx,cy,owner,7,15
            game.turn = 1 if k%6==0 else 22
            game.dip.target[0] = 7
            struct.pack_into("<5h",game.players,0,0,80,0,10,10)
            for i,t in enumerate(troops):
                t.x,t.y,t.owner,t.type,t.strength = 30+i%2,10+i%2,7,1,6
                t.destination_x,t.destination_y=1,-1
            troops[0].x,troops[0].y,troops[0].owner,troops[0].strength=10,10,0,3
            sel.leader=sel.slot[0]=ct.pointer(troops[0])
            alternatives=(I*(80*6))(*([-1]*480))
            if k%3: alternatives[6]=3
            if k%2: alternatives[7]=4
            if k%5==0:world.cities[1].end[2]=1
            rules.links=alternatives
            cities=(CityPoint*80)(*[CityPoint(c.x,c.y,c.owner) for c in world.cities])
            levels=(ct.c_int8*80)(*[c.defense for c in world.cities])
            strat=Strategy(cities,levels,troops,len(troops),rules.movement,rules.defense,rules.hero,ct.pointer(game.inv))
            war=State(demo,ct.pointer(game),ct.pointer(sel),ct.pointer(rules),None)
            trace.group=f"late turn attack assessment {k}"
            trace.write(0,bytes(troops),armyseg);trace.write(highest,words([len(troops)]))
            trace.write(GAME[edition]["cities"],bytes(world.cities));trace.write(link_ds,bytes(alternatives))
            trace.write(0x20de,bytes(game.players));trace.write(0xcc74,bytes(game.dip.target))
            trace.write(player_ds,words([0]));trace.write(0xb6d4,words([game.turn]))
            trace.write(leader_ds,words([0,segment]));trace.write(slots_ds,words([0,segment])+bytes(28))
            answer=lib.w1_reconsider_city_assault(ct.byref(war),ct.byref(strat))
            decisions.add(answer)
            trace.invoke((0x19b2,0x1566),(),answer)
            trace.expect(0,bytes(troops),armyseg)
        if decisions!={0,1}: raise ValueError("Missing assault redirection or continuation")
    trace.execute(dosbox,research,edition)
    if not all((city,won,True) in outcome for city in (False,True) for won in (False,True)):
        raise ValueError(f"Missing win/defeat on field/city {outcome}")
    if (True,True,True) not in integrated or (True,False,False) not in integrated:
        raise ValueError(f"Upper order must cover city capture and defeat: {integrated}")
    if neutral_wins!={False,True}: raise ValueError("Missing neutral victory/defeat")
    print(f"{edition}: 264 preparations, 120 attacks and 144 upper AI city orders "
          f"(24 neutral orders with minimap redraw suppressed); {len(trace.checks)} comparisons")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path);parser.add_argument("--research",type=Path,required=True)
    parser.add_argument("--dosbox",type=Path,required=True);args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    lib.w1_reconsider_city_assault.argtypes=[ct.POINTER(State),ct.POINTER(Strategy)]
    lib.w1_prepare_battle.argtypes=[ct.POINTER(State),I,I,ct.POINTER(Field)]
    lib.w1_execute_ai_city_order.argtypes=[ct.POINTER(State),ct.POINTER(Movement),ct.POINTER(PathMap),
                                          ct.POINTER(Strategy),ct.POINTER(Field),ct.POINTER(ct.c_uint32)]
    lib.w1_attack_ai_target.argtypes=[ct.POINTER(State),ct.POINTER(Field),ct.POINTER(ct.c_uint32),I,I]
    for edition in LAYOUT:compare(lib,edition,args.dosbox.resolve(),args.research.resolve())
if __name__=="__main__": main()
