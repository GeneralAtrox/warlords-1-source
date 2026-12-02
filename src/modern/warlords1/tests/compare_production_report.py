"""Run original production reporting, recording its four display calls without graphics."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_armies import Army, I, VERSIONS
from compare_gameplay import Trace, words
from compare_production import LAYOUT, Production
from compare_dos import EDITIONS

C = ct.c_char_p
Callback = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_int, I, I, C)
class Report(ct.Structure):
    _fields_ = [("units", C * 16), ("blocked", C), ("port_full", C), ("city_full", C), ("made", C), ("to", C),
                ("selected", I), ("display", Callback), ("context", ct.c_void_p)]

INFO = {
    "retail-2.10": ((0x1f0e,0xad8), (0x1b32,0x632), (0x1f0e,0xfe6), 0x44c00, 0x44f2, 0xa352,
                    (0x744e,0x7487,0x74af,0x74d2,0x74aa), ((0x6c7,0x150),(0x1e41,0x32c),(0x6c7,0x1ec),(0x312,0x2016))),
    "demo-1.02": ((0xfb6,0x931c), (0xfb6,0x57e4), (0xfb6,0x9810), 0x3f8f0, 0x398a, 0x954a,
                  (0x68ca,0x6903,0x692b,0x694e,0x6926), ((0,0x5c1c),(0xfb6,0x7f28),(0,0x5cb8),(0,0x4086))),
}

def replay(lib, edition, research, dosbox):
    entry, formatter, cancel, ds, unit_table, selected, text_addrs, graphics = INFO[edition]
    _, _, cities, serials, port_seg, _, _, group = LAYOUT[edition]
    map_seg, army_seg, high, player, upkeep = VERSIONS[edition][4:9]
    raw = (research / edition / EDITIONS[edition][0]).read_bytes()
    data = raw[16 * struct.unpack_from("<H", raw, 8)[0] + ds:]
    def string(off):
        return data[off:data.index(0, off)]
    report = Report()
    for i in range(16):
        report.units[i] = string(struct.unpack_from("<H", data, unit_table + 2*i)[0])
    messages = [string(a) for a in text_addrs]
    if not all(m.startswith(b"%s") for m in messages[:3]): raise ValueError("Unknown city message layout")
    report.blocked, report.port_full, report.city_full = [m[2:] for m in messages[:3]]
    report.made, report.to = messages[3:]
    report.selected = 2
    trace, events = Trace(), []
    def record(context, action, city, flag, message):
        events.extend((action, cities + 100*city if action==1 else 0x500 if action==3 else 0, flag))
    report.display = Callback(record)
    asm = Ks(KS_ARCH_X86, KS_MODE_16)
    for action, address in enumerate(graphics):
        arg = "mov ax,[bp+6]" if action in (0,1,3) else "xor ax,ax"
        flag = "mov ax,[bp+8]" if action in (0,1) else "xor ax,ax"
        code = f"""push bp
mov bp,sp
push bx
mov bx,[0x1600]
mov word ptr [bx+0x1602],{action}
{arg}
mov [bx+0x1604],ax
{flag}
mov [bx+0x1606],ax
add word ptr [0x1600],6
pop bx
pop bp
mov ax,1
.byte 0xcb"""
        hook = bytes(asm.asm(code)[0])
        trace.command(1, *address, len(hook), hook)
    trace.write(cities+4, b"Alpha\0")
    for num in (0,1,2,3,4,10,11,12,13,21,22,23,99,100,111,1012,32767,-1,-12,-100):
        for unit_type in range(16):
            out = ct.create_string_buffer(120)
            trace.group = f"army name {num} type {unit_type}"
            trace.write(0x500, bytes(out))
            result = lib.w1_format_army_name(num,b"Alpha",unit_type, report.units,out,len(out))
            trace.invoke(formatter,(num,0,unit_type,0x500),result)
            trace.expect(0x500, bytes(out))
    for case in range(96):
        mode = case % 12
        world, pool = Production(), (Army * 2000)()
        tiles = (ct.c_uint16 * (109*156))()
        world.pool, world.tiles = pool, tiles
        world.player = 1
        for unit in pool:
            unit.x = unit.y = unit.owner = unit.destination_y = -1
        for i,c in enumerate(world.cities):
            c.x,c.y = 5 + 8*(i%10), 6 + 12*(i//10)
            c.name[:]=f"City-{i}".encode().ljust(20,b"\0")
            c.owner = 1
        city = world.cities[1]
        city.type = 5 if mode in (1,2,3) else case % 5
        city.remaining = 0 if mode == 4 else 3 if mode == 5 else 1
        city.elapsed = 255
        if mode == 6: city.owner = 0
        if mode == 7:
            city.vector,city.vx,city.vy=1,world.cities[2].x,world.cities[2].y
        world.cities[2].vector=1
        city.port=0; world.dx[0],world.dy[0]=0,-1
        count = {1:1,2:8,8:32,9:24,10:8}.get(mode,0)
        for i in range(count):
            pool[i].x = city.x + ((i//8)%2)
            pool[i].y = city.y + (i//16) - (1 if mode in (1,2) else 0)
            pool[i].owner,pool[i].type = 1,i%16
        world.high=count
        if mode == 2: tiles[(city.y-1)*109+city.x] = 1<<7
        world.serials[1][city.type]=case+1
        trace.group = f"production report {case}, mode {mode}"
        trace.write(cities,bytes(world.cities))
        trace.write(serials,bytes(world.serials))
        trace.write(upkeep,bytes(world.upkeep))
        trace.write(high,words((count,)))
        trace.write(player,words((1,)))
        trace.write(selected,words((report.selected,)))
        trace.write(0,bytes(world.dx)+bytes(world.dy),port_seg)
        trace.write(group,bytes(32))
        trace.write(0,bytes(pool),army_seg)
        trace.write(0x42,bytes(tiles),map_seg)
        out=ct.create_string_buffer(120)
        trace.write(0x500,bytes(out))
        trace.write(0x1600,bytes(100))
        events.clear()
        result=lib.w1_report_city_production(int(edition.startswith("demo")),ct.byref(world),ct.byref(report),1,out,len(out))
        trace.invoke(entry,(1,0x500),result)
        trace.expect(0x500,bytes(out))
        trace.expect(0x1600,words((2*len(events),*events)))
        trace.expect(cities,bytes(world.cities))
        trace.expect(serials,bytes(world.serials))
        trace.expect(upkeep,bytes(world.upkeep))
        trace.expect(high,words((world.high,)))
        trace.expect(0,bytes(pool),army_seg)
        trace.expect(0x42,bytes(tiles),map_seg)
        trace.expect_pool_pointers(group,army_seg,[ct.addressof(p.contents)-ct.addressof(pool) if p else None for p in world.found])
    trace.execute(dosbox,research,edition)
    print(f"{edition}: 320 army names and 96 production reports passed {len(trace.checks)} comparisons")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    lib.w1_format_army_name.argtypes = (I,C,I,ct.POINTER(C),C,ct.c_size_t)
    lib.w1_format_army_name.restype = I
    lib.w1_report_city_production.argtypes = (ct.c_int,ct.POINTER(Production),ct.POINTER(Report),I,C,ct.c_size_t)
    lib.w1_report_city_production.restype = I
    for edition in INFO:
        replay(lib,edition,args.research.resolve(),args.dosbox.resolve())

if __name__ == "__main__":
    main()
