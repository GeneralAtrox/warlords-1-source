"""Replay assembly of a computer marching stack and the subsequent demo army-order sweep."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import tempfile
from keystone import Ks, KS_ARCH_X86, KS_MODE_16

from compare_armies import AP, Army, I, Selection, VERSIONS
from compare_battlefield import Field
from compare_computer_strategy import Context, Rules as ComputerRules, compare_computer_handoff
from compare_demo_hero import OrderMemory
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Rules, hardware
from compare_recruitment import Rules as HeroRules
from compare_saves import SavedGame, mirror
from compare_turns import branch
from compare_world_start import extract


class March(ct.Structure):
    _fields_=[("selection",Selection),("hero",AP)]+[(n,I) for n in
              ("target","previous","count","special","second","last")]+[("flags",ct.c_uint8)]

class MarchState(ct.Structure):
    _fields_=[("battle",Field),("march",March),("ally",I),("follow",I),("priorities",I*80),("observe",I),
              ("retail_heroes",I*5),("present_move",ct.c_void_p),("display",ct.c_void_p),("message",ct.c_void_p)]


def compare_scans(lib,version,research,dosbox):
    demo=int(version=="demo-1.02")
    exe=research/version/EDITIONS[version][0]
    _,tables=extract(exe)
    rules=ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=Rules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    _,_,_,_,tile_seg,army_seg,high,side,_,_,_,leader,slots,_=VERSIONS[version]
    trace=Trace()
    seg,entry,cut,end=(0xfb6,0x3206,0x33c4,0x335f) if demo else (0x17ed,0xa3e,0xcf8,0xc7a)
    branch(trace,seg,cut,end)
    rng=random.Random(2294)
    modes=set()
    for k in range(144):
        case=k%12
        g=SavedGame()
        pool=(Army*24)()
        tiles=(ct.c_uint16*(109*156))()
        g.prod.pool,g.prod.tiles,g.prod.high,g.prod.player=pool,tiles,len(pool),k%8
        ai=Context()
        for j,c in enumerate(g.prod.cities):
            c.x,c.y,c.owner,c.defense=31+j%12,60+j//12,k%8 if j%4==0 else 15,0
            struct.pack_into("<h",c.end,0,-1)
        for t in range(128): player.terrain[t]=0 if t==0 else 10
        for u in pool:
            u.x,u.y=(43,63) if case in (1,5,8,11) else (rng.randrange(32,42),rng.randrange(62,67))
            u.owner,u.type,u.moves=k%8,rng.randrange(16),rng.randrange(2,12)
            u.destination_x,u.destination_y=rng.choice((5,5,5,6,-1)),7
            if case in (1,5,8,11): u.destination_x=5;u.moves=7
            if case==3: u.owner=-1
            if case==4: u.moves=2
            if case==6: u.flags|=0x40
            if case==7: u.type=14;u.destination_x=-1
            if case==10: u.x=-1
            if case==11: u.type=15
        for j,c in enumerate(g.prod.cities): tiles[c.y*109+c.x]=1
        if case==9: tiles[63*109+43]=1
        trace.group=f"{version} group scan {k}"
        m=March()
        m.flags=0x20 if k%3==1 else 0
        # Retail's first pass reads the byte through a graphics pointer in the adjacent
        # global. Make its two possible values explicit and verify both call paths.
        if not demo:
            trace.pointer(0xb2da,0x1420)
            trace.write(0x1432,bytes([m.flags]))
            # Seed the uninitialized prior-city local without modifying the function.
            m.last=-1
            # The test wrapper jumps into the original entry with the same SP.
            code=bytes.fromhex("55 8b ec c7 46 fe ff ff 5d e9")+struct.pack("<h",entry-0x07e0-12)
            trace.command(1,seg,0x07e0,len(code),code)
        trace.write(high,words([g.prod.high]));trace.write(side,words([g.prod.player]))
        trace.write(0,bytes(pool),army_seg);trace.write(0x42,bytes(tiles),tile_seg)
        trace.write(0x3a90 if demo else 0x4632,bytes(g.prod.cities))
        trace.write(0x2fc6 if demo else 0x3934,bytes(player.terrain))
        trace.write(0x3842 if demo else 0x4376,bytes(player.movement))
        trace.write(0x7358 if demo else 0x7e86,bytes(g.dip.human))
        trace.write(0x7368 if demo else 0x7e96,bytes(g.difficulty))
        trace.write(0xbea0 if demo else 0xcc74,bytes(g.dip.target))
        trace.write(0x1b6e if demo else 0x2474,words([0]))
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player),ct.byref(g))
        success=lib.w1_select_next_march(demo,ct.byref(g),ct.byref(ai.ai),ct.byref(m))
        modes.add((success,m.count))
        trace.invoke((seg,entry if demo else 0x07e0),[],1)
        def index(p):
            return ct.addressof(p.contents)-ct.addressof(pool) if p else None
        trace.expect_pool_pointers(slots,army_seg,[index(p) for p in m.selection.slot])
        trace.expect_pool_pointers(leader,army_seg,[index(m.selection.leader)])
        trace.expect_pool_pointers(0xa546 if demo else 0xb2b6,army_seg,[index(m.hero)])
        trace.expect(0,bytes(pool),army_seg)
    trace.execute(dosbox,research,version)
    assert (0,0) in modes and (1,8) in modes
    print(f"{version}: 144 complete CPU group selections up to eight soldiers, {len(trace.checks)} state checks")


def sweeps(lib,ed,research,dosbox):
    demo=int(ed=="demo-1.02")
    exe=research/ed/EDITIONS[ed][0]
    _,tables=extract(exe)
    rules=ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=Rules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    heroes=HeroRules.from_buffer_copy(tables[tables.index(b"W1HERO1\0")+8:])
    guards=(I*12).from_buffer_copy(exe.read_bytes(),0x410f0+0x1b3e if demo else 0x47c00+0x2442)
    trace=Trace()
    # Keep the original camera calculation when called from the selected-army
    # follower. Record its position before returning in place of pixel output.
    draw_seg, draw_ip = (0,0x8f24) if demo else (0xa12,0x214)
    follower_return = 0x98cb if demo else 0xbbb
    # Skip the minimap blits while retaining the original viewport bounds writes.
    hardware(trace,demo)
    # Headless battles still resolve and apply their results. Return from the
    # timed wait, battle message and minimap paint without waiting for input.
    presentation = [(0,0xacf0),(0xfb6,0x51de),(0,0x5c1c)] if demo else [
        (0xc65,0x1bf),(0x19b2,0xa6a),(0x6c7,0x150)]
    for segment, entry in presentation:
        trace.command(1,segment,entry,4,b"\xb8\x01\x00\xcb")
    end_draw = draw_ip + 0x16
    count_offset, digest_offset = draw_ip+0x96, draw_ip+0x98
    x,y = (0xa194,0xa198) if demo else (0xaf00,0xaf04)
    asm = Ks(KS_ARCH_X86,KS_MODE_16)
    # Capture each string and delay passed by the original battle caller before returning.
    message_seg, message_ip = presentation[1]
    capture = bytes(asm.asm("""
        push bp; mov bp,sp; push si; push bx
        mov si,[bp+6]; mov bx,[0x1200]; mov ax,[bp+8]
        mov [bx+0x1202],ax; add bx,2
        again: lodsb; mov [bx+0x1202],al; inc bx
        test al,al; jnz again
        mov [0x1200],bx; pop bx; pop si; pop bp; .byte 0xcb
    """)[0])
    trace.command(1,message_seg,message_ip,len(capture),capture)
    faction_start = tables.index(b"W1ADVICE")+10+12*16
    factions = bytes(tables[faction_start:faction_start+9*20])
    suffix_start = tables.index(b"W1BATTXT")+10
    suffixes = bytes(tables[suffix_start:suffix_start+4*40])
    message_kinds = set()
    code = bytes(asm.asm(f"""
        cmp word ptr [bp+2], {follower_return}
        jne done
        inc word ptr cs:[{count_offset}]
        mov ax,cs:[{digest_offset}]
        rol ax,5
        xor ax,[{x}]
        rol ax,5
        xor ax,[{y}]
        mov cs:[{digest_offset}],ax
        done: mov ax,1
        mov sp,bp
        pop bp
        .byte 0xcb
    """)[0])
    trace.command(1,draw_seg,end_draw,len(code),code)
    data=(ct.c_uint8*65536)()
    map_segment=(ct.c_uint8*65536)()
    memory=OrderMemory(data,map_segment)
    modes=set()
    followed=set()
    cases = [*range(32),32,40,48,51]
    for k in cases:
        mode=k%8
        side=1+k%6
        g=SavedGame()
        pool=(Army*32)()
        tiles=(ct.c_uint16*(109*156))()
        g.prod.pool,g.prod.tiles,g.prod.high,g.prod.player=pool,tiles,len(pool),side
        g.prod.tx[:]=(0,1,0,1);g.prod.ty[:]=(0,0,1,1)
        g.turn=9
        for j in range(8):
            g.alive[j]=1
            g.city_counts[j]=8
            g.dip.target[j]=-1
            struct.pack_into("<5h",g.players,j*20,j,200,0,40+j,64)
        for i,c in enumerate(g.prod.cities):
            c.x,c.y=12+(i%10)*8,12+(i//10)*12
            c.owner,c.defense,c.unused82=15,1,15
            struct.pack_into("<h",c.end,0,-1)
        origin,target=g.prod.cities[56],g.prod.cities[57]
        origin.x,origin.y,origin.owner=40,64,side
        target.x,target.y,target.owner=47,64,(side+1)%8
        if k in (32,40):
            target.owner, target.defense = 15,9
        elif k == 48:
            g.dip.human[target.owner] = 1
        city_terrain=next(i for i,val in enumerate(player.terrain) if val==10)
        for c in (origin,target):
            for dx,dy in zip(g.prod.tx,g.prod.ty): tiles[(c.y+dy)*109+c.x+dx]=city_terrain | (c.owner<<7)
        for i,s in enumerate(g.inv.sites): s.x,s.y,s.type=60+i%10,75+i//10,2
        g.inv.sites[4].x,g.inv.sites[4].y=44,64
        for u in pool:
            u.x=u.y=u.owner=u.type=u.destination_x=u.destination_y=-1
        for i in range(10 if mode==5 else 2 if mode in (0,3,4) else 1):
            u=pool[i]
            u.x,u.y,u.owner=40,64,side
            u.type=15 if (mode in (2,3,7) and i==0) else 5 if mode==4 and i==0 else 0
            u.moves,u.max_moves,u.strength,u.hp,u.serial=20,10,6,1,i
            u.destination_x,u.destination_y=104 if mode==2 else 56 if mode==1 else 57,-1
            if mode==6: u.moves=2
            if mode==7:
                u.x=44;u.destination_x=200
                g.inv.items[0].x,g.inv.items[0].y,g.inv.items[0].location=46,64,1
            tiles[u.y*109+u.x]|=0x800|(side<<7)
        if mode==3:
            e=pool[15]
            e.x,e.y,e.owner,e.type,e.strength,e.hp,e.serial=47,64,(side+1)%8,1,4,1,19
            tiles[e.y*109+e.x]|=0x800
        if k == 51:
            target.defense = 9
            for i in range(16,23):
                pool[i] = pool[15]
                pool[i].strength, pool[i].hp, pool[i].serial = 9,2,i
        seed=ct.c_uint32(k*4333+2)
        m=MarchState()
        m.ally=m.follow=-1
        ai=Context()
        lib.w1_open_computer_context(ct.byref(ai),ct.byref(rules),ct.byref(player))
        trace.group=f"{ed} army phase {k}, order case {mode}"
        if not demo: g.observe[side] = int(16 <= k < 24)
        g.hero_names[:7] = b"Marcus\0"
        mirror(trace.write,g,pool,tiles,ed)
        trace.write(EDITIONS[ed][-1],bytes(seed))
        trace.write(0x3822 if demo else 0x4356,bytes(g.prod.tx)+bytes(g.prod.ty))
        m.observe = int(8 <= k < 16 or 24 <= k < 48 or k == 51)
        visible = bool(m.observe or (not demo and g.observe[side]))
        trace.write(0x17a6 if demo else 0xd1c2,words([int(visible)]))
        trace.command(1,draw_seg,count_offset,4,bytes(4))
        positions = []
        observer = ct.CFUNCTYPE(None,ct.c_void_p)(lambda _: positions.append((g.view.x,g.view.y)))
        m.present_move = ct.cast(observer,ct.c_void_p).value
        trace.write(0x1200,bytes(2))
        emitted = bytearray()
        def record_message(_,kind,index):
            caption = ct.create_string_buffer(64)
            ok = lib.w1_format_battle_message(caption,ct.byref(g),factions,suffixes,kind,index)
            emitted.extend(words([30])+caption.value+b"\0" if ok else b"invalid recorded event")
            message_kinds.add(kind)
        notify = ct.CFUNCTYPE(None,ct.c_void_p,ct.c_int,ct.c_int)(record_message)
        m.message = ct.cast(notify,ct.c_void_p).value
        if not demo:
            trace.pointer(0xb2da,0x1420)
            trace.write(0x1432,bytes([0]))
            # The original also uses a ground item's order as a ruin index.
            # Supply the authentic expression with known coordinates in both games.
            pos=0x7ec6+28*100
            struct.pack_into("<2H",data,pos,44,64)
            trace.write(pos,words([44,64]))
        assert lib.w1_run_ai_marches(demo,ct.byref(g),ct.byref(heroes),guards,ct.byref(ai),
                                    ct.byref(rules),ct.byref(player),ct.byref(m),ct.byref(memory),ct.byref(seed))==1
        trace.invoke((0xfb6,0x3206) if demo else (0x17ed,0xa3e),[],1)
        trace.expect(0x1200,words([len(emitted)])+bytes(emitted))
        digest = 0
        for xy in positions:
            for value in xy:
                digest = (((digest << 5) | (digest >> 11)) ^ value) & 65535
        trace.command(2,draw_seg,count_offset,4)
        trace.checks.append((f"{trace.group} observed camera trace",struct.pack("<2H",len(positions),digest)))
        if k == 32: assert pool[0].owner == -1 and target.owner == 15
        if k == 40: assert pool[0].owner == side and target.owner == side
        if k == 48: assert not positions and (g.view.x,g.view.y) == (target.x,target.y)
        assert visible or not positions
        if positions: followed.add(bool(m.observe))
        trace.expect(EDITIONS[ed][-1],bytes(seed))
        mirror(trace.expect,g,pool,tiles,ed)
        modes.add((g.prod.cities[57].owner==side,bool(pool[0].flags&0x40),pool[0].x!=40))
    trace.execute(dosbox,research,ed)
    assert message_kinds == ({0,1,2} if demo else {0,1,2,3}), message_kinds
    assert followed == ({True} if demo else {True,False})
    assert len(modes)>=3
    print(f"{ed}: {len(cases)} full army sweeps with routes, assaults, heroes and naval groups, {len(trace.checks)} state checks")

def march_to_cities(lib,turns,context,rules,player,tables):
    state=MarchState()
    state.ally=state.follow=state.march.last=-1
    state.observe=1
    guards=(I*12).from_buffer_copy(tables[tables.index(b"W1MARCH1")+10:])
    phase=lib.w1_march_computer_armies(ct.byref(turns),ct.byref(context),ct.byref(rules),
                                      ct.byref(player),ct.byref(state),guards,None)
    assert phase==9, f"march paused at phase {phase}"

def retail_item_orders(lib, research, dosbox):
    ed = "retail-2.10"
    image = (research / ed / EDITIONS[ed][0]).read_bytes()
    game, context, trace = SavedGame(), Context(), Trace()
    units, tiles = (Army * 2000)(), (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles, game.prod.high = units, tiles, 1
    memory = OrderMemory(army_capacity=len(units))
    ds = 0x47c00
    map_ptr, army_ptr = VERSIONS[ed][4:6]
    map_seg, army_seg = struct.unpack_from("<HH", image, ds + map_ptr)
    army_start = 16 * (army_seg - map_seg)
    for item in range(14):
        order = 200 + item
        game.inv.items[item].location = 1
        trace.write(0x217e, bytes(game.inv.items))
        x, y = struct.unpack_from("<HH", image, ds + 0x7ec6 + 28*(order-100))
        offset = (0x42 + 2*x + 218*y) & 65535
        for explored in (1, 0):
            value = explored << 15
            if 0x42 <= offset < 0x42 + ct.sizeof(tiles):
                tiles[(offset-0x42)//2] = value
                trace.write(offset, words([value]), map_ptr)
            else:
                byte = offset - army_start
                assert 0 <= byte <= ct.sizeof(units)-2
                ct.c_uint16.from_buffer(units, byte).value = value
                trace.write(byte, words([value]), army_ptr)
            result = lib.w1_retail_march_order_expired(ct.byref(game),ct.byref(context.ai),order,ct.byref(memory))
            assert result == explored, (item, offset, explored, result)
            trace.invoke((0xd88,0x1751), [order], result)
    trace.execute(dosbox, research, ed)
    print("All fourteen retail item orders matched both bit states in live map tiles and army records.")


def retail_reassignments(lib,research,dosbox):
    ed="retail-2.10"
    image=research/ed/EDITIONS[ed][0]
    _,tables=extract(image)
    rules=ComputerRules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    player=Rules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    ptr=VERSIONS[ed][5]
    trace=Trace()
    trace.capture("segment",ptr,2)
    trace.execute(dosbox,research,ed)
    segment=struct.unpack("<H",trace.captures["segment"])[0]
    trace=Trace()
    outcomes=set()
    for k in range(156):
        live_serials = k >= 96
        case = 9 if live_serials else k % 12
        data=(ct.c_uint8*65536)()
        map_segment=(ct.c_uint8*65536)()
        memory=OrderMemory(data,map_segment)
        m=March()
        g=SavedGame()
        pool=(Army*8)()
        tiles=(ct.c_uint16*(109*156))()
        g.prod.pool,g.prod.tiles,g.prod.high,g.prod.player=pool,tiles,8,k%8
        g.dip.target[k%8]=(k+1)%8
        player.terrain[0],player.terrain[1]=0,10
        for i,c in enumerate(g.prod.cities):
            c.x,c.y=16+i%10*7,16+i//10*11
            c.owner=15 if case in (0,1) else (k+i)%8
            c.unused82=(k+2*i)%8
            struct.pack_into("<h",c.end,0,i if i%5 else -1)
            for j in range(6): player.links[i][j]=(i+j)%80+1
            tiles[c.y*109+c.x]=1 if case%2 else 0
        m.target,m.previous=(8,12) if case<5 else (16,-1) if case<8 else (101,-1) if case==8 else (5,100)
        if live_serials:
            order = 100 + (k - 96) % 15
            variant = (k - 96) // 15
            m.target, m.previous = (order, 5) if variant % 2 else (5, order)
            # Use real serial storage for the portable board's no-segment path.
            # An enemy owner forces the original distance comparison.
            serial_offset = 0x4632 + 100 * order - 0x6cc0
            struct.pack_into("<hh", g.prod.serials, serial_offset,
                             54 if variant < 2 else 90, 61 if variant < 2 else 140)
            struct.pack_into("B", g.prod.serials, serial_offset + 25, (k+1)%8)
            trace.write(0x6cc0, bytes(g.prod.serials))
        old=(0x4632+100*m.previous)&65535
        if m.previous>=80 and not live_serials:
            struct.pack_into("<hh",data,old,55,67)
            data[old+25]=(k+1)%8
            trace.write(old,bytes(data[old:old+26]))
        m.special=k%2
        for j,u in enumerate(pool):
            u.x,u.y,u.owner,u.type,u.upkeep,u.destination_x=54,61,k%8,15 if j==0 else 0,2,m.target
            m.selection.slot[j]=ct.pointer(u)
        m.selection.leader=ct.pointer(pool[0]);m.count=8
        if case==7: tiles[61*109+54]=1
        c=Context()
        lib.w1_open_computer_context(ct.byref(c),ct.byref(rules),ct.byref(player))
        lib.w1_refresh_computer_context(ct.byref(c),ct.byref(rules),ct.byref(player),ct.byref(g))
        trace.group=f"retail indirect orders {k}"
        trace.write(0x4632,bytes(g.prod.cities));trace.write(0x3f8a,bytes(player.links))
        trace.write(0x7ea6,words([g.prod.player]));trace.write(0xcc74,bytes(g.dip.target))
        trace.write(0x3934,bytes(player.terrain)[:252]);trace.write(0x42,bytes(tiles),VERSIONS[ed][4])
        trace.write(0,bytes(pool),ptr);trace.write(0x20be,bytes(g.prod.upkeep))
        trace.write(0xb2ba,b"".join(words([j*24,segment]) for j in range(8)))
        trace.write(0xb2e2,words([0,segment]))
        result=lib.w1_redirect_retail_march(ct.byref(g),ct.byref(c.ai),ct.byref(m),None if live_serials else data)
        if live_serials:
            assert result >= 0
        outcomes.add((result,pool[0].destination_x!=m.target))
        trace.invoke((0x17ed,0xeec),[m.previous,m.target,m.special],result)
        trace.expect(0,bytes(pool),ptr);trace.expect(0x20be,bytes(g.prod.upkeep))
        order=(-1,6,80,101,107,111,200,201,204,212,215,89)[case]
        site=order-100
        if 0<=site<40:
            s=g.inv.sites[site]
            s.x,s.y=34,57
            c.ruins[site].explored=k%3==0
            trace.write(0x7ec6+28*site,words([34,57]))
            trace.write(0x42+2*(57*109+34),words([0x8000 if c.ruins[site].explored else 0]),VERSIONS[ed][4])
            g.seer,g.oracle=k%5==0,k%3==2
            trace.write(0x2478,words((g.seer,g.oracle)))
        elif order>80:
            alias=(0x7ec6+28*site)&65535
            xx,yy=(20,133) if k%2 else (2900,173)
            struct.pack_into("<HH",data,alias,xx,yy);trace.write(alias,words([xx,yy]))
            loc=(0x42+2*xx+218*yy)&65535
            value=0x8000 if k%3!=0 else 0
            if 0x42<=loc<0x42+ct.sizeof(tiles): tiles[(loc-0x42)//2]=value
            struct.pack_into("<H",map_segment,loc,value);trace.write(loc,words([value]),VERSIONS[ed][4])
            if order>=200:
                state=1 if k%4 else 3
                if order<214: g.inv.items[order-200].location=state
                itemloc=(0xa24+order*30)&65535
                data[itemloc]=state;trace.write(itemloc,bytes([state]))
        answer=lib.w1_retail_march_order_expired(ct.byref(g),ct.byref(c.ai),order,ct.byref(memory))
        trace.invoke((0xd88,0x1751),[order],answer)
    trace.execute(dosbox,research,ed)
    assert (1,True) in outcomes and (0,True) in outcomes and (0,False) in outcomes
    print(f"{ed}: 156 original group reassignments and 156 expiry decisions matched, {len(trace.checks)} checks")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    parser.add_argument("--w1new",type=Path)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for ed in ([args.edition] if args.edition else EDITIONS):
        compare_scans(lib,ed,args.research.resolve(),args.dosbox.resolve())
        sweeps(lib,ed,args.research.resolve(),args.dosbox.resolve())
        if ed=="retail-2.10":
            retail_reassignments(lib,args.research.resolve(),args.dosbox.resolve())
            retail_item_orders(lib,args.research.resolve(),args.dosbox.resolve())
        if args.w1new:
            with tempfile.TemporaryDirectory() as directory:
                compare_computer_handoff(lib,ed,args.research.resolve(),args.dosbox.resolve(),
                                         args.w1new.resolve(),Path(directory),march_to_cities)
