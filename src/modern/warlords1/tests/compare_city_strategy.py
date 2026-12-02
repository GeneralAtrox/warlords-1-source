"""Run garrison budgets, fortifications and city destruction in the original DOS games."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import tempfile

from compare_armies import Army, I
from compare_computer_strategy import Context, Rules as ComputerRules, compare_computer_handoff
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_marches import march_to_cities
from compare_player_orders import Rules as PlayerRules
from compare_saves import SavedGame, mirror
from compare_world_start import extract


class CityRules(ct.Structure):
    _fields_ = [("price", I * 11), ("threshold", I * 11), ("x", I * 4), ("y", I * 4),
                ("priority", I * 7)]


def setup(index):
    game = SavedGame()
    units = (Army * 36)()
    tiles = (ct.c_uint16 * (109 * 156))()
    side = index % 8
    game.prod.pool, game.prod.tiles, game.prod.player = units, tiles, side
    for j, c in enumerate(game.prod.cities):
        c.x, c.y, c.owner = 5 + (j % 10) * 9, 4 + (j // 10) * 15, 15
        c.defense, c.income, c.unused82 = 1, 11, side
        c.vector, c.vx, c.vy, c.type, c.remaining = 1, 50, 64, 3, 4
        struct.pack_into("<5h", c.end, 0, -1, 0, 1, 2, 0)
        for off in (0, 1, 109, 110): tiles[c.y*109+c.x+off] = 0x1840
    city = game.prod.cities[45]
    city.owner, city.defense = side, index % 11
    city.cost[0], city.income = ((index % 4) - 1) * 2, (index % 22) + 1
    game.dip.target[side] = (side+1) % 8
    game.difficulty[side] = index % 4
    game.city_counts[side], game.income[side] = 12, 350
    for j in range(8): game.dip.hostility[j][side] = j - 8
    gold = (-40, 0, 6, 49, 50, 100, 300, 1500, 1501, 3500, 3501, 6000)[index % 12]
    struct.pack_into("<10h", game.players, side*20, side, gold, 1, 3, 4, 0, 0, index % 2, index % 5, 0)
    return game, units, tiles


def compare(lib, edition, research, dosbox):
    demo = int(edition == "demo-1.02")
    _, tables = extract(research / edition / EDITIONS[edition][0])
    rules = CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    trace = Trace()
    rng = random.Random(402)
    results = set()
    for i in range(112):
        g, units, tiles = setup(i)
        side, index = g.prod.player, 45
        city = g.prod.cities[index]
        links = (I * 6)(2, 4, 6, 8, 10, -1)
        mode = i % 7
        for j in links:
            if j != -1:
                owner = (side+1) % 8 if mode in (0, 3) else side if mode == 1 else rng.choice((15, (side+2)%8, side))
                g.prod.cities[j-1].owner = owner
        if mode == 3: struct.pack_into("<h", city.end, 0, 5)
        if mode == 4: struct.pack_into("<2h", g.players, side*20+6, city.x, city.y)
        if mode == 5: g.city_counts[side] = 4
        if mode == 6:
            g.prod.cities[61].owner = side
            struct.pack_into("<2h", g.players, side*20+6, city.x, city.y)
        seed = ct.c_uint32(rng.getrandbits(32))
        trace.group = f"{edition} city AI {i}"
        mirror(trace.write, g, units, tiles, edition)
        trace.write(EDITIONS[edition][-1], bytes(seed))
        trace.write((0x3456 if demo else 0x3f8a)+12*index, bytes(links))
        if mode == 6:
            args = [city.x + i%2, city.y + (i//2)%2]
            # Preserve stack words while the native game mutates its record.
            result = lib.w1_raze_city(demo, ct.byref(g), *args)
            trace.invoke((0xfb6,0x9c7a) if demo else (0x2043,0x1d8), args, result)
        else:
            quota, reserve = I(-33), I(-77)
            trace.write(0x1440, bytes(quota)+bytes(reserve))
            result = lib.w1_plan_city_defense(demo, ct.byref(g), side, index, links, ct.byref(rules),
                                               ct.byref(seed), ct.byref(quota), ct.byref(reserve))
            args = [side,index,0x1440] if demo else [index,0x1440,0x1442]
            trace.invoke((0xfb6,0x48de) if demo else (0x19b2,0x350), args, result)
            trace.expect(0x1440,bytes(quota)+bytes(reserve))
            results.add((result, quota.value, city.defense > i%11))
        trace.expect(EDITIONS[edition][-1], bytes(seed))
        mirror(trace.expect, g, units, tiles, edition)
    trace.execute(dosbox, research, edition)
    assert any(not r for r, _, _ in results) and any(f for _, _, f in results)
    print(f"{edition}: 112 city budgets and demolitions, {len(trace.checks)} original-state checks")

def expansion(lib, edition, research, dosbox):
    demo = int(edition == "demo-1.02")
    _, tables = extract(research / edition / EDITIONS[edition][0])
    ai_rules = ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player = PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    rules = CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    terrain = next(i for i, val in enumerate(player.terrain) if val == 10)
    trace = Trace()
    rng = random.Random(124)
    outcomes = set()
    for i in range(120):
        g, units, tiles = setup(i)
        side, n, mode = g.prod.player, 45, i % 12
        g.turn = (i % 32) + 1
        g.prod.high = len(units)
        city = g.prod.cities[n]
        struct.pack_into("<5h", city.end, 0, -1, (i//3)%2, 1, i%10, 0)
        links = player.links[n]
        links[:] = (2, 4, 6, 8, 10, -1)
        if mode in (1, 10): links[0] = rules.priority[0]
        if mode == 8: struct.pack_into("<h", city.end, 0, 11)
        for j, c in enumerate(g.prod.cities):
            if j != n: c.owner = 15
            for off in (0,1,109,110): tiles[c.y*109+c.x+off] = terrain | ((c.owner & 15)<<7)
        for j in (1,2) if mode == 7 else (1,):
            c = g.prod.cities[links[j]-1]
            c.owner = (side+1)%8
        if mode == 3:
            c = g.prod.cities[links[2]-1]
            c.owner = side
            struct.pack_into("<h",c.end,0,3)
        count = (0,1,2,4,8,27,32,20,18,7,12,21)[mode]
        for j,u in enumerate(units):
            u.x, u.y, u.owner = city.x+int(j%4>1), city.y+int(j%2==0), side
            u.type, u.strength = rng.randrange(16), rng.randrange(1,10)
            u.hp, u.upkeep, u.moves, u.destination_x, u.destination_y = 1, 2, 14, -1, -1
            if j >= count:
                u.x, u.y, u.owner = 25, 69, (side+1) % 8
            if mode == 9: u.destination_x = 4
            if mode == 11 and j%3==0: u.flags |= 0x40
            if j < count: tiles[u.y*109+u.x] |= 0x800
        g.prod.upkeep[side] = count * 2
        seed = ct.c_uint32(rng.getrandbits(32))
        order = I(-23)
        trace.group = f"{edition} expansion {i} mode {mode}"
        mirror(trace.write,g,units,tiles,edition)
        trace.write(0x3842 if demo else 0x4376,bytes(player.movement))
        trace.write(EDITIONS[edition][-1],bytes(seed))
        trace.write((0x3456 if demo else 0x3f8a)+n*12,bytes(links))
        scratch = (0xa24e if demo else 0xafbe)+2*n
        trace.write(scratch,bytes(order))
        ai = Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(ai_rules),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(ai_rules),ct.byref(player),ct.byref(g))
        result = lib.w1_plan_city_expansion(demo,ct.byref(g),ct.byref(ai),ct.byref(rules),n,
                                            ct.byref(order),ct.byref(seed))
        trace.invoke((0xfb6,0x2e0a) if demo else (0x17ed,0x61e),[n],result)
        trace.expect(scratch,bytes(order))
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        mirror(trace.expect,g,units,tiles,edition)
        outcomes.add((result,order.value,any(u.destination_x>=0 for u in units)))
    trace.execute(dosbox,research,edition)
    assert len(outcomes)>=3
    print(f"{edition}: 120 original city expansion plans, {len(trace.checks)} state checks")

def run_city_pass(lib,turns,context,computer,player,tables,review=False):
    march_to_cities(lib,turns,context,computer,player,tables)
    rules = CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    plan = (I * (85 if review else 81))()
    phase = lib.w1_plan_computer_expansion(ct.byref(turns),ct.byref(context),ct.byref(computer),
                                          ct.byref(player),ct.byref(rules),plan)
    assert phase == 10
    if review:
        offensive = (I*12).from_buffer_copy(tables[tables.index(b"W1WARAI1")+10:])
        assert lib.w1_review_city_orders(ct.byref(turns),ct.byref(context),ct.byref(computer),ct.byref(rules),
                                         offensive,plan) == 11
    return plan

def review_cities(*args):
    return run_city_pass(*args,review=True)

def garrisons(lib,edition,research,dosbox):
    demo = int(edition == "demo-1.02")
    _,tables = extract(research/edition/EDITIONS[edition][0])
    rules = CityRules.from_buffer_copy(tables[tables.index(b"W1CITYAI")+10:])
    computer = ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player = PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    trace = Trace()
    rng = random.Random(5496)
    outcomes = set()
    for k in range(196):
        g,units,tiles = setup(k)
        side,n = g.prod.player,45
        initial_mode = k % (6 if demo else 7)
        mode = I(initial_mode)
        count = (0,1,2,3,4,5,8,9,12,18,24,26,32)[(k//3)%13]
        g.turn = k%24
        g.prod.high = len(units)
        g.difficulty[side] = (k//2)%4
        g.income[side],g.prod.upkeep[side] = (0,240) if k%2 else (400,20)
        home = g.prod.cities[n]
        target = 20
        for index in (20,21,22,23):
            city = g.prod.cities[index]
            city.owner = (side+1+(index%2))%8
            city.x,city.y = home.x + (2*index-34),home.y + index-20
        if k%4 == 2: g.prod.cities[20].owner = 15
        if k%4 == 3: g.prod.cities[22].owner = side
        g.dip.human[(side+2)%8]=1
        g.city_counts[(side+2)%8]=30
        g.city_counts[side]=8
        struct.pack_into("<5h",home.end,0,target,(k//5)%2,k%10,(k//4)%10,0)
        g.prod.cities[22].unused82=side
        struct.pack_into("<h",g.prod.cities[22].end,0,31)
        player.links[n][:]=(22,23,24,25,-1,-1)
        for j,u in enumerate(units):
            u.x,u.y,u.owner = home.x+j%2,home.y+(j//2)%2,side
            u.type,u.strength,u.hp,u.upkeep=rng.randrange(16),rng.randrange(1,11),1,2
            u.destination_x,u.destination_y=-1,-1
            if k%5 == 1 and j == 0: u.destination_x=30
            if k%5 == 2 and j == 1: u.type=15
            if j>=count:
                dest=g.prod.cities[20+j%4]
                u.owner,u.x,u.y=dest.owner,dest.x,dest.y
                if u.owner==15: u.owner=(side+1)%8
            tiles[u.y*109+u.x] |= 0x800
        seed = ct.c_uint32(rng.getrandbits(32))
        trace.group=f"{edition} garrison {k}: mode {mode.value}, armies {count}"
        mirror(trace.write,g,units,tiles,edition)
        trace.write(EDITIONS[edition][-1],bytes(seed))
        trace.write(0x3842 if demo else 0x4376,bytes(player.movement))
        trace.write((0x3456 if demo else 0x3f8a)+12*n,bytes(player.links[n]))
        trace.write(0x1440,bytes(mode))
        ai=Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(computer),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(computer),ct.byref(player),ct.byref(g))
        result=lib.w1_organize_city_garrison(demo,ct.byref(g),ct.byref(ai),ct.byref(rules),n,
                                             ct.byref(mode),ct.byref(seed))
        trace.invoke((0xfb6,0x2a2) if demo else (0x14ef,0x40e),[side,n,0x1440],result)
        trace.expect(0x1440,bytes(mode))
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        mirror(trace.expect,g,units,tiles,edition)
        outcomes.add((initial_mode,mode.value))
    trace.execute(dosbox,research,edition)
    assert (4,5) in outcomes if demo else (5,6) in outcomes
    print(f"{edition}: 196 full garrison organizations, {len(outcomes)} mode transitions, {len(trace.checks)} state checks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--research", required=True, type=Path)
    parser.add_argument("--dosbox", required=True, type=Path)
    parser.add_argument("--edition", choices=EDITIONS)
    parser.add_argument("--w1new", type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for edition in ([args.edition] if args.edition else EDITIONS):
        compare(lib, edition, args.research.resolve(), args.dosbox.resolve())
        expansion(lib, edition, args.research.resolve(), args.dosbox.resolve())
        garrisons(lib, edition, args.research.resolve(), args.dosbox.resolve())
        if args.w1new:
            with tempfile.TemporaryDirectory() as temp:
                compare_computer_handoff(lib,edition,args.research.resolve(),args.dosbox.resolve(),
                                         args.w1new.resolve(),Path(temp),run_city_pass,True)
            with tempfile.TemporaryDirectory() as temp:
                compare_computer_handoff(lib,edition,args.research.resolve(),args.dosbox.resolve(),
                                         args.w1new.resolve(),Path(temp),review_cities,2)
