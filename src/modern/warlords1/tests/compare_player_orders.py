"""Compare a player's selection and subsequent movement or attack with the two original DOS games."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import sys

from compare_armies import Army, AP, I, Selection, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words, LAYOUT as GAME
from compare_inventory import LAYOUT as ITEMS
from compare_saves import FIELDS, SavedGame
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
from prepare_scenario import extract


class Rules(ct.Structure):
    _fields_ = [("priority", ct.c_int8*16), ("terrain", I*128), ("costs", (I*12)*16),
                ("movement", I*16), ("hero", I*10), ("defense", I*11),
                ("unit", (I*12)*16), ("side", (I*12)*8), ("links", (I*6)*80), ("hotspot",(I*2)*14)]


class Orders(ct.Structure):
    _fields_ = [("edition", ct.c_int), ("game", ct.POINTER(SavedGame)), ("rules", ct.POINTER(Rules)),
                ("rng", ct.POINTER(ct.c_uint32)), ("selection", Selection), ("hero", AP), ("blocked_move_alert", ct.c_uint8),
                ("present_combat", ct.c_void_p), ("display", ct.c_void_p), ("presenter", ct.c_void_p)]



class PickTiming(ct.Structure):
    _fields_ = [("ticks", ct.c_uint32), ("previous", ct.c_uint32)] + [
        (name, I) for name in ("x", "y", "speed", "alt")
    ]


def hardware(trace, demo):
    # No DOS video driver/event loop in the harness. Input is keyboard-targeted;
    # the original selector interprets group/single clicks and the assault fallback uses direction.
    if demo:
        redraw = [(0, n) for n in (0x9122,0xa786,0xa7c4,0xa756,0x1ddc,0x98d0,0x9f32,0x9c7c,
                  0x9ae4,0x868e,0x4086,0x5c1c,0x42d0,0x71e2)]
        redraw += [(0xfb6,n) for n in (0xb40c,0x6c00,0x6ea0,0xe790,0xb3ce)]
        no_mouse, delay = (0,0x6d62), (0x1fac,0x7b1a)
        regions = [(0,0xa8dc,0xaa3a),(0,0x8f3a,0x8fdb)]
    else:
        redraw = [(0xb90,0x9a0),(0xb90,0x9de),(0xb90,0x970),(0xa12,0x412),(0x1d3c,0xb8),
                  (0x1d3c,0x348),(0x21e1,0x42),(0x252b,0x3a),(0x224,4),(0xa12,0xbc0),
                  (0xb90,0xcaa),(0xae7,0x4d2),(0xae7,0x21c),(0xae7,0x84),(0x888,0xfca),
                  (0x312,0x2016),(0x6c7,0x150),(0x312,0x226a),(0x7f0,0x486),(0x21e1,4)]
        no_mouse, delay = (0x6e8,0x1086), (0x29e5,0x2ade)
        regions = [(0xb90,0xaf6,0xc54),(0xa12,0x22a,0x2cb)]
        trace.command(1,0x29e5,0x2ede,4,b"\xb8\0\0\xcb")  # no Alt modifier
    for seg, entry in redraw:
        trace.command(1,seg,entry,4,b"\xb8\x01\0\xcb")
    trace.command(1,*no_mouse,4,b"\xb8\0\0\xcb")
    trace.command(1,*delay,7,b"\xba\xff\xff\xb8\xff\xff\xcb")
    # Bypass only the minimap animation and tile blits. The original viewport
    # calculation and its writes to all six saved coordinates still run.
    for seg, start, end in regions:
        trace.command(1,seg,start,3,b"\xe9"+struct.pack("<h",end-start-3))

def mouse_hardware(trace, demo, source):
    # Restore the mouse reader and classifier bytes replaced by the keyboard
    # fixture. Use original mouse-coordinate globals and original click dispatch.
    entries = [(0xfb6,0xb3ce),(0xfb6,0xb40c)] if demo else [(0x21e1,4),(0x21e1,0x42)]
    original = source.read_bytes()
    image_start = struct.unpack_from("<H",original,8)[0]*16
    for seg,off in entries:
        start=image_start+16*seg+off
        trace.command(1,seg,off,4,original[start:start+4])
    entries = [(0,0x6d62),(0,0x3c34),(0,0x6fe6),(0xfb6,0x7420)] if demo else [
        (0x6e8,0x1086),(0x312,0x1ab4),(0x7f0,0x28a),(0x1d3c,0x88e)]
    for seg,off in entries: trace.command(1,seg,off,4,b"\xb8\x01\0\xcb")
    if demo: trace.command(1,0,0x446a,4,b"\xb8\0\0\xcb")


def scenario(k, rules):
    mode, side = k % 24, (k//3) % 8
    sx, sy = (45, 57) if k % 3 else (3, 4)
    units, tiles = (Army*20)(), (ct.c_uint16*(109*156))()
    g, o = SavedGame(), Orders()
    w = g.prod
    w.high, w.pool, w.tiles, w.player = len(units), units, tiles, side
    g.dip.human[side] = 1
    g.intense = (k//24) & 1
    g.moves = 17
    g.group_count = 4
    g.costs[:] = [13]*12
    g.view.x, g.view.y = sx, sy
    g.view.left, g.view.top = max(0,sx-4), max(0,sy-4)
    g.view.right, g.view.bottom = g.view.left+8, g.view.top+7
    g.income[:], w.upkeep[:], g.city_counts[:] = [80]*8, [38]*8, [4]*8
    for i in range(8):
        struct.pack_into("<5h",g.players,i*20,i,100,i,70,80)
    for i, u in enumerate(units):
        u.x, u.y, u.owner, u.type = -1,-1,-1,-1
        u.hp, u.moves, u.upkeep, u.strength, u.serial = 1,10,3,4,i
    w.tx[:], w.ty[:] = (0,1,0,1), (0,0,1,1)
    for c in w.cities: c.x,c.y,c.owner = 90,90,15
    troop_count = 1 + (k//24) % 3
    if mode in (1,2,3,8,9,13): troop_count = 3
    for i in range(troop_count):
        u = units[i]
        u.x,u.y,u.owner = sx,sy,side
        u.type = (2,15,4)[i]
        if mode == 1: u.type = 15
        if mode in (3,9) and i == 0: u.type = 5
        u.moves = (4+i*3) if mode in (3,8,9) else 12
    tiles[sy*109+sx] = 0x800 | (side<<7)
    enemy = (side + 1) % 8
    dx,dy = sx+1,sy
    if mode >= 16 or mode==14:
        target_side = 15 if mode in (19,20,21) else enemy
        city = mode in (16,17,19,20,21,22,23)
        if city:
            c = w.cities[11]
            c.x,c.y,c.owner,c.defense,c.income=dx,dy,target_side,(10 if mode==20 else 2),27
            for i in range(4):
                tiles[(dy+w.ty[i])*109+dx+w.tx[i]] = (target_side<<7) | ((86 if target_side==15 else 90+target_side*4)+i)
        if mode not in (16,19,20,21):
            for i in range(1 if mode in (14,18) else 4):
                u = units[12+i]
                u.x,u.y,u.owner,u.type,u.strength = dx,dy,enemy,2,(9 if mode in (22,14) else 2)
                if mode == 23 and i >= 2: u.x += 1
                tiles[u.y*109+u.x] |= 0x0800 | (enemy<<7)
        if mode in (14,20,22):
            for u in units[:troop_count]: u.strength,u.hp=1,0
        if mode == 21:
            for u in units[:troop_count]: u.moves=1
    elif mode in (4,5,6,7,9,10,11,12):
        if mode in (4,5,6,7,12): tiles[dy*109+dx] = 36
        if mode in (5,6,7,10,11):
            n = 8 if mode==11 else 1
            for j in range(n):
                u = units[10+j]
                u.x,u.y,u.type,u.owner=dx,dy,5 if mode==5 else 3,enemy if mode==7 else side
                tiles[dy*109+dx] |= 0x800 | u.owner<<7
        if mode in (6,12): tiles[(dy+1)*109+dx] = 2 | (enemy<<7)
        if mode == 10: units[0].moves = 1
    if mode in (0,13,15):
        dx,dy = sx+4, sy+1
        tiles[(sy+1)*109+sx+2] = 43
    group = mode in (1,2,3,8,9,13,17,23) or k//24%3 == 2
    return g,o,units,tiles,sx,sy,dx,dy,group


def compare(lib, edition, research, dosbox):
    demo = int(edition=="demo-1.02")
    source = research/edition/EDITIONS[edition][0]
    tables = extract(source)[1]
    start = tables.index(b"W1MOVE1\0") + 8
    rules = Rules.from_buffer_copy(tables, start)  # Later imports append optional sections after W1MOVE1.
    _,_,_,_, tile_seg,army_seg,high,side,_,group,moves,leader,slots,view = VERSIONS[edition]
    first = Trace()
    first.capture("army_seg",army_seg,2)
    first.execute(dosbox,research,edition)
    segment = int.from_bytes(first.captures["army_seg"],"little")
    select, walk, step, attack = ([(0xfb6,0x559a),(0,0xb2d0),(0,0xb582),(0,0xd6b0)] if demo
                                  else [(0x1b32,0x36a),(0xcdf,0),(0xcdf,0x2d2),(0x1289,4)])
    trace = Trace()
    hardware(trace,demo)
    hero = 0xa546 if demo else 0xb2b6
    nselect = nwalk = nstep = nattack = nclick = 0
    # Mark a private byte following the stub whenever the original requests
    # the movement alert. CS override leaves DS and the game state intact.
    alert_seg, alert_off = (0,0x1ddc) if demo else (0x224,4)
    marker = alert_off + 12
    alert_stub = b"\x2e\xc6\x06" + struct.pack("<H", marker) + b"\x01\xb8\x01\0\xcb"
    trace.command(1, alert_seg, alert_off, len(alert_stub), alert_stub)
    alert_cases = set()
    outcomes = set()
    directions = set()
    names = {"prod.upkeep","income","city_counts","players","inv.items","inv.active","dip.hostility",
             "dip.human","moves","costs","group_count","view.x","view.y","view.left","view.right",
             "view.top","view.bottom","intense","difficulty"}
    for k in range(192):
        g,o,units,tiles,sx,sy,dx,dy,whole = scenario(k,rules)
        if k == 96: mouse_hardware(trace,demo,source)
        if 120 <= k < 144 or k >= 168:
            sx,sy=45,57
            g.view.x,g.view.y,g.view.left,g.view.right,g.view.top,g.view.bottom = sx,sy,sx-4,sx+4,sy-4,sy+3
            for u in units: u.owner,u.x,u.y=-1,-1,-1
            tiles[:]=[0]*len(tiles)
            units[0].owner,units[0].x,units[0].y,units[0].type,units[0].moves,units[0].strength = g.prod.player,sx,sy,0,12,5
            tiles[sy*109+sx]=0x800 | (g.prod.player<<7)
            vec=((0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1))
            enemy=(g.prod.player+1)%8
            for j,(ox,oy) in enumerate(vec):
                u=units[1+j]
                u.owner,u.x,u.y,u.type,u.moves,u.strength,u.hp=enemy,sx+ox,sy+oy,0,11,4,1
                tiles[u.y*109+u.x]=0x800 | (enemy<<7)
            ox,oy=vec[k%8]
            dx,dy=sx+ox*3,sy+oy*3
            units[10].owner,units[10].x,units[10].y,units[10].type=enemy,dx,dy,1
            tiles[dy*109+dx]=0x800 | (enemy<<7)
        seed = ct.c_uint32((17 + 104729*k) & 0xffffffff)
        lib.w1_open_player_orders(ct.byref(o),demo,ct.byref(g),ct.byref(rules),ct.byref(seed))
        fields = []
        for name,rs,ds in FIELDS:
            addr = ds if demo else rs
            if name not in names or addr is None: continue
            def get(name=name):
                value = g
                for part in name.split("."): value=getattr(value,part)
                return bytes(I(value)) if isinstance(value,int) else bytes(value)
            fields.append((addr,get))
        for addr,get in fields: trace.write(addr,get())
        trace.write(0,bytes(units),army_seg); trace.write(0x42,bytes(tiles),tile_seg)
        trace.write(GAME[edition]["cities"],bytes(g.prod.cities))
        trace.write(high,words([len(units)])); trace.write(side,words([g.prod.player]))
        trace.write(group,words([0])); trace.write(leader,bytes(4)); trace.write(slots,bytes(32))
        trace.write(hero,bytes(4)); trace.write(EDITIONS[edition][-1],bytes(seed))
        trace.write(ITEMS[edition][8],bytes(2))
        trace.write(0x78e8 if demo else 0x8416, bytes(2))
        # For single clicks, ensure the retail polling frontend sees an isolated click.
        def selection(grouped):
            nonlocal nselect
            if not demo: trace.write(0x4516,words([-1,-1]))
            trace.group=f"game {k} tile selection, group={grouped}"
            result=lib.w1_select_player_tile(ct.byref(o),sx,sy,grouped)
            trace.invoke(select,[grouped],result)
            nselect+=1
            verify()

        def verify():
            def offset(ptr):
                return ct.addressof(ptr.contents)-ct.addressof(units) if ptr else None
            trace.expect_pool_pointers(leader,army_seg,[offset(o.selection.leader)])
            trace.expect_pool_pointers(slots,army_seg,list(map(offset,o.selection.slot)))
            trace.expect_pool_pointers(hero,army_seg,[offset(o.hero)])
            trace.expect(group,words([o.selection.group]))
            trace.expect(0,bytes(units),army_seg)
            trace.expect(0x42,bytes(tiles),tile_seg)
            trace.expect(GAME[edition]["cities"],bytes(g.prod.cities))
            for addr,get in fields: trace.expect(addr,get())
            trace.expect(EDITIONS[edition][-1],bytes(seed))

        def click(x,y,buttons=1):
            nonlocal nclick
            # Some target clicks land close enough to a boundary for the sprite
            # hotspot to affect the selected destination tile.
            off_x,off_y=(35,16) if 96<=k<120 and x!=sx else (12,5)
            px,py=8+(x-g.view.left)*40+off_x,5+(y-g.view.top)*20+off_y
            trace.write(0x1ba2 if demo else 0x24a8,words([px,py]))
            trace.write(0x20c8 if demo else 0x2a04,bytes(2))
            if not demo: trace.write(0x4516,words([-1,-1]))
            trace.invoke((0xfb6,0xb40c) if demo else (0x21e1,0x42),[],1)
            trace.invoke((0xfb6,0xb8e8) if demo else (0x2232,0xe),[buttons],1)
            timing = PickTiming(x=-1, y=-1)
            lib.w1_order_player_mouse(ct.byref(o),ct.byref(timing),px,py,buttons)
            nclick+=1
            verify()
        if k>=96:
            select_buttons = 1 if k < 144 or k % 3 == 0 else 2 if k % 3 == 1 else 3
            order_buttons = 1 if k < 144 else 2 if k % 2 == 0 else 3
            trace.group=f"mouse {k} select at {sx,sy}, buttons {select_buttons}"
            click(sx,sy,select_buttons)
            if k >= 144 and k % 4 == 0:
                trace.group=f"mouse {k} revisit at {sx,sy}, buttons {order_buttons}"
                click(sx,sy,order_buttons)
            trace.group=f"mouse {k} issue order to {dx,dy}, buttons {order_buttons}"
            click(dx,dy,order_buttons)
            if 120 <= k < 144:
                hit=[i for i in range(1,9) if units[i].owner==-1 or units[i].hp!=1]
                if hit: directions.add(hit[0]-1)
            continue
        selection(int(whole))
        mode=k%24
        if mode in (1,2,3,13):
            selection(0)
            if mode in (2,13): selection(1)
        trace.group=f"game {k} order {mode}, from {sx,sy} to {dx,dy}"
        if mode>=16 or mode==14:
            answer=lib.w1_attack_player_tile(ct.byref(o),dx,dy)
            trace.invoke(attack,[2],answer)
            nattack+=1
            outcomes.add((mode, bool(o.selection.leader), g.prod.cities[11].owner==g.prod.player))
        elif mode in (4,6,7,8,10,11,12):
            answer=lib.w1_step_player_army(ct.byref(o),2)
            trace.invoke(step,[2,1],answer)
            nstep+=1
        else:
            trace.command(1, alert_seg, marker, 1, b"\0")
            o.blocked_move_alert = 0
            answer=lib.w1_move_player_to(ct.byref(o),dx,dy)
            trace.invoke(walk,[dx,dy],answer)
            trace.command(2, alert_seg, marker, 1)
            trace.checks.append((f"{trace.group} alert", bytes([o.blocked_move_alert])))
            alert_cases.add(o.blocked_move_alert)
            nwalk+=1
        verify()
    trace.execute(dosbox,research,edition)
    assert alert_cases == {0, 1}, alert_cases
    if len(directions)!=8: raise ValueError(f"Cursor attack directions missing: {directions}")
    if not any(m==19 and cap for m,_,cap in outcomes) or not any(m==20 and not cap for m,_,cap in outcomes):
        raise ValueError("Expected both a neutral capture and a defeat")
    print(f"{edition}: {nselect} selections, {nwalk} routes, {nstep} direct steps, {nattack} attacks; "
          f"{nclick} original mouse orders; {len(trace.checks)} original comparisons")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("library",type=Path); p.add_argument("--research",type=Path,required=True)
    p.add_argument("--dosbox",type=Path,required=True); p.add_argument("--edition",choices=EDITIONS)
    a=p.parse_args()
    lib=ct.CDLL(str(a.library.resolve()))
    for edition in [a.edition] if a.edition else EDITIONS:
        compare(lib,edition,a.research.resolve(),a.dosbox.resolve())
