"""Compare the retail Stack report, edited selection and ensuing movement with original DOS."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, I, VERSIONS
from compare_army_cycle import Cycle
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_player_orders import Orders, Rules
from compare_saves import SavedGame, LAYOUT
from compare_turns import setup_trace
from compare_world_start import Setup, extract


class Stack(ct.Structure):
    _fields_ = [(name,I*8) for name in ("slots","strength","bonus")] + [
        ("kind",ct.c_uint8*8),("checked",ct.c_uint8),("count",ct.c_uint8)]


def install(trace, image, base):
    setup_trace(trace, "retail-2.10", base, image)
    # Restore the button dispatcher's real close callback, which switches away
    # from the stack's descriptor. Draw operations have no video window here.
    start = struct.unpack_from("<H",image,8)[0]*16+0x3120+0x23b8
    trace.command(1,0x312,0x23b8,4,image[start:start+4])
    for a in ("3552:000c","17f0:04c6","169c:004c","1888:0fca","1312:0ed8",
              "34ef:00ac","3587:020e","34b7:0370","17f0:0486"):
        trace.command(1,*address(a),4,bytes.fromhex("b8 01 00 cb"))
    # Existing draw arguments supply the strength, movement, category text and
    # hero command bonus. Retain values by row for comparison after the call.
    save = "push bp;mov bp,sp;push ax;push dx;push bx;"
    row = "mov ax,[bp+8];sub ax,18;js done;xor dx,dx;mov bx,15;div bx;cmp ax,8;jae done;shl ax,1;mov bx,ax;"
    ret = "done:pop bx;pop dx;pop ax;pop bp;.byte 0xcb"
    hook(trace,"3587:0138",save+"cmp word ptr [bp+6],0xd2;jne done;"+row+"mov ax,[bp+10];mov [bx+0x760],ax;"+ret)
    hook(trace,"3587:01a4",save+row+"mov ax,[bp+10];cmp word ptr [bp+6],0xda;jne moves;mov [bx+0x770],ax;jmp done;"
         "moves:cmp word ptr [bp+6],0x102;jne strength;mov [bx+0x780],ax;jmp done;"
         "strength:cmp word ptr [bp+6],0x12a;jne done;mov [bx+0x790],ax;"+ret)
    trace.write(0xb8c,words([1]))
    trace.write(0x2a04,bytes(2))
    trace.write(0xb94,bytes(2))


def check_demo(a):
    ed = "demo-1.02"
    image = (a.research/ed/EDITIONS[ed][0]).read_bytes()
    load,save,filename,slot,label,segment,_,_,ds = LAYOUT[ed]
    original = a.demo_base.read_bytes()
    t=Trace()
    t.capture("pool",segment,2);t.execute(a.dosbox,a.research,ed)
    relocation = int.from_bytes(t.captures["pool"],"little")-struct.unpack_from("<H",image,ds+segment)[0]
    results=[]
    for sequence, name in ((b"nn","WITHOUT.SAV"),(b"nmn","WITHM.SAV")):
        t=Trace()
        *_,keyboard=setup_trace(t,ed,relocation,image)
        t.write(filename,b"BASE.SAV\0");t.invoke(load,[],1)
        t.write(0x958,words([1]));t.write(0x20c8,bytes(2));t.write(0x960,bytes(2))
        for k in sequence: event(t,keyboard,[k,0])
        t.expect(0x960,bytes(2))
        t.write(label,original[:16]);t.write(slot,words([0]));t.write(filename,name.encode()+b"\0")
        t.invoke(save,[],1)
        result=t.execute(a.dosbox,a.research,ed,files={"BASE.SAV":original},output_files=[name])[name]
        (a.output/name).write_bytes(result)
        results.append((a.demo_base,result,71,sequence))
    assert results[0][1]==results[1][1]
    if a.windows and a.demo_pictures:
        import win32con, win32gui
        from replay_board_saves import replay
        table=a.output/"DEMO.DAT"
        table.write_bytes(extract(a.research/ed/EDITIONS[ed][0])[1])
        def play(window,i):
            for key in results[i][3]: win32gui.SendMessage(window,win32con.WM_CHAR,key,0)
        replay(a.windows,a.dos,table,a.demo_pictures,a.dosbox,results,play)
    print("Demo M did not open a report or change either original save.")


def compare(a):
    ed = "retail-2.10"
    work = a.output
    work.mkdir(parents=True,exist_ok=True)
    lib = ct.CDLL(str(a.library))
    files = {"BASE.SAV":a.base.read_bytes()}
    binary = a.research/ed/EDITIONS[ed][0]
    source = binary.read_bytes()
    data = extract(binary)[1]
    table = work/"SCEN.DAT"
    table.write_bytes(data)
    rules = Rules.from_buffer_copy(data,data.index(b"W1MOVE1\0")+8)
    load, save, filename, slot, label, seg, _, high, ds = LAYOUT[ed]
    real = Trace()
    real.capture("segment",seg,2)
    real.execute(a.dosbox,a.research,ed)
    relocation = int.from_bytes(real.captures["segment"],"little")-struct.unpack_from("<H",source,ds+seg)[0]
    kind_labels = struct.unpack_from("<5H",source,ds+0x44e8)
    g, units, tiles, setup = SavedGame(), (Army*2000)(), (ct.c_uint16*17004)(), Setup()
    g.prod.pool, g.prod.tiles = units, tiles
    assert lib.w1_test_read_tables(bytes(table),ct.byref(ct.c_int()),ct.byref(g),ct.byref(setup))
    assert lib.w1_test_load(bytes(a.base),0,ct.byref(g))
    # Find a real multi-unit group reached by the N key after a fresh load.
    o, cycle, seed = Orders(), Cycle(), ct.c_uint32(71)
    lib.w1_open_player_orders(ct.byref(o),0,ct.byref(g),ct.byref(rules),ct.byref(seed))
    for n in range(1,g.prod.high+1):
        lib.w1_next_group(ct.byref(o),ct.byref(cycle))
        if o.selection.group: break
    assert o.selection.group
    x, y = g.view.x, g.view.y
    # The expected direction must demonstrably move the troop through the
    # original caller. Pick an adjacent empty non-city land square it can enter.
    for direction,(dx,dy) in enumerate(((0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1))):
        if not (0<=x+dx<109 and 0<=y+dy<156): continue
        tile=tiles[(y+dy)*109+x+dx]
        terrain=rules.terrain[tile&127]
        if not tile&0x800 and terrain not in (1,2,3,10) and g.costs[terrain]<=g.moves: break
    else: raise ValueError("No adjacent destination accessible to the selected group")
    number=b"89632147"[direction]
    real_sequences=[([],False),([0],True),([1],True),([0,1],False),([0,0],True)]
    # Add all eight-unit masks with a held battle item, command item, flyer,
    # dragon and equal-ranked units. These are separate constructed fixtures.
    assert lib.w1_test_load(bytes(a.base),0,ct.byref(g))
    g.prod.high=8
    for i,t in enumerate((2,8,15,9,12,14,8,15)):
        u=units[i]
        u.x,u.y,u.type,u.owner,u.serial,u.strength,u.flags,u.moves=x,y,t,g.prod.player,i,i+2,1,17-i
        u.secondary_flags=0
    for j,item in enumerate(g.inv.items):
        item.location=0
        if j<3:
            item.location,item.carrier,item.effect,item.value=3,(2 if j<2 else 7),(1 if j==0 else 2),(5,3,2)[j]
    g.view.x,g.view.y=x,y
    lib.w1_center_viewport(ct.byref(g.view))
    synthetic=work/"EIGHT.SAV"
    assert lib.w1_test_save(bytes(synthetic),0,ct.byref(g))
    files[synthetic.name]=synthetic.read_bytes()
    cases=[]
    settings=[(a.base,sequence,move,None) for sequence,move in real_sequences]
    settings += [(synthetic,[i for i in range(8) if not mask&(1<<i)],False,mask) for mask in range(256)]
    observed_types=set()
    snapshots=0
    for offset in range(0,len(settings),32):
        t=Trace()
        install(t,source,relocation)
        outputs={}
        for k,(initial,toggles,move,mask) in enumerate(settings[offset:offset+32],offset):
            t.group=f"case {k}, checked mask {mask}"
            # A new session clears the transient cycle origin, slot list, hero and group.
            t.write(0x37ae,bytes(4))
            t.write(0xb2b6,bytes(36))
            t.write(0xb2e2,bytes(4))
            t.write(0x377c,bytes(2))
            t.write(0xb94,bytes(2))
            t.write(filename,(synthetic.name if mask is not None else "BASE.SAV").encode()+b"\0")
            t.invoke(load,[],1)
            assert lib.w1_test_load(bytes(initial),0,ct.byref(g))
            cycle, o, report = Cycle(), Orders(), Stack()
            lib.w1_open_player_orders(ct.byref(o),0,ct.byref(g),ct.byref(rules),ct.byref(seed))
            if mask is None:
                for _ in range(n):
                    event(t,address("1312:0540"),[ord("n"),0])
                    lib.w1_next_group(ct.byref(o),ct.byref(cycle))
            else:
                # Original map selector with group modifier.
                t.write(0x4516,words([-1,-1]))
                t.invoke(address("2b32:036a"),[1],1)
                assert lib.w1_select_player_tile(ct.byref(o),x,y,1)
            assert lib.w1_open_stack_report(ct.byref(o),ct.byref(report))
            t.write(0x760,bytes(64))
            event(t,address("1312:0540"),[ord("m"),0])
            t.expect(0xb94,words([1]))
            t.expect(0xa85a,bytes(report.slots))
            for row in range(report.count):
                unit=units[report.slots[row]]
                t.expect(0x1558+(row+2)*22+2,words([14 if report.checked & (1<<row) else 16]))
                t.expect(0x760+row*2,words([kind_labels[report.kind[row]]]))
                t.expect(0x770+row*2,words([report.bonus[row]]))
                t.expect(0x780+row*2,words([unit.moves]))
                t.expect(0x790+row*2,words([report.strength[row]]))
                observed_types.add(report.kind[row])
            for row in toggles:
                event(t,address("1312:11e0"),[59+row])
                assert lib.w1_toggle_stack_member(ct.byref(report),row)
            event(t,address("1312:11e0"),[58])
            lib.w1_apply_stack_report(ct.byref(o),ct.byref(report))
            def ptr(a): return ct.addressof(a.contents)-ct.addressof(units) if a else None
            t.expect_pool_pointers(0xb2e2,seg,[ptr(o.selection.leader)])
            t.expect_pool_pointers(0xb2ba,seg,[ptr(p) for p in o.selection.slot])
            t.expect_pool_pointers(0xb2b6,seg,[ptr(o.hero)])
            t.expect(0x377c,words([o.selection.group]))
            t.expect(0xb716,words([g.moves]))
            t.expect(0xcfa8,bytes(g.costs))
            t.expect(0xad5e,words([g.group_count]))
            if move:
                assert bool(o.selection.leader) and lib.w1_step_player_army(ct.byref(o),direction)
                t.invoke(address("1cdf:02d2"),[direction,1],1)
            t.expect(0,ct.string_at(units,g.prod.high*24),seg)
            if mask is None:
                name=f"R{k}.SAV"
                t.write(label,files["BASE.SAV"][:16]);t.write(slot,words([0]));t.write(filename,name.encode()+b"\0")
                t.invoke(save,[],1)
                assert lib.w1_test_save(bytes(work/"NATIVE.SAV"),0,ct.byref(g))
                outputs[name]=(work/"NATIVE.SAV").read_bytes()
            snapshots+=1
        observed=t.execute(a.dosbox,a.research,ed,files=files,output_files=outputs)
        for name,expected in outputs.items():
            assert expected==observed[name],name
            (work/name).write_bytes(observed[name])
    assert observed_types==set(range(5))
    if a.windows:
        import win32con
        import win32gui
        from check_board_window import click
        from replay_board_saves import replay
        for i,(keys,move) in enumerate(real_sequences):
            inputs=b"n"*n+b"m"+bytes(49+k for k in keys)+b"\r"+(bytes([number]) if move else b"")
            cases.append((a.base,(work/f"R{i}.SAV").read_bytes(),71,inputs))
        def play(window,index):
            for _ in range(n): click(window,388,125)
            click(window,320,172)
            for row in real_sequences[index][0]: click(window,40,29+15*row)
            click(window,300,148)
            if real_sequences[index][1]:
                win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_NUMPAD0+number-48,0)
        replay(a.windows,a.dos,table,a.pictures,a.dosbox,cases,play)
    print(f"Retail Stack: {snapshots} original dialogs, all 256 eight-unit subsets, all five bonus types, and five complete saves matched.")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ("library","research","dosbox","base","output"):
        parser.add_argument(k,type=lambda v:Path(v).resolve())
    for k in ("windows","dos","pictures","demo-base","demo-pictures"):parser.add_argument("--"+k,type=lambda v:Path(v).resolve())
    a=parser.parse_args()
    if any((a.windows,a.dos,a.pictures)) and not all((a.windows,a.dos,a.pictures)):
        parser.error("Supply both graphical builds and the original pictures together.")
    compare(a)
    if a.demo_base: check_demo(a)
