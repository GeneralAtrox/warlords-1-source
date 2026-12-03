"""Compare the strategy dispatcher's diplomacy, reserve decisions and unit orders with DOS."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import zipfile

from compare_armies import Army, I, VERSIONS
from compare_demo_hero import HeroAI
from compare_dos import EDITIONS
from compare_exploration import Preferences, Ruin, Item
from compare_gameplay import City, Trace, words
from compare_player_orders import Rules as PlayerRules
from compare_recruitment import LAYOUT as HERO_ENTRIES, Rules as HeroRules
from compare_saves import FIELDS, SavedGame, LAYOUT as SAVES
from compare_strategy import Strategy, Targets
from compare_turns import ProductionDialog, Turns, branch, enter, setup_trace
from compare_world_start import Setup, extract

B=ct.c_uint8
class Rules(ct.Structure):
    _fields_=[("movement",(I*16)*2),("gold",I*4),("peace",I*9),("restricted",I*7),
              ("outside",I),("preferences",B*8),("ranks",((B*6)*8)*2)]

class Context(ct.Structure):
    _fields_=[("pref",Preferences*8),("movement",I*16),("bonuses",I*21),("cities",City*80),("defense",ct.c_int8*80),
              ("orders",I*80),("ruins",Ruin*40),("items",Item*14),("map",Strategy),
              ("targets",Targets),("ai",HeroAI)]

def compare(lib,version,research,dosbox):
    demo=int(version=="demo-1.02")
    exe=research/version/EDITIONS[version][0]
    _,tables=extract(exe)
    start=tables.index(b"W1AIDATA")+8
    assert struct.unpack_from("<H",tables,start)[0]==ct.sizeof(Rules)
    rules=Rules.from_buffer_copy(tables[start+2:])
    seed_addr=EDITIONS[version][-1]
    movement=0x3842 if demo else 0x4376
    army_seg=VERSIONS[version][5]
    city_base=0x3a90 if demo else 0x4632
    high=VERSIONS[version][6]
    entry=(0xfb6,0x2748) if demo else (0x17ed,0x6)
    stub=(0xfb6,0x51de) if demo else (0x19b2,0xa6a)
    trace=Trace()
    if demo:
        trace.command(10, 0x1fac, 0x16ae, 2, words([1]))  # original EGA setup
    branch(trace,entry[0],0x28f6 if demo else 0x216,0x2e00 if demo else 0x614)
    trace.command(1,*stub,4,b"\xb8\x01\x00\xcb") # suppress the truce message display
    rng=random.Random(9301)
    truces=set()
    affected=0
    demo_segment=(B*65536)()
    cases = 224 if demo else 160
    # Exercise item orders in the untouched DOS error table before the later
    # synthetic data-segment cases overwrite one of those addresses.
    # Each tuple sets the order, the side it aliases (if any), and a side
    # to test at each end of the truce for ordinary armies and heroes.
    fixed_orders = [(order, 1 if order == 201 else None, 1) for order in range(200, 204)]
    fixed_orders += [(order, None if order == 204 else 0, 0) for order in range(204, 214)]
    fixed_orders += [(order, None if order in (116, 121) else 0, 0) for order in range(115, 123)]
    fixed_cases = [(order, owner, (side - 3) % 8 if reverse else side, hero)
                   for order, owner, side in fixed_orders
                   for reverse in (False, True) for hero in (False, True)]
    first_case = -len(fixed_cases) if demo else 0
    for case in range(first_case, cases):
        side=case%8
        text_case = demo and (case < 0 or case >= 190)
        hero_case = False
        if case < 0:
            text_order, text_owner, side, hero_case = fixed_cases[case - first_case]
        elif text_case:
            side = 0 if case < 207 else 5
            text_order = 123 + (case - 190) % 17
            text_owner = 0 if text_order == 129 else None
        if case == 0:
            rng.seed(9301)
        rival=(side+3)%8
        third=(side+4)%8
        g=SavedGame()
        units=(Army*22)()
        g.prod.high=len(units)
        g.prod.pool=units
        g.prod.player=side
        g.alive[:]=[1]*8
        g.dip.target[:]=[-1]*8
        g.dip.target[side]=rival
        g.dip.target[rival]=side
        g.difficulty[:]=[3]*8
        g.city_counts[:]=[1]*8
        g.city_counts[side],g.city_counts[rival],g.city_counts[third]=13,12,35
        g.dip.human[third]=1
        for i in range(8):
            g.dip.hostility[i][:]=[rng.randrange(-16,40) for _ in range(8)]
        serial_case = demo and 160 <= case < 190
        mode=0 if serial_case or text_case else case%13
        if mode==1: g.difficulty[side]=1
        if mode==2: g.dip.human[rival]=1
        if mode==3: g.city_counts[side]=g.city_counts[third]-1
        if mode==4: g.dip.target[rival]=-1
        if mode==5: g.city_counts[side]=6;g.city_counts[rival]=5
        if mode==6: g.alive[:]=[int(i==side) for i in range(8)]
        if mode==7: g.city_counts[third]=23
        if mode==8: g.players[side*20+18]=1
        if mode==9: g.dip.human[third]=0;g.players[side*20+4]=1
        if mode==10: g.city_counts[third]=g.city_counts[rival]=g.city_counts[side]
        if mode==11: g.city_counts[side]=3
        if mode==12: g.city_counts[side]=4
        gold=(0,99,200,499,500,999,1001)[case%7]
        struct.pack_into("<h",g.players,side*20+2,gold)
        g.players[side*20+16]=case%4
        g.income[side]=case%35
        for i,c in enumerate(g.prod.cities):
            c.x,c.y=1+i,15+i
            c.owner=[side,rival,third,15][i%4]
            c.unused82=rival if i%4==0 else side
            c.vector=1
            c.vx,c.vy=i,14+i
            struct.pack_into("<h",c.end,0,i^1)
        for i,u in enumerate(units):
            u.owner=(side,rival,third)[i%3]
            u.x,u.y=12+i,23+i
            u.type=15 if i%(11+case%5)==0 and case%4 else 1
            u.upkeep=2+i%3
            u.destination_x=(i^1)%80
            u.destination_y=5+i
            if i in (3,4) and mode!=10:
                if text_case:
                    u.destination_x = text_order
                    if hero_case:
                        u.type = 15
                    continue
                if serial_case:
                    u.destination_x = 100 + (case-160)%15
                    pos = (0x3aa9 + 100*u.destination_x - 0x612a)//2
                    owner_byte = (rival if case < 175 else third)
                    g.prod.serials[pos//10][pos%10] = owner_byte*256 + 74
                    continue
                u.destination_x=200+i
                alias=(0x3aa9+100*u.destination_x)&65535
                demo_segment[alias]=(rival if u.owner==side else side)
                if demo: trace.write(alias,bytes([demo_segment[alias]]))
        context=Context()
        if mode in (11, 12):
            # Cross the reserve threshold with zero to three friendly heroes.
            for i, unit in enumerate(units):
                if unit.owner == side:
                    unit.type = 15 if i // 3 < (case // 13) % 4 else 1
        context.movement[:]=[rng.randrange(6) for _ in range(16)]
        seed=ct.c_uint32(rng.getrandbits(32))
        if serial_case or text_case or (mode in (0,4,5,7,8,9,11,12) and case%3): seed.value=1
        trace.group=f"{version} strategic turn {case}"
        fields=("prod.player","city_counts","income","prod.upkeep","alive","difficulty","dip.human",
                "dip.hostility","dip.target","players","inv.items")
        def board(operation):
            for label,a,b in FIELDS:
                if label not in fields: continue
                obj=g
                path=label.split(".")
                for attr in path[:-1]: obj=getattr(obj,attr)
                desc=getattr(type(obj),path[-1])
                operation(b if demo else a,ct.string_at(ct.addressof(obj)+desc.offset,desc.size))
            operation(city_base,bytes(g.prod.cities))
            operation(0,bytes(units),army_seg)
            operation(movement,bytes(context.movement))
            operation(seed_addr,bytes(seed))
        board(trace.write)
        if serial_case: trace.write(0x612a, bytes(g.prod.serials))
        trace.write(high,words((len(units),)))
        outcome=lib.w1_prepare_ai_strategy(demo,ct.byref(g),ct.byref(context),ct.byref(rules),
                                           None if serial_case or text_case else demo_segment,ct.byref(seed))
        assert outcome
        traded=g.dip.target[side]==-1
        if serial_case:
            assert traded and (units[3].owner == -1) == (case < 175)
        if text_case:
            assert traded
            for slot, opponent in ((3, rival), (4, side)):
                cancelled = opponent == text_owner
                if hero_case:
                    assert units[slot].owner == (side if slot == 3 else rival)
                    assert units[slot].destination_x == (-1 if cancelled else text_order)
                else:
                    assert (units[slot].owner == -1) == cancelled
        truces.add(traded)
        if traded: affected+=1
        trace.invoke(entry,[],1)
        board(trace.expect)
    trace.execute(dosbox,research,version)
    assert truces=={False,True}
    print(f"{version}: {cases-first_case} original strategy openings, {affected} signed truces, {len(trace.checks)} state checks")


def compare_computer_handoff(lib, version, research, dosbox, new_game, folder, march=None, city_pass=False,
                             complete=False, retain=None, all_levels=False, configure_position=None):
    demo=int(version=="demo-1.02")
    exe=research/version/EDITIONS[version][0]
    image=exe.read_bytes()
    _,tables=extract(exe)
    refs=research.parent/"references"
    if demo:
        with zipfile.ZipFile(refs/"WARLRD.ZIP") as archive: world=archive.read("ILLURIA.MAP")
    else: world=(refs/"local-builds/retail-dos-2.10/ILLURIA.MAP").read_bytes()
    (folder/"SCEN.DAT").write_bytes(tables)
    (folder/"ILLURIA.MAP").write_bytes(world)
    heroes=HeroRules.from_buffer_copy(tables[tables.index(b"W1HERO1\0")+8:])
    player=PlayerRules.from_buffer_copy(tables[tables.index(b"W1MOVE1\0")+8:])
    rules=Rules.from_buffer_copy(tables[tables.index(b"W1AIDATA")+10:])
    load,save,filename,slot,label,ptr,_,_,ds=SAVES[version]
    trace=Trace()
    trace.capture("segment",ptr,2)
    trace.execute(dosbox,research,version)
    base=struct.unpack("<H",trace.captures["segment"])[0]-struct.unpack_from("<H",image,ds+ptr)[0]
    probe=Trace()
    seg,main,start,signal,reports,key=setup_trace(probe,version,base,image,production_choices=complete)
    if configure_position:
        # A war declaration displays a timed informational message.
        info=(0xfb6,0x51de) if demo else (0x19b2,0xa6a)
        probe.command(1,*info,4,b"\xb8\x01\0\xcb")
    if not complete: branch(probe,seg,0x25fe if demo else 0x15f,0x29c0 if demo else 0x53a)
    # Return from the true strategy entry after diplomacy, reserve decisions and,
    # in the demo, planning every special army's order. No strategic calls before
    # this instruction are substituted.
    cut = (0x290c if demo else 0x21a) if march else (0x2908 if demo else 0x216)
    if city_pass: cut = 0x295c if demo else 0x26a
    if city_pass == 2: cut = 0x2b3e if demo else 0x3f8
    strategy_segment, epilogue = (0xfb6,0x2e00) if demo else (0x17ed,0x614)
    if city_pass:
        locals_to_observe = [0x10 if demo else 0x12]
        if city_pass == 2: locals_to_observe += ([0x14,0xa,0x4] if demo else [0x16,0xa,0xc,0x4])
        capture = bytearray()
        for i,displacement in enumerate(locals_to_observe):
            capture.extend(bytes([0x8b,0x46,256-displacement,0xa3])+struct.pack("<H",0x1440+2*i))
        probe.command(1,strategy_segment,cut,len(capture),capture)
        cut += len(capture)
    if not complete: branch(probe,strategy_segment,cut,epilogue)
    if march and not demo: probe.pointer(0xb2da,0x1420);probe.write(0x1432,bytes([0]))
    expected,files={},{}
    replay = []
    hires=0
    orders=0
    for case in range(10):
        side=case%7
        base_save=f"B{case}.SAV"
        subprocess.run([str(new_game),"SCEN.DAT","ILLURIA.MAP","71",base_save,
                        "--first-turn",str(side),"computer"],cwd=folder,check=True,stdout=subprocess.DEVNULL)
        g,setup=SavedGame(),Setup()
        units=(Army*2000)()
        tiles=(ct.c_uint16*(109*156))()
        g.prod.pool,g.prod.tiles=units,tiles
        edition=ct.c_int()
        assert lib.w1_test_read_tables(bytes(folder/"SCEN.DAT"),ct.byref(edition),ct.byref(g),ct.byref(setup))
        assert lib.w1_test_load(bytes(folder/base_save),demo,ct.byref(g))
        g.dip.human[:]=[int(i!=side) for i in range(8)]
        g.difficulty[side]=0 if complete and not demo and not all_levels else case%4
        g.prod.player,g.turn=7,8
        struct.pack_into("<h",g.players,side*20+2,2000)
        if complete:
            for human_side in range(8):
                if human_side != side: struct.pack_into("<h",g.players,20*human_side+2,0)
        city=next(c for c in g.prod.cities if c.owner==side)
        city.type=next(i for i in range(10) if city.unused26[i])
        city.remaining=1
        if configure_position: configure_position(g,units,tiles,player,side,case)
        src,dest=f"S{case}.SAV",f"R{case}.SAV"
        assert lib.w1_test_save(bytes(folder/src),demo,ct.byref(g))
        files[src]=(folder/src).read_bytes()
        probe.group=f"{version} complete human-to-computer strategy {case}"
        probe.write(filename,src.encode()+b"\0");probe.invoke(load,[],1)
        initial_seed=(9,8,127,30191,17,24,131,9,8,5)[case]
        seed=ct.c_uint32(initial_seed)
        probe.write(EDITIONS[version][-1],bytes(seed))
        probe.write(0x958 if demo else 0xb8c,words([1]))
        probe.write(0x20c8 if demo else 0x2a04,bytes(2));probe.write(0x960 if demo else 0xb94,bytes(2))
        probe.command(10,*key,4,words([0x112,0]))
        if complete:
            probe.write(0x3842 if demo else 0x4376,bytes(player.movement))
            probe.write(0x30f2 if demo else 0x3a60,bytes(rules.preferences))
        enter(probe,seg,main,start,signal)
        turns=Turns()
        lib.w1_open_turns(ct.byref(turns),demo,ct.byref(g),ct.byref(heroes),ct.byref(seed))
        if complete:
            production=ProductionDialog()
            text_at=tables.index(b"W1REPORT")+10
            text=ct.create_string_buffer(bytes(tables[text_at:text_at+768]))
            assert lib.w1_open_production_dialog(ct.byref(production),text)
            turns.production=ct.addressof(production)
        assert lib.w1_end_human_turn(ct.byref(turns))==3
        c=Context()
        lib.w1_open_computer_context(ct.byref(c),ct.byref(rules),ct.byref(player))
        # Each case starts at a fresh process' initial movement and ruin preferences.
        if not complete:
            probe.write(0x3842 if demo else 0x4376,bytes(player.movement))
            probe.write(0x30f2 if demo else 0x3a60,bytes(rules.preferences))
        assert lib.w1_start_computer_orders(ct.byref(turns),ct.byref(c),ct.byref(rules),ct.byref(player),None)==8
        hires+=bool(turns.offer.existing and turns.offer.recruit)
        orders+=sum(u.owner==side and (u.type>=10) and u.destination_x!=-1 for u in units[:g.prod.high])
        plan = march(lib,turns,c,rules,player,tables) if march else None
        if complete:
            assert g.dip.human[g.prod.player] and g.prod.player != side
            enter(probe,seg,main,start,reports)
            actions=["Alt+E"]
            while turns.phase == 6:
                if production.notice:
                    actions.append("OK")
                    lib.w1_turn_production_input(ct.byref(turns),0x1a)
                else:
                    actions.append("Stop")
                    probe.command(10,*HERO_ENTRIES[version][3],2,words([0x18]))
                    lib.w1_turn_production_input(ct.byref(turns),0x18)
            assert turns.phase==0
            replay.append((case,initial_seed,side,g.difficulty[side],g.prod.player,g.turn,seed.value," ".join(actions)))
        else:
            probe.invoke(HERO_ENTRIES[version][5],[side],1)
        if city_pass:
            probe.expect(0xa24e if demo else 0xafbe,bytes(plan)[:160])
            counters = list(plan)[80:]
            if city_pass == 2 and demo: del counters[3]
            probe.expect(0x1440,words(counters))
        probe.expect(EDITIONS[version][-1],bytes(seed))
        probe.expect((0x30f2 if demo else 0x3a60)+side,bytes([c.pref[side].alternate]))
        probe.write(filename,dest.encode()+b"\0");probe.write(slot,words([0]));probe.write(label,bytes(g.name))
        probe.invoke(save,[],1)
        assert lib.w1_test_save(bytes(folder/dest),demo,ct.byref(g))
        expected[dest]=(folder/dest).read_bytes()
    actual=probe.execute(dosbox,research,version,files=files,output_files=expected)
    for name,data in expected.items():
        if data!=actual[name]:
            off=next((i for i,(a,b) in enumerate(zip(data,actual[name])) if a!=b),len(data))
            raise AssertionError(f"{version} {name} byte {off:#x}: native {data[off:off+8].hex()}, DOS {actual[name][off:off+8].hex()}")
    if retain is not None:
        retain.mkdir(parents=True,exist_ok=True)
        listing=["start\tdos\tnative\tseed\tcomputer\tdifficulty\tnext_human\tround\tfinal_rng\tinputs"]
        for case,rng_start,cpu,difficulty,human,round_no,final_rng,actions in replay:
            start,original,native=f"START{case:02}.SAV",f"DOS{case:02}.SAV",f"NAT{case:02}.SAV"
            (retain/start).write_bytes(files[f"S{case}.SAV"])
            (retain/original).write_bytes(actual[f"R{case}.SAV"])
            (retain/native).write_bytes(expected[f"R{case}.SAV"])
            listing.append("\t".join(map(str,(start,original,native,rng_start,cpu,difficulty,human,
                                               round_no,final_rng,actions))))
        (retain/"orders.tsv").write_text("\n".join(listing)+"\n",encoding="utf-8")
        (retain/"SCEN.DAT").write_bytes(tables)
    assert hires and (orders or not demo)
    where=("after the next human has control" if complete else "after garrison and assault planning" if city_pass == 2 else "after city expansion"
           if city_pass else "after marching" if march else "before marching")
    print(f"{version}: ten human-to-computer saves {where}, {hires} additional heroes, {orders} special-army orders at dispatch")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("--w1new",type=Path)
    parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path)
    parser.add_argument("--edition",choices=EDITIONS)
    args=parser.parse_args()
    library=ct.CDLL(str(args.library.resolve()))
    for ed in ([args.edition] if args.edition else EDITIONS):
        compare(library,ed,args.research.resolve(),args.dosbox.resolve())
        if args.w1new:
            with tempfile.TemporaryDirectory() as directory:
                compare_computer_handoff(library,ed,args.research.resolve(),args.dosbox.resolve(),
                                         args.w1new.resolve(),Path(directory))
