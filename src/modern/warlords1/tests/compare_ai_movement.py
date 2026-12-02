"""Compare movement against each original game, using the route its own pathfinder chooses."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import AP, Army, I, Selection, VERSIONS
from compare_army_search import ENTRY
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_inventory import LAYOUT as INVENTORY, World

MoveRoute = ct.CFUNCTYPE(None, ct.c_void_p, I, I, ct.POINTER(I))
class PathMap(ct.Structure):
    _fields_ = [("edition",ct.c_int),("tiles",ct.POINTER(ct.c_uint16)),("terrain",ct.POINTER(I)),
                ("costs",ct.POINTER(I)),("rng",ct.POINTER(ct.c_uint32)),("player",I),("avoid",I),("water",I)]


class Movement(ct.Structure):
    _fields_ = [("selection", ct.POINTER(Selection)), ("armies", AP), ("inventory", ct.POINTER(World)),
                ("tiles", ct.POINTER(ct.c_uint16)), ("terrain", ct.POINTER(I)), ("costs", ct.POINTER(I)),
                ("army_count", I), ("player", I), ("selected", I), ("hero", I),
                ("next_x", I), ("next_y", I), ("found", AP * 8)]

LAYOUT = {
    "retail-2.10": ((0x2257, 0x0004), (0x2257, 0x08b7), (0xcdf, 0x06c2), (0xd88, 0x166e),
                    0x3934, 0xcfa8, 0x37b4, 0xb2b6, 0xad5e, 0xa426, 0xd1c2),
    "demo-1.02": ((0xfb6, 0xbb00), (0xfb6, 0xc371), (0, 0xb96c), (0, 0xc6d7),
                  0x2fc6, 0xc184, 0x2e46, 0xa546, 0x9ffc, 0x963c, 0x17a6),
}
CASES = 64

def setup(edition, k, trace, pool_segment):
    mode, player = k % 16, k % 8
    walk, path, tower, pickup, classes, costs, prices, hero, selected_count, next_xy, display = LAYOUT[edition]
    tile_seg, army_seg, high, side = VERSIONS[edition][4:8]
    group, movement, leader, slots = VERSIONS[edition][9:13]
    ix, iy = (1,1) if k % 8 == 7 else (45,65)
    tx, ty = [(ix,iy),(ix+1,iy),(ix+3,iy),(ix+3,iy+3),(ix+1,iy),(ix+1,iy),(ix+1,iy),
              (ix+3,iy+2),(ix+1,iy),(ix+1,iy),(ix+1,iy),(ix+5,iy+2),(ix+3,iy),
              (ix+4,iy),(ix+2,iy+1),(ix+1,iy+3)][mode]
    pool, inventory, team = (Army * 18)(), World(), Selection()
    tiles = (ct.c_uint16 * (109*156))()
    terrain = (I * 128)(*([7] * 128))
    for i in range(2, 10): terrain[i] = 9
    terrain[20], terrain[21], terrain[22] = 10, 0, 1
    price = (I * 12)(*[2]*12)
    price[0] = 66
    for i, unit in enumerate(pool):
        unit.type, unit.owner, unit.x, unit.y = 2, player, ix+16, iy+16
        unit.moves, unit.strength, unit.serial = 5+i%10, i%9, i+3
    for i in (0,1,2):
        pool[i].x, pool[i].y = ix, iy
    pool[0].type, pool[2].type = 15, 15
    pool[2].owner = (player+1)%8
    if mode == 12:
        pool[2].x, pool[2].y = ix+3, iy
    team.group = (k//16)%2
    team.moves = 1 if mode == 4 else (2 if mode == 8 else 40)
    team.leader = ct.pointer(pool[0])
    team.slot[0] = team.leader
    team.slot[7] = ct.pointer(pool[1])
    army_far = lambda i: words([i*24, pool_segment])
    if mode == 15: team.leader = AP()
    amount = 1 + team.group
    tiles[iy*109+ix] = 0x0800 | (player<<7)
    if mode == 5: tiles[ty*109+tx] = 20 | (((player+1)%8)<<7)
    if mode == 6: tiles[ty*109+tx] = 0x0800 | (((player+1)%8)<<7)
    if mode == 9:
        for unit in pool[3:11]: unit.x,unit.y = tx,ty
        tiles[ty*109+tx] = 0x0800 | (player<<7)
    if mode == 10:
        for yy in range(iy-1,iy+2):
            for xx in range(ix-1,ix+2):
                if (xx, yy) != (ix,iy): tiles[yy*109+xx] = 21
    if mode == 11:
        for yy in range(iy+1,iy+4):
            for xx in range(ix+1,ix+4): tiles[yy*109+xx] = 21
    if mode == 13:
        for yy in range(iy-1,iy+2):
            for xx in range(ix-1,ix+2):
                if (xx, yy) != (ix,iy): tiles[yy*109+xx] = 21
    tiles[(iy-1)*109+ix] = 0x4002
    tiles[(iy+1)*109+ix+1] = 0x0802 | (((player+1)%8)<<7)
    if mode == 13:
        for yy in range(ty-1,ty+2):
            for xx in range(tx-1,tx+2): tiles[yy*109+xx] = 21
    for i, item in enumerate(inventory.items):
        item.x, item.y, item.location, item.carrier = ix+i%3, iy, 1 if i%4 else 3, 14
    movie = Movement(ct.pointer(team),pool,ct.pointer(inventory),tiles,terrain,price,len(pool),
                     player,amount,k%3!=0,55,66)
    trace.group = f"case {k}, mode {mode}"
    trace.write(high,words([len(pool)])); trace.write(side,words([player]))
    trace.write(leader,army_far(0) if team.leader else bytes(4))
    trace.write(slots,army_far(0)+bytes(24)+army_far(1))
    trace.write(hero,army_far(0) if movie.hero else bytes(4))
    trace.write(group,words([team.group])); trace.write(movement,words([team.moves]))
    trace.write(selected_count,words([amount])); trace.write(next_xy,words([55,66]))
    trace.write(display,words([0])); trace.write(classes,bytes(terrain)[:46])
    trace.write(costs,bytes(price)); trace.write(prices+24*15,bytes(price))
    trace.write(0x42,bytes(tiles),tile_seg); trace.write(0,bytes(pool),army_seg)
    trace.write(INVENTORY[edition][2],bytes(inventory.items))
    trace.write(ENTRY[edition][2],bytes(32))
    trace.write(EDITIONS[edition][-1],struct.pack("<I",4501+k))
    return movie,team,pool,inventory,tiles,tx,ty

def replay(lib, edition, dosbox, research):
    walk,path,tower,pickup,_,_,_,_,_,next_xy,_ = LAYOUT[edition]
    tile_seg,army_seg = VERSIONS[edition][4:6]
    movement = VERSIONS[edition][10]
    relocation = Trace()
    relocation.capture("army segment",army_seg,2)
    relocation.execute(dosbox,research,edition)
    pool_segment = int.from_bytes(relocation.captures["army segment"],"little")
    routes = Trace()
    for k in range(CASES):
        move,team,pool,inventory,tiles,x,y = setup(edition,k,routes,pool_segment)
        routes.write(0x1200,words([255]*50))
        routes.invoke(path,(x,y,0x1200,0),int(bool(team.leader)))
        routes.capture(f"route{k}",0x1200,100)
        routes.capture(f"rng{k}",EDITIONS[edition][-1],4)
    routes.execute(dosbox,research,edition)
    trace, outcomes = Trace(), set()
    trace.expect(army_seg,words([pool_segment]))
    for k in range(CASES):
        move,team,pool,inventory,tiles,x,y = setup(edition,k,trace,pool_segment)
        seed = ct.c_uint32(4501+k)
        path_map = PathMap(int(edition == "demo-1.02"),tiles,move.terrain,move.costs,
                           ct.pointer(seed),move.player,0,0)
        if team.leader:
            native_route = (I*50)()
            lib.w1_build_army_route(ct.byref(path_map),pool[0].x,pool[0].y,x,y,native_route)
            if bytes(native_route) != routes.captures[f"route{k}"]:
                raise ValueError(f"{edition} route {k}: {list(native_route)[:20]} != "
                                 f"{struct.unpack('<50h',routes.captures[f'route{k}'])[:20]}")
            if bytes(seed) != routes.captures[f"rng{k}"]:
                raise ValueError(f"{edition} route RNG {k}: {seed.value} != "
                                 f"{int.from_bytes(routes.captures[f'rng{k}'],'little')}")
        seed.value = 4501+k
        answer = lib.w1_execute_ai_move(ct.byref(move),ct.byref(path_map),x,y,None,None)
        if bytes(seed) != routes.captures[f"rng{k}"]:
            raise ValueError("Integrated movement consumed a different number of random rolls")
        outcomes.add(answer)
        trace.invoke(walk,(x,y),answer)
        trace.expect(next_xy,words([move.next_x,move.next_y]))
        trace.expect(movement,words([team.moves]))
        trace.expect(0,bytes(pool),army_seg)
        trace.expect(INVENTORY[edition][2],bytes(inventory.items))
        trace.expect(0x42,bytes(tiles),tile_seg)
        trace.expect(EDITIONS[edition][-1],routes.captures[f"rng{k}"])
        found = [ct.addressof(p.contents)-ct.addressof(pool) if p else None for p in move.found]
        trace.expect_pool_pointers(ENTRY[edition][2],army_seg,found)
        # Independent calls exercise the map boundaries and multiple heroes on one tile.
        xx, yy = ((0,0),(108,155),(x,y),(pool[0].x,pool[0].y))[k%4]
        trace.invoke(tower,(xx,yy),lib.w1_claim_nearby_towers(tiles,move.terrain,move.player,xx,yy))
        trace.expect(0x42,bytes(tiles),tile_seg)
        lib.w1_pick_up_tile_items(ct.byref(inventory),pool,len(pool),xx,yy)
        trace.command(10,*pickup,4,words([xx,yy]))
        trace.expect(INVENTORY[edition][2],bytes(inventory.items))
    trace.execute(dosbox,research,edition)
    if outcomes != {1,2,3,4,5}: raise ValueError(f"unexercised outcomes: {outcomes}")
    print(f"{edition}: {CASES} original routes, {CASES*3} movement/tower/pickup calls; "
          f"{len(trace.checks)+CASES} comparisons, all five movement outcomes")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    args = parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    lib.w1_build_army_route.argtypes=[ct.POINTER(PathMap), I,I,I,I,ct.POINTER(I)]
    lib.w1_execute_ai_move.argtypes=[ct.POINTER(Movement),ct.POINTER(PathMap),I,I,ct.c_void_p,ct.c_void_p]
    lib.w1_claim_nearby_towers.argtypes=[ct.POINTER(ct.c_uint16),ct.POINTER(I),I,I,I]
    lib.w1_pick_up_tile_items.argtypes=[ct.POINTER(World),AP,I,I,I]
    lib.w1_pick_up_tile_items.restype=None
    for edition in LAYOUT: replay(lib,edition,args.dosbox.resolve(),args.research.resolve())

if __name__ == "__main__":
    main()
