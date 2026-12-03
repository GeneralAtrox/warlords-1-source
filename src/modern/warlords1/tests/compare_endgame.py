"""Compare round outcomes and the keyboard's Winning report with each original DOS edition."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from compare_armies import Army, I, VERSIONS
from compare_city_orders import address
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_recruitment import LAYOUT as HERO
from compare_saves import SavedGame, mirror
from compare_turns import Ending
from keystone import Ks, KS_ARCH_X86, KS_MODE_16


def hook(trace, target, asm):
    b=bytes(Ks(KS_ARCH_X86,KS_MODE_16).asm(asm)[0])
    trace.command(1,*address(target),len(b),b)


def original_winning(trace,ed):
    demo=ed=="demo-1.02"
    for draw in (("1000:5c1c","1fb6:6b48","1fb6:8744","1000:4086","1fb6:6c00") if demo else
                 ("16c7:0150","2d3c:0000","2e41:0b48","1312:2016","2d3c:00b8")):
        trace.command(1,*address(draw),4,bytes.fromhex("b8 01 00 cb"))
    hook(trace,"1fb6:87f2" if demo else "2e41:0bf6",
         "push bp; mov bp,sp; push bx; mov bx,[bp+6]; shl bx,1; mov ax,[bp+8]; mov [bx+0x660],ax; pop bx; pop bp; .byte 0xcb")
    return (0,0x29c6) if demo else (0x312,0x540), (0xfb6,0x5d2e) if demo else (0x1c5c,0xc)


def compare(lib,ed,research,dosbox):
    demo=ed=="demo-1.02"
    trace=Trace()
    key,dispatcher=original_winning(trace,ed)
    rng=random.Random(210102)
    for k in range(96):
        trace.group=f"{ed} Winning report {k}"
        g=SavedGame()
        for side in range(8):
            g.alive[side]=int((k+side)%5!=0)
            n=1200 if k%4==0 else 240 if k%4==1 else 32766
            struct.pack_into("<h",g.players,20*side+2,rng.randint(-n,n))
            g.income[side]=rng.randint(-n,n)
            g.prod.upkeep[side]=rng.randint(-n,n)
        for c in g.prod.cities:
            c.owner=rng.randrange(9)
            c.defense=rng.randint(-128,127) if k%7==0 else rng.randrange(11)
            c.income=rng.randint(-32000,32000) if k%4>1 else rng.randint(-20,150)
        trace.write(0x3a90 if demo else 0x4632,bytes(g.prod.cities))
        trace.write(0x17da if demo else 0x20de,bytes(g.players))
        trace.write(0x17ba if demo else 0x20be,bytes(g.prod.upkeep))
        trace.write(0x17ca if demo else 0x20ce,bytes(g.income))
        trace.write(0x1a1e if demo else 0x2322,bytes(g.alive))
        trace.write(0x958 if demo else 0xb8c,words([1]))
        trace.write(0x960 if demo else 0xb94,bytes(2))
        trace.command(10,*key,4,words([ord("w"),0]))
        command_segment=0x878e if demo else 0x92b8
        trace.expect(0xbc12,words([14]),command_segment)
        trace.invoke(dispatcher,[],1)
        scores=(I*8)()
        lib.w1_winning_scores(ct.byref(g),scores)
        trace.expect(0x660,bytes(scores))
        trace.expect(0xbc12,bytes(2),command_segment)
    trace.execute(dosbox,research,ed)
    print(f"{ed}: 96 original keyboard reports, all 768 side scores matched")


def outcomes(lib,ed,research,dosbox):
    demo=ed=="demo-1.02"
    trace=Trace()
    from compare_turns import branch
    # The no-survivor branch normally exits the DOS process. Return to the
    # comparison caller there after the farewell messages and all game writes.
    branch(trace,0 if demo else 0xb90,0xa24b if demo else 0x319,0xa30b if demo else 0x3e6)
    display="1000:4086" if demo else "1312:2016"
    formatter="2fac:75f0" if demo else "39e5:24c2"
    hook(trace,display,"push bp;mov bp,sp;push bx;mov bx,[0x660];mov ax,[bp+6];mov [bx+0x662],ax;add word ptr [0x660],2;pop bx;pop bp;.byte 0xcb")
    hook(trace,formatter,"push bp;mov bp,sp;mov ax,[bp+8];mov [0x610],ax;mov ax,[bp+10];mov [0x612],ax;mov ax,[bp+12];mov [0x614],ax;pop bp;.byte 0xcb")
    trace.command(1,*address("1000:d19c" if demo else "12ab:0048"),4,bytes.fromhex("b8 01 00 cb"))
    file=(research/ed/EDITIONS[ed][0]).read_bytes()
    ds=0x410f0 if demo else 0x47c00
    masks=((0xff,0xff,0xff),(0xff,0xff,0x80),(0xff,0x20,0x52),(0xff,0,0x34),
           (0xf0,0xff,0x09),(0xff,0xff,0),(0xf9,0x02,0x08),(0xd6,0x04,0x06))
    for i in range(96):
        g=SavedGame()
        units=(Army*12)()
        tiles=(ct.c_uint16*17004)()
        e=Ending()
        e.winner=-1
        g.prod.pool,g.prod.high,g.prod.tiles=units,8,tiles
        alive,human,has_city=masks[i%len(masks)]
        shift=i//len(masks)%8
        def rotated(mask,side):return (mask>>((side+shift)%8))&1
        for k in range(80):g.prod.cities[k].owner=15
        for j in range(8):
            g.alive[j],g.dip.human[j]=rotated(alive,j),rotated(human,j)
            g.prod.cities[j].owner=j if rotated(has_city,j) else 15
            u=units[j]
            u.x,u.y,u.type,u.owner,u.upkeep,u.serial=8+j,25+j,15,j,4,j
            g.prod.upkeep[j]=4
            g.inv.active[j]=1
            struct.pack_into("<h",g.players,20*j+2,100+j)
            item=g.inv.items[j]
            item.location,item.carrier=3,j
        g.inv.count=8
        g.war_over=int(i>=64)
        trace.group=f"{ed} end report {i} alive {alive:02x} human {human:02x}"
        mirror(trace.write,g,units,tiles,ed)
        trace.write(0xaaf0 if demo else 0xb8c4,words([8]))
        trace.write(0x17a6 if demo else 0xd1c2,bytes(2))
        if not demo:trace.write(0x2086,bytes(2))
        trace.write(0x660,bytes(64))
        trace.write(0x610,bytes(6))
        code=(0,0xa048) if demo else (0xb90,0x116)
        trace.invoke(code,[],1)
        continues=lib.w1_finish_war_round(demo,ct.byref(g),ct.byref(e))
        assert (continues==0)==(e.outcome==5)
        eliminated=sum(rotated(alive,j)*(1-int(g.alive[j]!=0)) for j in range(8))
        msg=0x662+eliminated*2
        messages=[]
        if e.outcome==5:
            messages=[0x2bcd,0x2bf1,0x2c16] if demo else [0x34ab,0x34cf,0x34f4]
        elif e.outcome==2:
            messages=[0x2c34,0x2c5a,0x2c82] if demo else [0x3512,0x3538,0x355c,0x357a,0x359c]
        elif e.outcome==1:
            messages=[0x9cd0,0x2cbb,0x2cdb] if demo else [0xa9de,0x35de,0x35fe]
            names=0x737e if demo else 0x7eac
            side_ptr=struct.unpack_from("<H",file,ds+names+2*e.winner)[0]
            trace.expect(0x610,words([0x2c9e if demo else 0x35c1,e.winner+1,side_ptr]))
        trace.expect(0x660,words([2*(eliminated+len(messages))]))
        if messages:trace.expect(msg,words(messages))
        if not demo:trace.expect(0x2086,words([e.observe]))
        trace.expect(0xaaf0 if demo else 0xb8c4,words([g.inv.count]))
        mirror(trace.expect,g,units,tiles,ed)
    trace.execute(dosbox,research,ed)
    print(f"{ed}: 96 original round outcomes and {len(trace.checks)} state/message checks")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for s in ("library","research","dosbox"): p.add_argument(s,type=Path)
    p.add_argument("--edition",choices=EDITIONS)
    args=p.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for ed in ([args.edition] if args.edition else EDITIONS):
        compare(lib,ed,args.research.resolve(),args.dosbox.resolve())
        outcomes(lib,ed,args.research.resolve(),args.dosbox.resolve())
