"""Check human Search, first gifts, advice choice events and the original message arguments."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, I, VERSIONS
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words, LAYOUT as GAME
from compare_inventory import LAYOUT as ITEMS
from compare_player_orders import Orders, Rules
from compare_player_search import Search, set_army_pointer
from compare_recruitment import LAYOUT as HERO
from compare_ruin_encounters import original_search
from compare_saves import SavedGame, mirror, LAYOUT as SAVES
from compare_world_start import extract
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


class Advice(ct.Structure):
    _fields_ = [("mode",ct.c_int)]+[(s,I) for s in
        ("row","gift","site","item","guardian","contents","location","city","side")]


def event(trace, ed, button):
    trace.command(10,*HERO[ed][3],2,words([button]))


def cursor(ed):
    return 0x9aa if ed=="demo-1.02" else 0xba2


def capture_report(trace, demo):
    # Each invocation records the format pointer and up to two arguments.
    # Keep display calls separate, so location zero's unprinted second line is tested.
    for target, count, first, n in (
        ("2fac:75f0" if demo else "39e5:24c2",0x660,0x662,3),
        ("1000:4086" if demo else "1312:2016",0x694,0x696,1)):
        start = 8 if n==3 else 6
        code=f"push bp; mov bp,sp; push bx; mov bx,[{count}];"
        for i in range(n):
            code+=f"mov ax,[bp+{start+2*i}]; mov [bx+{first+2*i}],ax;"
        code+=f"add word ptr [{count}],{n*2}; pop bx; pop bp; .byte 0xcb"
        hook=bytes(Ks(KS_ARCH_X86,KS_MODE_16).asm(code)[0])
        trace.command(1,*address(target),len(hook),hook)


def compare(lib,ed,research,dosbox):
    demo=ed=="demo-1.02"
    file=research/ed/EDITIONS[ed][0]
    image=file.read_bytes()
    ds=SAVES[ed][-1]
    def ptr(table, i):
        return struct.unpack_from("<H",image,ds+table+2*i)[0]
    _,tables=extract(file)
    rules=Rules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    tileid=next(i for i,t in enumerate(rules.terrain) if t==11)
    _,aseg,_,_,_,group,_,active,slots,_=VERSIONS[ed][4:]
    _,_,items,sites,count,ids,names,*_=ITEMS[ed]
    formats=0xb2e if demo else 0
    heroes=0xa546 if demo else 0xb2b6
    mode=0xa5b2 if demo else 0xb32c
    trace=Trace()
    search=original_search(trace,ed)
    capture_report(trace,demo)
    for i in range(160):
        g,o,initial,a=SavedGame(),Orders(),Search(),Advice()
        units=(Army*5)()
        tiles=(ct.c_uint16*(109*156))()
        seed=ct.c_uint32(i*17739+6)
        side,site=(i//3)%8,(1,7,16)[i%3]
        g.prod.player,g.prod.high,g.prod.tiles,g.prod.pool=side,5,tiles,units
        g.seer,g.oracle=(i//7)%2,(i//3)%2
        o.game,o.rules,o.rng,o.edition=ct.pointer(g),ct.pointer(rules),ct.pointer(seed),demo
        g.army_offset=ct.sizeof(Army)
        unit=units[1]
        for k,u in enumerate(units):
            u.owner,u.type,u.x,u.y,u.moves=side,15,35+k,45+k,17
        unit.x,unit.y,unit.moves=23,46,1+i%20
        for k,c in enumerate(g.prod.cities):
            c.x,c.y,c.owner=3+(k//8)*9,1+(k%11)*11,(k%8 if k%4 else 15)
        # Deliberate ties at the last two city positions exercise the descending scan.
        g.prod.cities[78].x=g.prod.cities[79].x=46
        g.prod.cities[78].y=g.prod.cities[79].y=52
        for k,r in enumerate(g.inv.sites):
            r.x,r.y,r.type=5+k,23,k%9
            r.reserved[0],r.reserved[1]=k%14,(i+k)%10
            tiles[r.y*109+r.x]=0x8000 if (i+k)%3==0 else 0
        g.inv.sites[site].x,g.inv.sites[site].y,g.inv.sites[site].type=unit.x,unit.y,2
        tiles[unit.y*109+unit.x]=tileid
        for k,t in enumerate(g.inv.items):
            t.x,t.y,t.carrier=46,52,(k+1)%5
            t.location=(i//4+k)%5
        o.selection.leader=o.hero=ct.pointer(unit)
        o.selection.group=i%2
        g.moves=o.selection.moves=1+i%23
        trace.group=f"{ed} advice {i}"
        mirror(trace.write,g,units,tiles,ed)
        trace.write(EDITIONS[ed][-1],bytes(seed))
        trace.write(group,words([o.selection.group]))
        set_army_pointer(trace,aseg,active,1)
        set_army_pointer(trace,aseg,heroes,1)
        for k in range(8): set_army_pointer(trace,aseg,slots+4*k,None)
        trace.write(0x660,bytes(80))
        trace.invoke(search,[],1)
        assert lib.w1_search_player_tile(ct.byref(o),ct.byref(initial))==4 and initial.site==site
        assert lib.w1_visit_seer(ct.byref(o),ct.byref(a),site)
        action=i%8
        if action==0:
            event(trace,ed,8)
        else:
            item=action in (1,2,3,4)
            listfn=lib.w1_list_advice_items if item else lib.w1_list_advice_sites
            assert listfn(ct.byref(o),ct.byref(a))
            event(trace,ed,9 if item else 10)
            seen=g.inv.objects
            trace.expect(mode,words([a.mode]))
            trace.expect(count,words([seen.count]))
            trace.expect(ids,bytes(seen.ids)[:2*seen.count])
            trace.expect(names,words((items+30*k if item else sites+28*k+4) for k in range(seen.count)))
            if action==7:
                event(trace,ed,22)
            else:
                a.row=(i//2+i%7)%seen.count
                trace.write(cursor(ed),words([a.row]))
                trace.write(0x660,bytes(80))
                event(trace,ed,21)
                assert lib.w1_choose_advice(ct.byref(o),ct.byref(a))
                if item:
                    pointers=[(0x7cef-formats,items+30*a.item)]
                    location=a.location
                    emitted=1
                    if location==0: pointers.append((0x7d07-formats,))
                    elif location==2:
                        pointers.append((0x7d77-formats,sites+28*a.site+4))
                        emitted+=1
                    elif location in (1,3):
                        name=ptr(0x737e if demo else 0x7eac,a.side)
                        city=GAME[ed]["cities"]+100*a.city+4
                        pointers.append((0x7d2c-formats,city,name) if location==3 else (0x7d4e-formats,name,city))
                        emitted+=1
                    else: emitted+=1
                else:
                    guardian=a.guardian
                    pointers=[(0x7c94-formats,) if guardian==0 else (0x7cad-formats,) if guardian<0 else
                              (0x7ccb-formats,ptr(0x1b2a if demo else 0x242e,guardian))]
                    pointers.append((0x7ce4-formats,ptr(0x7154 if demo else 0x7c82,a.contents)))
                    if a.contents==4: pointers.append((0x7ce7-formats,items+30*a.item))
                    emitted=len(pointers)
                trace.expect(0x660,words([6*len(pointers)]))
                for j,row in enumerate(pointers): trace.expect(0x662+6*j,words(row))
                trace.expect(0x694,words([emitted*2]))
                if item and a.location==4: trace.expect(0x698,words([0x7d82-formats]))
        trace.expect(EDITIONS[ed][-1],bytes(seed))
        mirror(trace.expect,g,units,tiles,ed)
    trace.execute(dosbox,research,ed)
    print(f"{ed}: 160 connected Search/advice choices and {len(trace.checks)} original checks")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for s in ("library","research","dosbox"): p.add_argument(s,type=Path)
    p.add_argument("--edition",choices=EDITIONS)
    args=p.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for ed in ([args.edition] if args.edition else EDITIONS):
        compare(lib,ed,args.research.resolve(),args.dosbox.resolve())
