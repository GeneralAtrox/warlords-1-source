"""Replay city scoring, hero orders and the caller that plans the demo hero's turn."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import Army, AP, I
from compare_dos import EDITIONS
from compare_exploration import Ruin, Preferences
from compare_gameplay import City, Trace, words
from compare_inventory import World
from compare_strategy import Strategy, Targets, PI

Links = I * 6
class HeroAI(ct.Structure):
    _fields_ = [("map", ct.POINTER(Strategy)), ("exploration", ct.POINTER(Targets)),
                ("tiles", ct.POINTER(ct.c_uint16)), ("terrain", PI), ("human", PI), ("war", PI),
                ("links", ct.POINTER(Links)), ("orders", PI), ("restricted", PI),
                ("player", I), ("difficulty", I), ("avoid", I), ("outside", I)]

BytePointer = ct.POINTER(ct.c_uint8)
class OrderMemory(ct.Structure):
    _fields_ = [("data", BytePointer), ("map", BytePointer), ("army_capacity", ct.c_uint16)]

def compare_original_item_orders(lib, root, dosbox):
    edition = "demo-1.02"
    image = (root / edition / EDITIONS[edition][0]).read_bytes()
    trace, world, strategy, ai = Trace(), World(), Strategy(), HeroAI()
    strategy.inventory = ct.pointer(world)
    ai.map = ct.pointer(strategy)
    tiles = (ct.c_uint16 * (109 * 156))()
    ai.tiles = tiles
    units = (Army * 2000)()
    strategy.armies = units
    strategy.count = 1
    memory = OrderMemory(army_capacity=len(units))
    army_segment, map_segment = (struct.unpack_from("<H", image, 0x410f0 + ptr)[0] for ptr in (0x87c6, 0x87c8))
    army_start = 16 * (army_segment - map_segment)
    # The stock packed demo and the initialized original CRT both exposed
    # 214e:4c6c in the reference DOSBox launch. LOADFIX -32 produced 299a:4c6c.
    trace.expect(0x7ec0, words([0x4c6c, 0x214e]))
    for item in range(14):
        order = 200 + item
        world.items[item].location = 1
        trace.write(0x187a, bytes(world.items))
        trace.write(20, words([order]), 0x87c6)
        # Leave the original coordinate table untouched. Toggle only the tile
        # reached after its 16-bit byte offset wraps in the map segment.
        x, y = struct.unpack_from("<2H", image, 0x410f0 + 0x7398 + 28 * (order - 100))
        if item == 2: y = 0x214e
        index = (x + y * 109) % 32768
        for explored in (1, 0):
            value = explored << 15
            offset = (0x42 + 2 * index) & 65535
            if index < len(tiles):
                tiles[index] = value
                trace.write(offset, words([value]), 0x87c8)
            else:
                byte = offset - army_start
                assert 0 <= byte <= ct.sizeof(units) - 2
                ct.c_uint16.from_buffer(units, byte).value = value
                trace.write(byte, words([value]), 0x87c6)
                assert lib.w1_demo_order_expired(ct.byref(ai), None, order) == -1
            result = lib.w1_demo_order_expired(ct.byref(ai), ct.byref(memory), order)
            assert result == explored, (order, index, result)
            trace.invoke((0, 0xc7ba), [0], result)
    # Replay the alternative loader value through the original call. The
    # native lookup can use the supplied coordinates and its own live tiles.
    data = (ct.c_uint8 * 65536)()
    x, y = 0x4c6c, 0x299a
    struct.pack_into("<HH", data, 0x7ec0, x, y)
    memory.data = data
    trace.write(0x7ec0, words([x, y]))
    trace.write(20, words([202]), 0x87c6)
    index = (x + 109*y) % 32768
    for explored in (1, 0):
        tiles[index] = explored << 15
        trace.write(0x42 + 2*index, words([tiles[index]]), 0x87c8)
        result = lib.w1_demo_order_expired(ct.byref(ai), ct.byref(memory), 202)
        assert result == explored
        trace.invoke((0, 0xc7ba), [0], result)
    trace.execute(dosbox, root, edition)
    print("All fourteen item orders matched both bit states, including a second load layout for item 2.")


def compare(lib, root, dosbox):
    trace, rng = Trace(), random.Random(19082)
    edition = "demo-1.02"
    rng_addr = EDITIONS[edition][-1]
    bonuses = (I * 11)(0,0,1,1,1,1,1,2,2,3,3)
    trace.expect(0, bytes(bonuses), 0x8830)
    outcomes = set()
    for case in range(240):
        mode, player = case % 12, case % 8
        difficulty = (0,1,2,3)[(case // 12) % 4]
        turn = (3,14,15,29)[(case // 12) % 4]
        cities, records = (City * 80)(), bytearray(8000)
        levels, orders, links = (ct.c_int8 * 80)(), (I * 80)(), (Links * 80)()
        garrison_types = (I * 80)(*(rng.randrange(16) for _ in range(80)))
        movement = (I * 16)(*(5 if j in (6,12) else 2 for j in range(16)))
        terrain = (I * 128)(*(10 if i % 4 else 3 for i in range(128)))
        tiles = (ct.c_uint16 * (109 * 156))()
        restricted = (I * 7)(*(rng.randrange(1, 81) for _ in range(7)))
        human = (I * 8)(*(rng.randrange(2) for _ in range(8)))
        war = (I * 8)(*(rng.choice((-1,15,(player+1)%8)) for _ in range(8)))
        for i, city in enumerate(cities):
            city.x, city.y = 3 + (i % 14)*7, 3 + (i // 14)*14
            city.owner = rng.choice((15, player, (player+1)%8, (player+2)%8))
            levels[i], orders[i] = rng.randrange(11), rng.choice((-1,-1,rng.randrange(80)))
            tiles[city.y*109+city.x] = 0 if mode==11 else rng.randrange(8)
            for j in range(6): links[i][j] = -1 if j%3==0 else rng.randrange(1,81)
            struct.pack_into("<hh",records,100*i,city.x,city.y)
            struct.pack_into("<bb",records,100*i+24,levels[i],city.owner)
            struct.pack_into("<h",records,100*i+90,orders[i])
            struct.pack_into("<h",records,100*i+94,garrison_types[i])
        home = 33 if mode % 3 == 0 else -1
        units, world = (Army * 32)(), World()
        hero = units[0]
        hx, hy = (cities[home].x+1,cities[home].y) if home != -1 else ((4,7) if mode==4 else (45,40))
        for i, unit in enumerate(units):
            unit.x,unit.y = rng.randrange(109),rng.randrange(156)
            unit.type,unit.strength,unit.owner = rng.randrange(16),rng.randrange(9),rng.randrange(8)
            unit.destination_x, unit.destination_y = -1,-42
            if 0 < i <= mode % 6:
                unit.x,unit.y,unit.owner,unit.type=hx,hy,player,(10+(i%5))
            elif i:
                unit.destination_x = (-1,75,101,107,200+i%14)[i%5]
                if i%6==0: unit.secondary_flags=4
                if i%9==0: unit.flags=0x40
        hero.x,hero.y,hero.owner,hero.type=hx,hy,player,15
        if mode==3: hero.destination_x=73
        if mode in (5,6,7): hero.secondary_flags=8
        if mode == 7:
            units[2].type,units[2].x,units[2].y=15,hx,hy
            units[2].owner=(player+1)%8
        ruins, pref = (Ruin * 40)(), Preferences()
        for i,ruin in enumerate(ruins):
            ruin.x,ruin.y=6+(i%10)*7,80+(i//10)*5
            if i==0 and mode in (0,6): ruin.x,ruin.y=hx+1,hy
            ruin.type,ruin.explored=2, int(mode not in (0,6) or i!=0)
            record=world.sites[i]
            record.x,record.y,record.type=ruin.x,ruin.y,ruin.type
            if ruin.explored: tiles[ruin.y*109+ruin.x] |= 0x8000
            else: tiles[ruin.y*109+ruin.x] &= 0x7fff
        for i,item in enumerate(world.items):
            item.x,item.y=(hx+1,hy) if i==0 else (hx,hy)
            item.value,item.location,item.carrier=rng.randrange(-4,12), 1 if mode in (1,6,7) else 3,22
            if mode in (1,7): tiles[item.y*109+item.x] = 1
        targets=Targets(ruins,ct.pointer(pref),None,0,0)
        strategy=Strategy(cities,levels,units,32,movement,bonuses,None,ct.pointer(world))
        outside=-1 if mode%2==0 else 77
        ai=HeroAI(ct.pointer(strategy),ct.pointer(targets),tiles,terrain,human,war,links,orders,restricted,
                  player,difficulty,case%2,outside)
        label=f"hero case {case}, home {home}, difficulty {difficulty}, mode {mode}"
        trace.group=label
        trace.write(0x3a90, records)
        trace.write(0x3842,bytes(movement))
        trace.write(0x3a86, words((outside,)))
        trace.write(0x3456,bytes(links))
        trace.write(0x388e,bytes(restricted))
        trace.write(0x2fc6,bytes(terrain))
        trace.write(0x42,bytes(tiles),0x87c8)
        trace.write(0x7358,bytes(human))
        trace.write(0xbea0,bytes(war))
        trace.write(0x7378,words((player,)))
        trace.write(0x7368+2*player,words((difficulty,)))
        trace.write(0x1b6e,words((ai.avoid,)))
        trace.write(0x7398,bytes(world.sites))
        trace.write(0x1b72,bytes(4))
        trace.write(0x30f2+player,b"\0")
        trace.write(0x30fa+6*player,bytes(6))
        trace.write(0x312a+6*player,bytes(6))
        trace.write(0x9f6a,words((len(units),)))
        data_segment, map_segment = (ct.c_uint8 * 65536)(), (ct.c_uint8 * 65536)()
        memory = OrderMemory(data_segment,map_segment)
        for j in range(14):
            # The original uses site 100+j when following a still-grounded item j.
            # Exercise wrapped DOS tile addresses as well as ordinary map words.
            coordinate = 0x7398 + 28*(100+j)
            x, y = (15000,19000+j) if j%2 else (92,110+j)
            struct.pack_into("<hh",data_segment,coordinate,x,y)
            trace.write(coordinate,words((x,y)))
            address = (0x42 + 2*x + 218*y) & 65535
            tile = 0x8000 if (case+j)%2 else 0
            if 0x42 <= address < 0x42 + ct.sizeof(tiles):
                tiles[(address-0x42)//2] = tile
            struct.pack_into("<H",map_segment,address,tile)
            trace.write(address,words((tile,)),0x87c8)
        initial_units, initial_items = bytes(units),bytes(world.items)
        for action in ("city","errand","turn","pickup","expiry","special","all"):
            trace.group = label + " " + action
            ct.memmove(units,initial_units,len(initial_units))
            ct.memmove(world.items,initial_items,len(initial_items))
            trace.write(0,initial_units,0x87c6)
            trace.write(0x187a,initial_items)
            trace.write(0xa8f4,words((home,turn)))
            pref.alternate = 255 if action=="all" and case%3==0 else 0
            trace.write(0x30f2+player,bytes([pref.alternate]))
            seed=ct.c_uint32(rng.getrandbits(32))
            trace.write(rng_addr,bytes(seed))
            if action=="city":
                selection=I((-1,0,33,78,91)[case%5])
                trace.write(0x1480,bytes(selection))
                side,query,fly=(player+case%3)%8,case%4,(case//4)%2
                answer=lib.w1_demo_select_ai_city(ct.byref(ai),side,query,fly,hx,hy,ct.byref(selection))
                trace.invoke((0xfb6,0x3a40),(side,query,fly,hx,hy,0x1480),answer)
                trace.expect(0x1480,bytes(selection))
                outcomes.add((action,answer))
            elif action=="errand":
                answer=lib.w1_demo_assign_hero_errand(ct.byref(ai),ct.byref(hero),ct.byref(seed))
                trace.command(7,0,0xcd01,6,words((0,0x87c6,2)))
                trace.checks.append((trace.group+" errand",words((answer,))))
            elif action=="turn":
                answer=lib.w1_demo_plan_hero_turn(ct.byref(ai),0,home,turn,ct.byref(seed))
                trace.invoke((0,0xbf96),(0,),answer)
            elif action=="pickup":
                lib.w1_demo_pick_up_tile_items(ct.byref(strategy),hx,hy)
                trace.command(10,0,0xc6d7,4,words((hx,hy)))
            elif action=="expiry":
                order=(-1,0,79,80,100,101,107,139,200,201,202,213)[case%12]
                hero.destination_x=order
                trace.write(20,words((order,)),0x87c6)
                answer=lib.w1_demo_order_expired(ct.byref(ai),ct.byref(memory),order)
                trace.invoke((0,0xc7ba),(0,),answer)
                outcomes.add((action,answer))
            elif action=="special":
                answer=lib.w1_demo_plan_special_army(ct.byref(ai),garrison_types,1,home,turn,ct.byref(seed))
                trace.invoke((0,0xc238),(1,),answer)
            else:
                current=I(home)
                answer=lib.w1_demo_plan_special_and_hero_orders(ct.byref(ai),ct.byref(memory),garrison_types,
                                                              ct.byref(pref),ct.byref(current),turn,ct.byref(seed))
                trace.invoke((0,0xbd20),(),answer)
                trace.expect(0xa8f4,bytes(current))
                trace.expect(0x30f2+player,bytes([pref.alternate]))
            if action in ("errand","turn"):
                value=hero.destination_x
                outcomes.add((action,"none" if value<0 else "city" if value<100 else "ruin" if value<200 else "item"))
            trace.expect(0,bytes(units),0x87c6)
            trace.expect(0x187a,bytes(world.items))
            trace.expect(rng_addr,bytes(seed))
    trace.execute(dosbox,root,edition)
    expected={("city",0),("city",1)} | {("errand",k) for k in ("none","city","ruin","item")}
    if not expected <= outcomes: raise ValueError(f"Missing outcomes: {expected-outcomes}")
    print(f"{edition}: 1,680 original AI calls and {len(trace.checks)} return and memory comparisons passed")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("library",type=Path)
    p.add_argument("--research",required=True,type=Path)
    p.add_argument("--dosbox",required=True,type=Path)
    a=p.parse_args()
    lib=ct.CDLL(str(a.library.resolve()))
    ptr=ct.POINTER(HeroAI)
    for name, args in (
        ("select_ai_city",(ptr,I,I,ct.c_int,I,I,PI)),("assign_hero_errand",(ptr,AP,ct.POINTER(ct.c_uint32))),
        ("plan_hero_turn",(ptr,I,I,I,ct.POINTER(ct.c_uint32))),
        ("pick_up_tile_items",(ct.POINTER(Strategy),I,I)), ("order_expired",(ptr,ct.POINTER(OrderMemory),I)),
        ("plan_special_army",(ptr,PI,I,I,I,ct.POINTER(ct.c_uint32))),
        ("plan_special_and_hero_orders",(ptr,ct.POINTER(OrderMemory),PI,ct.POINTER(Preferences),PI,I,ct.POINTER(ct.c_uint32)))
    ):
        fn=getattr(lib,"w1_demo_"+name)
        fn.argtypes,fn.restype=args,None if name=="pick_up_tile_items" else I
    compare_original_item_orders(lib,a.research.resolve(),a.dosbox.resolve())
    compare(lib,a.research.resolve(),a.dosbox.resolve())
