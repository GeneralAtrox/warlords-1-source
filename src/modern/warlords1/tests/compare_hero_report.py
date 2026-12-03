"""Compare the retail Heroes report roster with the original 2.10 DOS executable."""
import argparse
import ctypes as ct
import random
from pathlib import Path

from compare_armies import Army, I
from compare_gameplay import Trace, words
from compare_city_orders import address, event
from compare_endgame import hook
from compare_saves import SavedGame
from compare_player_orders import Orders
from compare_production import Production


class HeroReport(ct.Structure):
    _fields_ = [("slots", I * 12), ("count", I), ("selected", I), ("item", I),
                ("city", I), ("companions", I * 8), ("strength_bonus", I), ("command_bonus", I)]


def compare(library, research, dosbox):
    native = ct.CDLL(str(library)).w1_list_report_heroes
    native.argtypes = [ct.POINTER(Production), ct.POINTER(HeroReport)]
    trace = Trace()
    rng = random.Random(210)
    for count in range(25):
        for layout in ("coincident", "grid", "random"):
            units = (Army * (2 * count + 1))()
            world = Production()
            world.pool, world.high, world.player = units, len(units), count % 8
            for i, unit in enumerate(units):
                unit.owner = world.player if i % 2 or i % 4 == 0 else (world.player + 1) % 8
                unit.type = 15 if i % 4 else 5
                if layout == "grid":
                    unit.x, unit.y = (i % 3) * 4, (i % 5) * 2
                elif layout == "random":
                    unit.x, unit.y = rng.randrange(108), rng.randrange(156)
            trace.group = f"{layout} roster with {count} eligible heroes"
            report = HeroReport()
            listed = native(ct.byref(world), ct.byref(report))
            trace.write(0, bytes(units), 0x9358)
            trace.write(0xacc8, words([world.high]))
            trace.write(0x7ea6, words([world.player]))
            trace.invoke((0x100c, 0x1492), [], listed)
            trace.expect(0xa0d0, words([report.count]))
            trace.expect(0xa0d2, bytes(report.slots))
    trace.execute(dosbox, research, "retail-2.10")
    print("75 Heroes report rosters matched retail 2.10, including ties, empty and capped lists.")


def compare_controls(library, research, dosbox):
    lib = ct.CDLL(str(library))
    trace = Trace()
    # Keep the report calculations, target selection, inventory, sorting and button
    # state in the DOS executable. Capture numeric and text arguments at display calls.
    for target in ("17f0:04c6", "17f0:0486", "34b7:0370", "3435:0020",
                   "34ef:0070", "200c:1e64", "3587:0138", "1312:1b0e"):
        trace.command(1, *address(target), 1, b"\xcb")
    prefix = "push bp;mov bp,sp;push ax;push bx;"
    finish = "done:pop bx;pop ax;pop bp;.byte 0xcb"
    hook(trace, "3587:01a4", prefix+
         "mov bx,[bp+6];cmp bx,0x62;jne done;mov bx,[bp+8];"
         "mov ax,[bp+10];cmp bx,0x30;jne cmd;mov [0x764],ax;jmp done;"
         "cmd:mov [0x766],ax;"+finish)
    hook(trace, "3587:020e", prefix+
         "cmp word ptr [bp+8],0x13;jne done;mov ax,[bp+10];mov [0x762],ax;"+finish)
    hook(trace, "200c:0d7c", prefix+
         "mov bx,[bp+10];sub bx,12;mov ax,[bp+8];mov [bx+0x780],ax;"+finish)
    game = SavedGame()
    units = (Army * 16)()
    orders = Orders()
    orders.game = ct.pointer(game)
    game.prod.pool, game.prod.high = units, len(units)
    for i, unit in enumerate(units):
        unit.type = 15 if i < 5 else (i % 10)
        unit.x, unit.y = (10, 10) if i != 4 else (28, 40)
        unit.strength, unit.serial = i, i
    for i, city in enumerate(game.prod.cities):
        city.x, city.y = i, i
    for i, item in enumerate(game.inv.items):
        item.location, item.carrier = 3, i % 5
        item.effect, item.value = i % 3, i - 7
    trace.write(0, bytes(units), 0x9358)
    trace.write(0xacc8, words([game.prod.high]))
    trace.write(0x7ea6, words([game.prod.player]))
    trace.write(0x4632, bytes(game.prod.cities))
    trace.write(0x217e, bytes(game.inv.items))
    report = HeroReport()
    trace.invoke(address("200c:1492"), [], lib.w1_list_report_heroes(ct.byref(game.prod), ct.byref(report)))
    report.selected = -1
    trace.write(0xa0cc, words([-1]))
    def compare_detail():
        trace.expect(0xa0cc, words([report.selected]))
        trace.expect(0xa0ce, words([report.item]))
        trace.expect(0x762, words([0x4636 + report.city * 100, report.strength_bonus, report.command_bonus]))
        for i, slot in enumerate(report.companions[:7]):
            trace.expect(0x780 + i * 35, words([-1 if slot < 0 else units[slot].type]))
        trace.expect(0xa86a, words([game.inv.objects.count]))
        trace.expect(0xa97a, words(game.inv.objects.ids[:game.inv.objects.count]))
    for x, y in ((100, 100), (10, 10), (10, 10), (10, 10), (10, 10),
                 (10, 10), (13, 12), (18, 20), (28, 40), (100, 100)):
        trace.group = f"click {x},{y}"
        changed = lib.w1_pick_report_hero(ct.byref(orders), ct.byref(report), x, y)
        if changed:
            for i in range(7):
                trace.write(0x780 + i * 35, words([-1]))
        event(trace, address("200c:2168"), [x, y])
        compare_detail()
    for direction in (1, 1, 1, 1, 1, 0, 0, 0, 0, 0):
        trace.group = f"cycle {direction}"
        for i in range(7):
            trace.write(0x780 + i * 35, words([-1]))
        lib.w1_cycle_report_hero(ct.byref(orders), ct.byref(report), direction)
        event(trace, address("200c:1f6e"), [direction])
        compare_detail()
        for step in (1, 1, 1, 1, 0, 0, 0, 0):
            if lib.w1_scroll_hero_items(ct.byref(game.inv), ct.byref(report), step):
                event(trace, address("200c:1fd2"), [step])
            trace.expect(0xa0ce, words([report.item]))
    trace.execute(dosbox, research, "retail-2.10")
    print("Retail Heroes selection, cycle, inventory bonuses, companions and city matched DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for path in ("library", "research", "dosbox"):
        parser.add_argument(path, type=lambda value: Path(value).resolve())
    args = vars(parser.parse_args())
    compare(**args)
    compare_controls(**args)
