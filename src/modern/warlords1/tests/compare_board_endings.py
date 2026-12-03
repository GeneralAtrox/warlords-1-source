"""Generate legal late-game positions with original DOS orders and replay their final turns."""
import argparse
import csv
import ctypes as ct
from pathlib import Path
import struct
import zipfile

from compare_armies import Army
from compare_city_orders import address
from compare_construction import original_commands
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_recruitment import LAYOUT as HERO
from compare_saves import LAYOUT, SavedGame
from compare_turns import branch, enter, setup_trace
from compare_world_start import STARTS, Setup, extract


RETAIL_DECLINE_HIRE = {14, 19, 24, 26, 27, 28, 29, 33, 41}


class OriginalTurn:
    def __init__(self,args,work):
        self.args,self.work=args,work
        ed=self.ed=args.edition
        self.demo=ed=="demo-1.02"
        self.image=(args.research/ed/EDITIONS[ed][0]).read_bytes()
        self.tables=work/"SCEN.DAT"
        self.tables.write_bytes(extract(args.research/ed/EDITIONS[ed][0])[1])
        self.load,self.save,self.filename,self.slot,self.label,ptr,_,_,ds=LAYOUT[ed]
        q=Trace()
        q.capture("segment",ptr,2)
        q.execute(args.dosbox,args.research,ed)
        self.base=struct.unpack("<H",q.captures["segment"])[0]-struct.unpack_from("<H",self.image,ds+ptr)[0]
        self.lib=ct.CDLL(str(args.library))
        self.game,self.units,self.tiles=SavedGame(),(Army*2000)(),(ct.c_uint16*17004)()
        self.game.prod.pool,self.game.prod.tiles=self.units,self.tiles
        setup,edition=Setup(),ct.c_int()
        assert self.lib.w1_test_read_tables(bytes(self.tables),ct.byref(edition),ct.byref(self.game),ct.byref(setup))
        self.trace=Trace()
        self.install_turn()

    def install_turn(self):
        self.seg,self.main,self.start,self.signal,self.reports,self.key=setup_trace(
            self.trace,self.ed,self.base,self.image,production_choices=True)
        self.trace.command(1,*address("1000:d19c" if self.demo else "12ab:0048"),4,bytes.fromhex("b8 01 00 cb"))
        # The battle animation polls the keyboard in both editions. Let the
        # timer expire immediately so it cannot consume the probe's next command.
        wait = (0, 0xacf0) if self.demo else (0xc65, 0x1bf)
        self.trace.command(1,*wait,4,bytes.fromhex("b8 01 00 cb"))
        self.trace.command(1,*address("1fb6:51de" if self.demo else "29b2:0a6a"),4,bytes.fromhex("b8 01 00 cb"))

    def init(self, single_human=False):
        refs=self.args.research.parent/"references"
        if self.demo:
            with zipfile.ZipFile(refs/"WARLRD.ZIP") as z: world=z.read("ILLURIA.MAP")
        else: world=(refs/"local-builds/retail-dos-2.10/ILLURIA.MAP").read_bytes()
        t=self.trace
        self.files={"ILLURIA.MAP":world}
        t.invoke(STARTS[self.ed][0],[],1)
        if self.demo:
            # These are the two setup-screen presets written by the shipped demo.
            t.write(0x7358,words([0,0,0,0,1,0,0,0]))
            t.write(0x7368,words([1,0,3,1,3,3,3,3]))
        elif single_human:
            # Valid setup choice: one human (side 0) and seven computer opponents.
            t.write(0x7e86,words([1,0,0,0,0,0,0,0]))
        t.write(EDITIONS[self.ed][-1],words([71,0]))
        t.command(10,*STARTS[self.ed][3],0)
        side=4 if self.demo else 0
        if self.demo:
            # Enter the normal first-round loop. All seven CPU sides really play before side four.
            enter(t,self.seg,self.main,self.start,0x2544)
        elif single_human:
            enter(t,self.seg,self.main,self.start,0x84)
        else:
            t.invoke(HERO[self.ed][4],[side],1)
        self.name_hero(side)
        enter(t,self.seg,self.main,self.start,self.reports)
        self.checkpoint("MIXED.SAV" if single_human else "OPEN.SAV")

    def name_hero(self,side):
        t=self.trace
        t.write(HERO[self.ed][8],f"Player{side+1}".encode()+b"\0")
        t.command(10,*HERO[self.ed][3],2,words([0x1e]))

    def checkpoint(self,filename):
        t=self.trace
        t.write(self.label,b"Illuria\0"+bytes(8))
        t.write(self.filename,filename.encode()+b"\0")
        t.write(self.slot,words([0]))
        t.invoke(self.save,[],1)
        self.outputs.append(filename)

    def resume(self, filename, seed):
        self.trace = Trace()
        self.outputs = []
        self.install_turn()
        self.files = {filename: (self.work / filename).read_bytes()}
        self.trace.write(self.filename,filename.encode()+b"\0")
        self.trace.invoke(self.load,[],1)
        self.trace.write(EDITIONS[self.ed][-1],words([seed,0]))

    def finish_turn(self):
        t=self.trace
        t.write(0x958 if self.demo else 0xb8c,words([1]))
        t.write(0x20c8 if self.demo else 0x2a04,bytes(2))
        t.write(0x960 if self.demo else 0xb94,bytes(2))
        t.command(10,*self.key,4,words([0x112,0]))
        enter(t,self.seg,self.main,self.start,self.signal)

    def collect(self):
        actual=self.trace.execute(self.args.dosbox,self.args.research,self.ed,files=self.files,output_files=self.outputs)
        for name,data in actual.items(): (self.work/name).write_bytes(data)

    def read(self,name):
        assert self.lib.w1_test_load(bytes(self.work/name),self.demo,ct.byref(self.game))
        return self.game


def original_demo(args,work):
    game=OriginalTurn(args,work)
    game.outputs=[]
    game.init()
    game.collect()
    g=game.read("OPEN.SAV")
    assert g.turn==1 and g.prod.player==4 and g.dip.human[4]
    for turn in range(1,29):
        previous="OPEN.SAV" if turn==1 else f"T{turn:02}.SAV"
        game.resume(previous,turn+70)
        t=game.trace
        # The original paid-hire window receives button 54 (decline), if called.
        decline=bytes.fromhex("b8 36 00 50 9a")+words([0x358a,game.base])+bytes.fromhex("83 c4 02 cb")
        t.command(1,0,0x43d4,len(decline),decline)
        game.finish_turn()
        enter(t,game.seg,game.main,game.start,game.reports)
        game.checkpoint(f"T{turn+1:02}.SAV")
        game.collect()
        g=game.read(f"T{turn+1:02}.SAV")
        assert g.turn==turn+1 and (g.war_over!=0)==(turn==28)
    assert g.prod.player==0 and not g.alive[4] and list(g.dip.human)==[1]*8
    print("The original demo's seven computer opponents defeated the last human on turn 28.",flush=True)
    demo_limit(game)


def demo_limit(game):
    # All surviving sides became human on defeat. Pass each side until the last
    # player of round 39, then use a separately reloadable final checkpoint.
    game.resume("T29.SAV",99)
    players=[i for i in range(8) if game.game.alive[i]]
    for turn in range(29,40):
        for side in players:
            if turn==39 and side==players[-1]: break
            game.trace.expect(0xa8f6,words([turn]))
            game.trace.expect(0x7378,words([side]))
            game.finish_turn()
            enter(game.trace,game.seg,game.main,game.start,game.reports)
    game.checkpoint("L39.SAV")
    game.collect()
    g=game.read("L39.SAV")
    assert g.turn==39 and g.prod.player==players[-1] and not g.surrender
    game.resume("L39.SAV",110)
    game.finish_turn()
    enter(game.trace,game.seg,game.main,game.start,game.reports)
    game.trace.expect(0x2a6e,words([1]))
    game.checkpoint("T40.SAV")
    game.collect()
    g=game.read("T40.SAV")
    assert g.turn==40 and g.prod.player==players[0] and g.surrender and g.war_over
    print("The original demo reached its turn-40 limit after continued inspection.",flush=True)


def raze_capital(game,side):
    g,t=game.game,game.trace
    u=next(u for u in game.units[:g.prod.high] if u.owner==side and u.type==15)
    hero=(ct.addressof(u)-ct.addressof(game.units))//ct.sizeof(Army)
    _,_,raze,destroy=original_commands(t,game.ed)
    t.write(0x4516,words([-1,-1]))
    t.expect(0xaf00,words([u.x]))
    t.expect(0xaf04,words([u.y]))
    t.expect(0x7ea6,words([side]))
    t.expect(0xacc8,words([g.prod.high]))
    t.expect(24*hero,bytes(u),LAYOUT[game.ed][5])
    # The production fixture temporarily enables the mouse at the same physical address.
    t.command(1,0x6e8,0x1086,4,bytes.fromhex("b8 00 00 cb"))
    t.invoke((0x1b32,0x36a),[0],1)
    t.invoke(raze,[],1)
    t.command(10,*destroy,6,words([u.x,u.y,10]))
    # Restore the authentic hero naming and map centering callbacks.
    game.install_turn()
    off=16*struct.unpack_from("<H",game.image,8)[0]+16*0x29e5+0x24c2
    t.command(1,0x29e5,0x24c2,4,game.image[off:off+4])


def retail(args,work):
    game=OriginalTurn(args,work)
    game.outputs=[]
    game.init()
    game.collect()
    g=game.read("OPEN.SAV")
    assert g.turn==1 and g.prod.player==0 and list(g.dip.human)==[1]*8
    for side in range(8):
        src="OPEN.SAV" if side==0 else f"C{side-1}.SAV"
        g=game.read(src)
        game.resume(src,139+side)
        t=game.trace
        if side<7: raze_capital(game,side)
        game.finish_turn()
        if side<7:
            game.name_hero(side+1)
        enter(t,game.seg,game.main,game.start,game.reports)
        game.checkpoint(f"C{side}.SAV")
        game.collect()
        after=game.read(f"C{side}.SAV")
        assert [c.owner for c in after.prod.cities].count(side)==(1 if side==7 else 0)
    assert g.turn==2 and g.war_over and list(g.alive)==[0]*7+[1]
    print("Original retail victory: Illuria started with eight living kingdoms. Seven players razed their own capitals.")
    original_extinction(game)
    retail_observer(args,work)


def original_extinction(game):
    game.read("C6.SAV")
    game.resume("C6.SAV",146)
    raze_capital(game,7)
    t=game.trace
    # Observe each original modal argument just before the player acknowledges
    # it. The authentic formatter still supplies the eight defeated kingdoms.
    hook(t,"1312:2016","push bp;mov bp,sp;push bx;push cx;push dx;push si;mov si,[bp+6];or si,si;je done;mov dx,si;xor cx,cx; count:cmp byte ptr [si],0;je send;inc cx;inc si;jmp count;send:inc cx;mov bx,1;mov ah,0x40;int 0x21;done:pop si;pop dx;pop cx;pop bx;pop bp;mov ax,1;.byte 0xcb")
    image=game.image[LAYOUT[game.ed][-1]:]
    def literal(offset): return image[offset:offset+100].split(b"\0")[0]
    names=struct.unpack_from("<8H",image,0x7eac)
    # Skip uninitialized device cleanup, run the original CRT exit(0).
    branch(t,0x260,0x33c,0x394)
    game.finish_turn()
    for ptr in names: t.checks.append(("eliminated faction",literal(0x344c).replace(b"%s",literal(ptr))+b"\0"))
    for ptr in (0x34ab,0x34cf,0x34f4): t.checks.append(("farewell",literal(ptr)+b"\0"))
    game.collect()
    print("All eight human sides razed their capitals. The original printed eleven messages and exited to DOS.")


def retail_observer(args,work):
    game=OriginalTurn(args,work)
    game.outputs=[]
    game.init(single_human=True)
    game.collect()
    g=game.read("MIXED.SAV")
    assert g.turn==1 and g.prod.player==0 and list(g.dip.human)==[1]+[0]*7
    for skip,cancel,checkpoint in ((0,0,"WATCH.SAV"),(2,0,"WATCH3.SAV"),(1,1,"WATCHC.SAV"),(6,0,"WATCH7.SAV")):
        game.read("MIXED.SAV")
        game.resume("MIXED.SAV",139)
        raze_capital(game,0)
        t=game.trace
        # The normal keyboard poll first sees Escape after this side's entire
        # strategy. A declined interruption is retried after the following side.
        hook(t,"16e8:0858",f"cmp word ptr [0x7ea6],{1+skip}; jl done; mov word ptr [0x8c6],1; done: mov ax,1; .byte 0xcb")
        hook(t,"1312:2016",f"push bp; mov bp,sp; cmp word ptr [bp+6],0xb6c; jne done; inc word ptr [0x67e]; cmp word ptr [0x67e],{cancel}; jle done; mov word ptr [0x8c6],1; done: pop bp; mov ax,1; .byte 0xcb")
        t.write(0x67e,bytes(2))
        game.finish_turn()
        enter(t,game.seg,game.main,game.start,game.reports)
        t.expect(0x67e,words([1+cancel]))
        t.expect(0x2086,words([1]))
        game.checkpoint(checkpoint)
        game.collect()
        g=game.read(checkpoint)
        assert g.war_over and not g.alive[0] and g.prod.player==1 and list(g.dip.human)==[1]*8
    print("Four retail spectator replays accepted or declined interruptions after different computer turns.")
    retail_campaign(game)


def retail_campaign(game):
    for turn in range(1, 49):
        previous = "MIXED.SAV" if turn == 1 else f"R{turn:02}.SAV"
        game.resume(previous, 138 + turn)
        t = game.trace
        # Record an actual paid-hire dialog and send its decline button.
        offer_flag = 0x239a  # unused body of the intercepted dialog
        decline = (bytes.fromhex("2e c6 06") + words([offer_flag]) + bytes.fromhex("01 b8 36 00 50 9a")
                   + words([0x11e0, game.base+0x312]) + bytes.fromhex("83 c4 02 cb"))
        t.command(1, 0x312, 0x236e, len(decline), decline)
        t.command(1, 0x312, offer_flag, 1, bytes(1))
        if turn == 48:
            # The sole human lost their final city in round 48. Interrupt
            # spectator play after the first surviving computer takes its turn.
            hook(t, "16e8:0858", "cmp word ptr [0x2086],0; je done; cmp word ptr [0x7ea6],1; jl done; mov word ptr [0x8c6],1; done: mov ax,1; .byte 0xcb")
            hook(t, "1312:2016", "push bp; mov bp,sp; cmp word ptr [bp+6],0xb6c; jne done; mov word ptr [0x8c6],1; done: pop bp; mov ax,1; .byte 0xcb")
        game.finish_turn()
        enter(t, game.seg, game.main, game.start, game.reports)
        t.command(2, 0x312, offer_flag, 1)
        t.checks.append((f"retail turn {turn} hire dialog", bytes([turn in RETAIL_DECLINE_HIRE])))
        checkpoint = f"R{turn+1:02}.SAV"
        game.checkpoint(checkpoint)
        game.collect()
        after = game.read(checkpoint)
        assert after.turn == turn+1 and bool(after.war_over) == (turn == 48)
        assert after.prod.player == (1 if turn == 48 else 0)
    assert not after.alive[0] and list(after.dip.human) == [1]*8
    print("Original retail Illuria defeat reached observer play and the round-49 handoff.", flush=True)


def replay_orders(args):
    demo=args.edition=="demo-1.02"
    if demo:
        orders=[("T28.SAV","T29.SAV",98,None,"last human defeated"),
                ("L39.SAV","T40.SAV",110,None,"demo turn limit")]
        for turn in range(1, 28):
            before = "OPEN.SAV" if turn == 1 else f"T{turn:02}.SAV"
            outcome = "decline paid hero" if turn == 24 else "next demo turn"
            orders.append((before, f"T{turn+1:02}.SAV", 70+turn, None, outcome))
    else:
        orders=[("OPEN.SAV" if side==0 else f"C{side-1}.SAV",f"C{side}.SAV",139+side,
                 f"Player{side+2}" if side<7 else None,
                 "next human" if side<7 else "last living human wins") for side in range(8)]
        for end in ("WATCH.SAV","WATCH3.SAV","WATCHC.SAV","WATCH7.SAV"):
            orders.append(("MIXED.SAV",end,139,None,"retail observer"))
        orders.append(("C6.SAV",None,146,None,"no survivors"))
        for turn in range(1, 49):
            before = "MIXED.SAV" if turn == 1 else f"R{turn:02}.SAV"
            outcome = "decline paid hero" if turn in RETAIL_DECLINE_HIRE else "next retail turn"
            if turn == 48: outcome = "retail campaign defeat"
            orders.append((before, f"R{turn+1:02}.SAV", 138+turn, None, outcome))
    spectator_steps={"R49.SAV":(0,False),"WATCH.SAV":(0,False),"WATCH3.SAV":(2,False),"WATCHC.SAV":(1,True),"WATCH7.SAV":(6,False)}
    page_counts={"retail campaign defeat":6,"next retail turn":0,"decline paid hero":0,"next demo turn":0,"next human":0,"last living human wins":10,"last human defeated":4,
                 "retail observer":6,"demo turn limit":2,"no survivors":11}
    with (args.output/"orders.tsv").open("w",newline="") as f:
        out=csv.writer(f,delimiter="\t")
        out.writerow(["original_start","original_finish","session_seed","player_orders","outcome"])
        for before,after,seed,name,outcome in orders:
            action="open Winning, close, "
            if name or outcome in ("retail observer","no survivors"): action+="select capital hero, raze city, confirm, "
            action+="Alt+E"
            if outcome=="decline paid hero": action+=", decline hire"
            if page_counts[outcome]: action+=f", acknowledge {page_counts[outcome]} ending messages"
            if name: action+=", name "+name
            if outcome in ("retail observer","retail campaign defeat"):
                steps,cancel=spectator_steps[after]
                action+=f", watch {steps} complete sides, Escape"
                if cancel: action+=", continue, Escape"
                action+=", Escape"
            if not name and after: action+=", open Winning, close"
            out.writerow([before,after or "exit to DOS",seed,action,outcome])
    if not args.windows: return
    import win32gui, win32con
    from check_board_window import click, capture
    from replay_board_saves import replay
    cases=[]
    for before,after,seed,name,outcome in orders:
        keys=b"w\r"+(b"\rry" if name or outcome in ("retail observer","no survivors") else b"")+b"\0\x12"
        if outcome=="decline paid hero": keys+=b"n"
        keys+=b" "*page_counts[outcome]
        if outcome in ("retail observer","retail campaign defeat"):
            steps,cancel=spectator_steps[after]
            keys+=b"\r"*steps+b"\x1b"+(b"\r\x1b" if cancel else b"")+b"\x1b"
        if name: keys+=name.encode()+b"\r"
        elif after: keys+=b"w\r"
        cases.append((args.output/before,(args.output/after).read_bytes() if after else None,seed,keys))

    def inspect(window):
        # Check that the report is visible and can be dismissed without altering the map.
        image=capture(window)
        click(window,458,172)
        assert capture(window).tobytes()!=image.tobytes(), "Winning report did not open"
        click(window,42,193)
        assert capture(window).tobytes()==image.tobytes(), "Closing Winning did not restore the board"

    def inputs(window,i):
        name=orders[i][3]
        inspect(window)
        if name or orders[i][4] in ("retail observer","no survivors"):
            win32gui.SendMessage(window,win32con.WM_KEYDOWN,win32con.VK_RETURN,0)
            click(window,575,193)
            click(window,42,193)
        click(window,38,193)
        if orders[i][4]=="decline paid hero": win32gui.SendMessage(window,win32con.WM_CHAR,ord("n"),0)
        for page_index in range(page_counts[orders[i][4]]):
            page=capture(window)
            click(window,320,178)
            if orders[i][1] or page_index+1 < page_counts[orders[i][4]]:
                assert capture(window).tobytes()!=page.tobytes(), "Ending message did not advance"
        if orders[i][4] in ("retail observer","retail campaign defeat"):
            steps,cancel=spectator_steps[orders[i][1]]
            # Deliver real Windows timer events so these turns advance without
            # any player order. DOS uses Enter to advance deterministically.
            for _ in range(steps): win32gui.SendMessage(window,win32con.WM_TIMER,1,0)
            click(window,200,193)
            if cancel:
                click(window,320,178)
                click(window,200,193)
            win32gui.SendMessage(window,win32con.WM_CHAR,27,0)
        if name:
            for char in name+"\r": win32gui.SendMessage(window,win32con.WM_CHAR,ord(char),0)
        elif orders[i][1]: inspect(window)

    replay(args.windows,args.dos,args.output/"SCEN.DAT",args.pictures,args.dosbox,cases,inputs)
    print(f"{args.edition}: {len(cases)} original outcomes matched both Windows and 16-bit DOS boards, "
          f"including {sum(c[1] is not None for c in cases)} complete saves.")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for s in ("library","research","dosbox"):p.add_argument(s,type=lambda x:Path(x).resolve())
    p.add_argument("--edition",choices=EDITIONS,required=True)
    p.add_argument("--output",type=lambda x:Path(x).resolve(),required=True)
    for s in ("windows","dos","pictures"): p.add_argument("--"+s,type=lambda x:Path(x).resolve())
    p.add_argument("--replay-only",action="store_true",help="Reuse the original saves already in --output")
    args=p.parse_args()
    if any((args.windows,args.dos,args.pictures)) and not all((args.windows,args.dos,args.pictures)):
        p.error("--windows, --dos and --pictures must be supplied together")
    args.output.mkdir(parents=True,exist_ok=True)
    if not args.replay_only:
        (original_demo if args.edition=="demo-1.02" else retail)(args,args.output)
    replay_orders(args)
