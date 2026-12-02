"""Compare complete paths and RNG against the original retail and demo pathfinders."""
import argparse
import ctypes as ct
from pathlib import Path
import random

from compare_ai_movement import LAYOUT, PathMap, setup
from compare_armies import I, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words

def compare(lib, edition, dosbox, research):
    trace = Trace()
    demo = edition == "demo-1.02"
    _, path, _, _, terrain_ds, group_cost, unit_cost, _, _, _, _ = LAYOUT[edition]
    route_pointer, path_allowance, avoid_word = (0x956e,0x9654,0x78e8) if demo else (0xa358,0xa43e,0x8416)
    shorten = (0xfb6,0xc79a) if demo else (0x2257,0x0ce0)
    tile_seg, army_seg = VERSIONS[edition][4:6]
    trace.capture("relocation",army_seg,2)
    trace.execute(dosbox,research,edition)
    segment = int.from_bytes(trace.captures["relocation"],"little")
    trace = Trace()
    rng = random.Random(558317)
    reachable = rolled = 0
    for k in range(144):
        move,team,pool,inventory,tiles,_,_ = setup(edition,k - k%16+1,trace,segment)
        ix,iy = [(4,5),(50,80),(104,150),(5,140),(80,15),(65,55)][k%6]
        dx,dy = rng.randint(-38,38),rng.randint(-38,38)
        tx,ty = max(0,min(108,ix+dx)),max(0,min(155,iy+dy))
        # Isolated barriers, narrow gates, long paths and impassable water destinations.
        if k % 8 == 0: tx,ty = 106,153
        if k % 8 == 1: tx,ty = ix-1,iy
        for j in range(23): move.terrain[j] = j%12
        for j in range(12): move.costs[j] = (2,66,66,66,4,3,5,2,6,2,2,2)[j]
        if k % 5 == 0:
            for j in (1,2,3): move.costs[j] = 1
        for j in range(len(tiles)):
            ground = rng.choices([7,8,11,4,6,10,1,2,3],[50,6,2,4,4,4,3,2,2])[0]
            owner = rng.randrange(8)
            tiles[j]=ground | (owner<<7) | (0x0800 if rng.randrange(30)==0 else 0)
        if k%8 in (2,3,4):
            x=min(ix,tx)+abs(ix-tx)//2
            for y in range(156):
                if abs(y-(iy+ty)//2)>1: tiles[y*109+x]=1
        for unit in pool[:3]: unit.x,unit.y = ix,iy
        trace.write(0,bytes(pool),army_seg)
        tiles[iy*109+ix] = 7
        tiles[ty*109+tx] = 1 if k%8==1 else (10 if k%8==5 else 7)
        if k % 24 == 23:
            # No water exemption can cross a complete impassable (class zero) enclosure.
            move.costs[0] = 66
            for yy in range(max(0,ty-1), min(156,ty+2)):
                for xx in range(max(0,tx-1), min(109,tx+2)): tiles[yy*109+xx] = 0
        seed_number=rng.getrandbits(32)
        seed=ct.c_uint32(seed_number)
        avoid,water=(k//2)%2,k%2
        path_map=PathMap(demo,tiles,move.terrain,move.costs,ct.pointer(seed),move.player,avoid,water)
        out=(I*50)()
        result=lib.w1_build_army_route(ct.byref(path_map),ix,iy,tx,ty,out)
        if out[0]!=255: reachable+=1
        if seed.value != seed_number: rolled+=1
        trace.group=f"route {k}: ({ix},{iy}) to ({tx},{ty}), water={water}, avoid={avoid}"
        trace.write(0x42,bytes(tiles),tile_seg)
        trace.write(terrain_ds,ct.string_at(move.terrain,46))
        trace.write(group_cost,ct.string_at(move.costs,24))
        trace.write(unit_cost+15*24,ct.string_at(move.costs,24))
        trace.write(avoid_word,words([avoid]))
        trace.write(path_allowance,words([0]))
        trace.write(EDITIONS[edition][-1],bytes(ct.c_uint32(seed_number)))
        trace.invoke(path,(tx,ty,0x1200,water),result)
        trace.expect(0x1200,bytes(out))
        trace.expect(EDITIONS[edition][-1],bytes(seed))
        trace.capture(f"allowance{k}",path_allowance,2)
    sample = (0xfb6,0xd759) if demo else (0x2257,0x1d43)
    advance = (0xfb6,0xd6e3) if demo else (0x2257,0x1ccd)
    neighborhood = 0xa8e2 if demo else 0xb6c2
    for k in range(96):
        x,y=((0,0),(108,155),(0,155),(108,0),(65,102),(-1,-1),(114,162),(2,1))[k%8]
        near=(I*9)()
        lib.w1_route_neighbor_terrain(ct.byref(path_map),x,y,near)
        trace.group=f"neighbor and step {k}"
        trace.invoke(sample,(x,y),1)
        trace.expect(neighborhood,bytes(near))
        xx,yy=I(x),I(y)
        direction=(k//8)%9
        trace.write(0x1200,words([x,y]))
        step=lib.w1_step_route_position(ct.byref(xx),ct.byref(yy),direction)
        trace.invoke(advance,(0x1200,0x1202,direction),step)
        trace.expect(0x1200,words([xx.value,yy.value]))
    for k in range(128):
        route=(I*50)(*([255]*50))
        if k<64: route[0],route[1]=divmod(k,8)
        else:
            for j in range(k%51): route[j]=rng.randrange(8)
        trace.group=f"shorten {k}"
        trace.write(route_pointer,words([0x1200])); trace.write(0x1200,bytes(route))
        answer=lib.w1_shorten_route(demo,route)
        trace.invoke(shorten,(),answer)
        trace.expect(0x1200,bytes(route))
    trace.execute(dosbox,research,edition)
    detours=sum(v!=words([0]) for v in trace.captures.values())
    if not 0<reachable<144 or not detours or not rolled: raise ValueError(f"Missing blocked, reachable or detour searches: {reachable}, {detours}")
    print(f"{edition}: 144 paths, {reachable} reachable, {detours} entered a waypoint search, {rolled} consumed RNG; "
          "all 50 words and RNG states matched; 128 compactions and 192 terrain/coordinate calls matched")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",type=Path,required=True)
    parser.add_argument("--dosbox",type=Path,required=True)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    lib.w1_build_army_route.argtypes=[ct.POINTER(PathMap),I,I,I,I,ct.POINTER(I)]
    lib.w1_route_neighbor_terrain.argtypes=[ct.POINTER(PathMap),I,I,ct.POINTER(I)]
    lib.w1_step_route_position.argtypes=[ct.POINTER(I),ct.POINTER(I),I]
    lib.w1_shorten_route.argtypes=[ct.c_int,ct.POINTER(I)]
    for edition in LAYOUT: compare(lib,edition,args.dosbox.resolve(),args.research.resolve())

if __name__ == "__main__":
    main()
