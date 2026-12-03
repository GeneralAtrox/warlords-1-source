"""Replay Alt+E at consecutive saved Illuria positions and compare every byte after each handoff."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile
from keystone import Ks, KS_ARCH_X86, KS_MODE_16

from compare_armies import Army, VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import hardware
from compare_production_report import INFO, Report
from compare_recruitment import LAYOUT, Offer, Rules, setup_display
from compare_saves import LAYOUT as SAVES, SavedGame, mirror
from compare_world_start import Setup, extract


class Ending(ct.Structure):
    _fields_=[("outcome",ct.c_int),("winner",ct.c_int16),("eliminated",ct.c_uint8),
              ("observe",ct.c_uint8),("stop",ct.c_uint8),("demo_limit_shown",ct.c_uint8),
              ("eliminated_humans",ct.c_uint8),("show_demo_limit",ct.c_uint8),("timed_eliminations",ct.c_uint8),
              ("round_notice",ct.c_int)]


class Turns(ct.Structure):
    _fields_=[("edition",ct.c_int),("game",ct.POINTER(SavedGame)),("heroes",ct.POINTER(Rules)),
              ("rng",ct.POINTER(ct.c_uint32)),("offer",Offer),("phase",ct.c_int),("production",ct.c_void_p),("ending",Ending),("deliveries",ct.c_int16*3)]


class ProductionDialog(ct.Structure):
    _fields_ = [("report", Report), ("gold_message", ct.c_char_p), ("message", ct.c_char * 100),
                ("next_city", ct.c_int16), ("notice", ct.c_int), ("awaiting_order", ct.c_int),
                ("repeat_remaining", ct.c_int), ("resume_after_order", ct.c_int),
                ("map_cities", ct.c_int16 * 2), ("map_markers", ct.c_uint8 * 2), ("map_mark_count", ct.c_uint8)]


def branch(trace,seg,a,b):
    trace.command(1,seg,a,3,b"\xe9"+struct.pack("<h",b-a-3))


def setup_trace(trace,version,base,image,production_choices=False):
    demo=int(version=="demo-1.02")
    _,_,name_entry,_,_,_,_,_,_,_=LAYOUT[version]
    setup_display(trace,demo,base,name_entry)
    hardware(trace,demo)
    offset=struct.unpack_from("<H",image,8)[0]*16
    draw=(0,0x8f24) if demo else (0xa12,0x214)
    a=offset+16*draw[0]+draw[1]
    trace.command(1,*draw,4,image[a:a+4])
    if demo:
        seg,main,start,signal,opening,production,inputs,city_prompt,dispatch,loop,exit_ = (
            0,0x24ce,0x24d6,0x285d,0x26e8,0x2719,0x2765,0x2883,0x298c,0x2997,0x29c0)
        extra=[(0,0x6534),(0,0x7222),(0xfb6,0x5d2e),(0xfb6,0x976a)]
        report_seg, report_again,report_done=0xfb6,0x91c2,0x91ca
        key=(0,0x29c6)
    else:
        seg,main,start,signal,opening,production,inputs,city_prompt,dispatch,loop,exit_ = (
            0x312,0xe,0x16,0x3c7,0x252,0x283,0x2cf,0x3ed,0x506,0x511,0x53a)
        extra=[(0x6e8,0x858),(0x7f0,0x4c6),(0x1c5c,0xc),(0x1f0e,0xf0c)]
        report_seg, report_again,report_done=0x1f0e,0x934,0x93c
        key=(0x312,0x540)
    if production_choices:
        # Retain the original store of the selected city; replace the text renderer
        # and UI control lookup below the event dispatcher with synchronous returns.
        report_renderer = (0,0x428a) if demo else (0x312,0x2224)
        extra[-1] = report_renderer
        extra.extend([(0,0x4514),(0,0x6d62)] if demo else [(0x55c,0xe),(0x7f0,6)])
    for entry in extra+list(INFO[version][-1]):
        trace.command(1,*entry,4,b"\xb8\x01\0\xcb")
    if production_choices:
        # The production window receives a pointer to the original formatted string.
        # Copy it before the original unwinds its stack frame.
        export = bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm("""
            push bp; mov bp,sp; push si; push di; push es; push ds; pop es
            mov si,[bp+6]; mov di,0x600; cld
            copy_text: lodsb; stosb; or al,al; jne copy_text
            pop es; pop di; pop si; pop bp; mov ax,1; .byte 0xcb
        """)[0])
        for entry in [report_renderer, INFO[version][-1][-1]]:
            trace.command(1,*entry,len(export),export)
    # Re-enter the original frame at the end key check. A separate entry resumes
    # the actual human report test after any hero choice made by the test player.
    branch(trace,seg,opening,exit_)
    branch(trace,seg,inputs,city_prompt)
    branch(trace,seg,loop,exit_)
    if not production_choices:
        branch(trace,report_seg,report_done,report_again)
    trace.write(0xa0c8 if demo else 0xae30,words([1])) # an active game
    trace.write(0x960 if demo else 0xb94,bytes(2))
    return seg,main,start,signal,production,key


def enter(trace,seg,main,start,destination):
    # Keep the original prologue and epilogue, including preserved registers.
    code=b"\xc7\x46\xf2\x00\x00\xe9"+struct.pack("<h",destination-start-8)
    trace.command(1,seg,start,len(code),code)
    trace.command(10,seg,main,0)


def production_boundaries(lib, version, research, dosbox, image, base, initial, text, game, armies, tiles):
    """Compare original orders, warnings, and last-city behavior on controlled Illuria positions."""
    demo = int(version == "demo-1.02")
    start = (0xfb6,0x91ea) if demo else (0x1f0e,0x95c)
    cursor = 0x67e6 if demo else 0x737c
    trace = Trace()
    setup_trace(trace,version,base,image,production_choices=True)
    cases = {"stop vector":0x18, "repeat last two":0x19, "skip last":0x17, "cannot afford":0x17,
             "bulk insufficient":0x19, "port blocked":0x18, "port full":None, "city full":None}
    for case, action in cases.items():
        trace.group = case
        assert lib.w1_test_load(bytes(initial),demo,ct.byref(game))
        world = game.prod
        world.player, world.high = 2, 0
        for city in world.cities:
            city.remaining = 0
        index = 78 if case in ("repeat last two","skip last") else 7
        city = world.cities[index]
        city.owner, city.type, city.remaining, city.vector = 2, 0, 1, 0
        city.cost[0], city.unused26[10] = 10, 5
        if case in ("repeat last two","skip last","bulk insufficient"):
            last = world.cities[79]
            last.owner,last.type,last.remaining,last.vector,last.cost[0],last.unused26[10] = 2,0,1,0,0,5
        if case == "stop vector":
            city.vector,city.vx,city.vy = 1,world.cities[9].x,world.cities[9].y
        if case.startswith("port") or case == "city full":
            count = {"port blocked":1,"port full":8,"city full":32}[case]
            city.port = 0
            city.type = 5 if case.startswith("port") else 0
            world.high = count
            for i in range(count):
                x = city.x + (world.dx[0] if city.type == 5 else (i//8)%2)
                y = city.y + (world.dy[0] if city.type == 5 else i//16)
                side = 3 if case == "port blocked" else 2
                armies[i].owner,armies[i].x,armies[i].y = side,x,y
                tiles[y*109+x] = (tiles[y*109+x] & 0xf87f) | (side << 7)
            world.cities[2].vector = 1
        gold = 0 if case in ("cannot afford","bulk insufficient") else 48
        struct.pack_into("<h",game.players,2*20+2,gold)
        game.enhance[2] = int(not demo)
        mirror(trace.write,game,armies,tiles,version)
        trace.write(cursor,words([0]))
        trace.write(INFO[version][5],words([2]))
        trace.command(10,*start,0)
        dialog = ProductionDialog()
        assert lib.w1_open_production_dialog(ct.byref(dialog),text)
        dialog.report.selected = 2
        pending = lib.w1_begin_production_reports(ct.byref(dialog),demo,ct.byref(game))
        noticed, ordered = 0,0
        while pending:
            trace.expect(0x600,dialog.message + b"\0")
            if dialog.notice:
                noticed += 1
                pending = lib.w1_answer_production_report(ct.byref(dialog),demo,ct.byref(game),0x1a)
            else:
                assert ordered == 0 and action is not None, case
                ordered += 1
                trace.expect(INFO[version][5],words([dialog.report.selected]))
                trace.command(10,*LAYOUT[version][3],2,words([action]))
                pending = lib.w1_answer_production_report(ct.byref(dialog),demo,ct.byref(game),action)
        assert noticed == int(case in ("cannot afford","bulk insufficient","port blocked","port full","city full")), case
        assert ordered == int(action is not None and (case != "port blocked" or demo)), case
        trace.expect(cursor,words([dialog.next_city]))
        # Compare the complete unit pool, world map, all city records and treasury.
        army_seg, map_seg, high = SAVES[version][5:8]
        trace.expect(0,bytes(armies),army_seg)
        trace.expect(0x42,bytes(tiles),map_seg)
        trace.expect(high,words([world.high]))
        trace.expect(0x3a90 if demo else 0x4632,bytes(world.cities))
        trace.expect((0x17da if demo else 0x20de)+42,bytes(game.players[42:44]))
    trace.execute(dosbox,research,version)
    print(f"{version}: {len(cases)} original production and warning edge cases")

def boundaries(lib,version,research,dosbox,folder,initial,hero,image,base,g,army):
    """Check controls at the end of a round and at the computer strategy boundary."""
    demo=int(version=="demo-1.02")
    load,save,filename,slot,label,*_=SAVES[version]
    states=["eliminated hero","last surviving human","end of demo","computer phase",
            "domination accepted","domination declined","domination threshold"]
    if demo: states=states[:4]+["domination threshold"]
    for case in states:
        lib.w1_test_load(bytes(initial),demo,ct.byref(g))
        g.turn=39 if case=="end of demo" else 4
        g.prod.player=7
        g.surrender=1
        if case in ("eliminated hero","last surviving human"):
            for c in g.prod.cities:
                if c.owner==5 or (case=="last surviving human" and c.owner!=15): c.owner=7
            u=army[1]
            u.owner,u.type,u.serial,u.x,u.y,u.upkeep,u.strength=5,15,1,45,71,3,5
            g.prod.high=max(g.prod.high,2)
            g.inv.active[1]=1;g.inv.count+=1
        if case=="computer phase":
            g.dip.human[2]=g.dip.human[5]=0
            g.surrender=0
            for c in g.prod.cities: c.remaining=0
            city=next(c for c in g.prod.cities if c.owner==2)
            unit=next(i for i in range(10) if city.unused26[i])
            city.type,city.remaining=unit,1
        if case.startswith("domination"):
            g.surrender=0
            g.dip.human[:]=[0]*7+[1]
            for j,c in enumerate(g.prod.cities): c.owner=7 if j<(40 if case.endswith("threshold") else 48) else j%7
        # Persist the edited game setup and compare both loaders' downstream saves.
        inp=folder/"EDGE.SAV"
        lib.w1_test_save(bytes(inp),demo,ct.byref(g))
        t=Trace()
        seg,main,start,signal,reports,key=setup_trace(t,version,base,image)
        if not demo and case.startswith("domination"):
            for entry in [(0x1d3c,0x83a),(0,0x59c),(0x312,0x20d8)]:
                t.command(1,*entry,4,b"\xb8\x01\0\xcb")
            t.command(1,0x1a6,0x67c,4,b"\xb8\0\0\xcb")  # optional victory illustration
        if case=="last surviving human":
            t.command(1,*( (0,0xd19c) if demo else (0x2ab,0x48) ),4,b"\xb8\x01\0\xcb")
        # For mixed mode, return before calling the first eligible CPU. Its own
        # real side entry can then be executed independently through production.
        if case in ("computer phase","domination threshold"):
            branch(t,seg,0x25fe if demo else 0x15f,0x29c0 if demo else 0x53a)
        t.write(filename,b"EDGE.SAV\0");t.invoke(load,[],1)
        t.write(0x958 if demo else 0xb8c,words([1]))
        t.write(0x20c8 if demo else 0x2a04,bytes(2));t.write(0x960 if demo else 0xb94,bytes(2))
        seed=ct.c_uint32(9 if case=="computer phase" else 131)
        t.write(EDITIONS[version][-1],bytes(seed))
        t.command(10,*key,4,words([0x112,0]))
        enter(t,seg,main,start,signal)
        turns=Turns()
        lib.w1_open_turns(ct.byref(turns),demo,ct.byref(g),ct.byref(hero),ct.byref(seed))
        phase=lib.w1_end_human_turn(ct.byref(turns))
        if case in ("domination accepted","domination declined"):
            assert phase==2
            accept=int(case.endswith("accepted"))
            if accept:
                branch(t,0xb90,0x685,0x72a)  # after all gameplay writes, skip victory artwork
                t.command(10,0xb90,0x666,0)
            assert lib.w1_answer_surrender(ct.byref(turns),accept)==0
        elif phase==3:
            if case=="computer phase":
                assert g.prod.player==2
                # Pause the original after production, immediately before strategy.
                cpu=LAYOUT[version][5]
                strategy=(0xfb6,0x2748) if demo else (0x17ed,6)
                t.command(1,*strategy,4,b"\xb8\x01\0\xcb")
                t.invoke(cpu,[g.prod.player],1)
                count=sum(unit.owner==2 for unit in army[:g.prod.high])
                assert lib.w1_begin_computer_strategy(ct.byref(turns),None)==5
                assert turns.offer.recruit and sum(unit.owner==2 for unit in army[:g.prod.high])==count+2
            else: assert case=="domination threshold" and not g.surrender
        else:
            assert phase==0
            enter(t,seg,main,start,reports)
        t.group=case
        t.expect(EDITIONS[version][-1],bytes(seed))
        t.write(filename,b"EOUT.SAV\0");t.write(slot,bytes(2));t.write(label,bytes(g.name));t.invoke(save,[],1)
        result=t.execute(dosbox,research,version,files={"EDGE.SAV":inp.read_bytes()},output_files=["EOUT.SAV"])["EOUT.SAV"]
        expected=folder/"NEDGE.SAV"
        lib.w1_test_save(bytes(expected),demo,ct.byref(g))
        data=expected.read_bytes()
        if data!=result:
            at=next((i for i,(a,b) in enumerate(zip(data,result)) if a!=b),min(len(data),len(result)))
            raise AssertionError(f"{version} {case} at {at:#x}: native {data[at:at+10].hex()}, DOS {result[at:at+10].hex()}")
    print(f"{version}: {len(states)} additional original saves match for round limits, elimination and mixed control")


def compare(lib,version,research,dosbox,cli,folder):
    demo=int(version=="demo-1.02")
    file=research/version/EDITIONS[version][0]
    image=file.read_bytes()
    _,tables=extract(file)
    hero=Rules.from_buffer_copy(tables[tables.index(b"W1HERO1\0")+8:])
    ref=research.parent/"references"
    if demo:
        with zipfile.ZipFile(ref/"WARLRD.ZIP") as archive: original_map=archive.read("ILLURIA.MAP")
    else: original_map=(ref/"local-builds/retail-dos-2.10/ILLURIA.MAP").read_bytes()
    scenario=folder/"SCEN.DAT"
    scenario.write_bytes(tables)
    world_file=folder/"ILLURIA.MAP"
    world_file.write_bytes(original_map)
    fresh=folder/"BASE.SAV"
    with tempfile.TemporaryDirectory(dir=folder) as work:
        generated=Path(work)/"BASE.SAV"
        subprocess.run([str(cli),str(scenario),str(world_file),"71",str(generated),"--first-turn","0","human","Alaric"],
                       check=True,stdout=subprocess.DEVNULL)
        generated.replace(fresh)
    g,setup=SavedGame(),Setup()
    army=(Army*2000)()
    tiles=(ct.c_uint16*(109*156))()
    g.prod.pool,g.prod.tiles=army,tiles
    ed=ct.c_int()
    assert lib.w1_test_read_tables(bytes(scenario),ct.byref(ed),ct.byref(g),ct.byref(setup))
    assert lib.w1_test_load(bytes(fresh),demo,ct.byref(g))==1
    g.dip.human[:]=[1]*8
    g.alive[:]=[1]*8
    # Give each side a unit due at its capital using that city's actual roster.
    # A second producing city for side 2 exercises bulk repeat beyond the first.
    extra_city = next(c for c in g.prod.cities if c.owner == 15 and any(c.unused26[:5]))
    extra_city.owner = 2
    for c in g.prod.cities:
        if c.owner != 15:
            unit = next((i for i in range(10) if i != 5 and c.unused26[i]), None)
            if unit is not None:
                c.type,c.remaining=unit,1
    g.enhance[2] = int(not demo)
    struct.pack_into("<2h",g.players,10,1,1)
    for i in range(8): struct.pack_into("<h",g.players,20*i+2,1100)
    initial=folder/"START.SAV"
    assert lib.w1_test_save(bytes(initial),demo,ct.byref(g))==1
    load,save,filename,slot,label,*_=SAVES[version]
    trace=Trace()
    ptr=VERSIONS[version][5]
    trace.capture("army",ptr,2)
    trace.execute(dosbox,research,version)
    base=struct.unpack("<H",trace.captures["army"])[0]-struct.unpack_from("<H",image,SAVES[version][-1]+ptr)[0]
    trace=Trace()
    seg,main,start,signal,reports,key=setup_trace(trace,version,base,image,production_choices=True)
    seed=ct.c_uint32(71)
    trace.write(filename,b"START.SAV\0");trace.invoke(load,[],1)
    trace.write(EDITIONS[version][-1],bytes(seed))
    turns=Turns()
    lib.w1_open_turns(ct.byref(turns),demo,ct.byref(g),ct.byref(hero),ct.byref(seed))
    production = ProductionDialog()
    text_offset = tables.index(b"W1REPORT") + 10
    local_text = ct.create_string_buffer(bytes(tables[text_offset:text_offset+768]))
    assert lib.w1_open_production_dialog(ct.byref(production), local_text)
    turns.production = ct.addressof(production)
    production_choices = set()
    orders_given = 0
    outputs={}
    visited=[]
    hero_decisions=set()
    inputs=[]
    for count in range(18):
        trace.group=f"{version} handoff {count}, from round {g.turn} side {g.prod.player}"
        # Keyboard shortcut stores command 0x16. Execute that handler too.
        trace.write(0x958 if demo else 0xb8c,words([1]))
        trace.write(0x20c8 if demo else 0x2a04,bytes(2))
        trace.write(0x960 if demo else 0xb94,bytes(2))
        trace.command(10,*key,4,words([0x112,0]))
        trace.expect(0xbc12,words([0x16]),0x878e if demo else 0x92b8)
        enter(trace,seg,main,start,signal)
        phase=lib.w1_end_human_turn(ct.byref(turns))
        choices=[]
        if phase==1:
            if turns.offer.decision==1:
                answer=0x35 if count%2 else 0x36
                choices.append("hire" if answer==0x35 else "decline")
                hero_decisions.add(answer)
                trace.command(10,*LAYOUT[version][3],2,words([answer]))
                phase=lib.w1_turn_hero_input(ct.byref(turns),answer,None)
            if phase==1:
                hero_decisions.add(0x1e)
                name=b"Captain"+str(count).encode()
                choices.extend(("name",name.decode("ascii")))
                trace.write(LAYOUT[version][8],name+b"\0")
                trace.command(10,*LAYOUT[version][3],2,words([0x1e]))
                phase=lib.w1_turn_hero_input(ct.byref(turns),0x1e,name)
        enter(trace,seg,main,start,reports)
        while phase == 6:
            trace.expect(0x600, production.message + b"\0")
            if production.notice:
                choices.append("ok")
                phase = lib.w1_turn_production_input(ct.byref(turns), 0x1a)
                continue
            trace.expect(INFO[version][5], words([production.report.selected]))
            action = (0x17, 0x18, 0x19)[orders_given % 3]
            orders_given += 1
            choices.append({0x17:"repeat", 0x18:"stop", 0x19:"all"}[action])
            production_choices.add(action)
            trace.command(10, *LAYOUT[version][3], 2, words([action]))
            phase = lib.w1_turn_production_input(ct.byref(turns), action)
        assert phase==0
        trace.expect(EDITIONS[version][-1],bytes(seed))
        dest=f"H{count:02}.SAV"
        trace.write(slot,words([0]));trace.write(label,bytes(g.name));trace.write(filename,dest.encode()+b"\0")
        trace.invoke(save,[],1)
        expected=folder/("N"+dest)
        assert lib.w1_test_save(bytes(expected),demo,ct.byref(g))==1
        outputs[dest]=expected.read_bytes()
        visited.append((g.turn,g.prod.player))
        inputs.append(" ".join(choices) if choices else "end")
    actual=trace.execute(dosbox,research,version,files={"START.SAV":initial.read_bytes()},output_files=outputs)
    for file,data in outputs.items():
        if data!=actual[file]:
            at=next((i for i,(a,b) in enumerate(zip(data,actual[file])) if a!=b),min(len(data),len(actual[file])))
            raise ValueError(f"{version} {file} {visited[list(outputs).index(file)]} at {at:#x}, "
                             f"native {data[at:at+12].hex()} DOS {actual[file][at:at+12].hex()}")
        (folder/file).write_bytes(actual[file])
    (folder/"orders.txt").write_text("\n".join(inputs)+"\n",encoding="ascii")
    assert visited==[(1+(i//8),i%8) for i in range(1,19)]
    assert production_choices == {0x17,0x18,0x19}
    print(f"{version}: {len(outputs)} saves, {sum(map(len,outputs.values())):,} bytes, "
          f"all eight sides through rounds 1â€“3; hero decisions {sorted(hero_decisions)}")
    boundaries(lib,version,research,dosbox,folder,initial,hero,image,base,g,army)
    production_boundaries(lib,version,research,dosbox,image,base,initial,local_text,g,army,tiles)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path); parser.add_argument("w1new",type=Path)
    parser.add_argument("--research",required=True,type=Path); parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    parser.add_argument("--output",type=Path,help="retain scenario, start and checkpoint saves under each edition")
    args=parser.parse_args()
    lib=ct.CDLL(str(args.library.resolve()))
    for version in [args.edition] if args.edition else EDITIONS:
        if args.output:
            folder=args.output.resolve()/version
            folder.mkdir(parents=True,exist_ok=True)
            compare(lib,version,args.research.resolve(),args.dosbox.resolve(),args.w1new.resolve(),folder)
        else:
            with tempfile.TemporaryDirectory() as temp:
                compare(lib,version,args.research.resolve(),args.dosbox.resolve(),args.w1new.resolve(),Path(temp))
