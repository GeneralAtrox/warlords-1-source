"""Compare the board's city menu with both original DOS city input handlers."""
import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import I, VERSIONS
from compare_gameplay import Trace, words
from compare_production import LAYOUT as PRODUCTION
from compare_recruitment import LAYOUT as HUMAN
from compare_saves import SavedGame


class CityMenu(ct.Structure):
    _fields_ = [("mode", ct.c_int), ("city", I), ("slot", I), ("count", I), ("types", I * 6)]


def address(value):
    seg, offset = (int(word, 16) for word in value.split(":"))
    return seg-0x1000, offset


def setup(trace, edition, keep_focus=False):
    demo = edition == "demo-1.02"
    if demo:
        graphics = """1000:5c1c 1fb6:7f28 1000:5cb8 1fb6:99c0 1fb6:ee4e 1000:ab58
            1fb6:d816 1fb6:e5d0 1000:3c8e 1000:413e 1000:4086 1fb6:6c00
            1000:4322 1fb6:e406 1000:1ddc"""
        addresses = "1fb6:8c9c 1fb6:8ee8 1fb6:88ce"
    else:
        graphics = """16c7:0150 2e41:032c 16c7:01ec 2f0e:1196 3587:0138 1c65:0022
            3435:0020 34ef:023a 1312:1b0e 1312:20d8 1312:2016 2d3c:00b8
            1312:22bc 34ef:0070 1224:0004"""
        addresses = "2f0e:041e 2f0e:066a 2f0e:0002"
    button_entry = "1000:3c8e" if demo else "1312:1b0e"
    rectangle_entry = "1fb6:d816" if demo else "3435:0020"
    for entry in graphics.split():
        if keep_focus and entry in (button_entry, rectangle_entry):
            continue
        trace.command(1, *address(entry), 4, b"\xb8\x01\x00\xcb")
    # Record the original selector's enable/disable request for the Send button.
    # BP+6 is the button ID and BP+8 is its state in the 16-bit far call.
    record_button = bytes.fromhex("55 89 e5 83 7e 06 1b 75 06 8b 46 08 a3 30 06 b8 01 00 5d cb")
    if not keep_focus:
        trace.command(1, *address(button_entry), len(record_button), record_button)
    return [address(entry) for entry in addresses.split()]


def event(trace, entry, args=()):
    trace.command(10, *entry, len(args)*2, words(args))


def compare(lib, edition, research, dosbox):
    demo = int(edition == "demo-1.02")
    seg = 0x8858 if demo else 0x9392
    city_ptr, roster = (0x67e8,0xa8d6) if demo else (0x737e,0xb6b2)
    base = PRODUCTION[edition][2]
    players = 0x17da if demo else 0x20de
    map_seg,side = VERSIONS[edition][4], VERSIONS[edition][7]
    events = HUMAN[edition][3]
    trace = Trace()
    opening, select, destination = setup(trace, edition)
    results = set()
    for case in range(64):
        g = SavedGame()
        world = g.prod
        tiles = (ct.c_uint16*(109*156))()
        world.tiles, world.player = tiles, case%8
        for i,c in enumerate(world.cities):
            c.x,c.y,c.owner = 4+(i%10)*8,6+(i//10)*9,15
        city, other = world.cities[1], world.cities[73]
        city.owner = other.owner = world.player
        for u in (0,2,3,5,7,9):
            city.unused26[u],city.unused26[10+u],city.cost[u]=1,5+(u%3),8
        city.type,city.elapsed,city.remaining = 3,4,2
        city.vector,city.vx,city.vy = 1,world.cities[19].x,world.cities[19].y
        choice = case % 16
        funds = 7 if choice in (4,14) else 8
        struct.pack_into("<h",g.players,world.player*20+2,funds)
        g.enhance[world.player] = int(not demo and case//16%2==0)
        g.city_counts[world.player] = 1 if choice == 5 else 2
        if choice in (7,8):
            for i in range(4 if choice==7 else 3):
                c = world.cities[i+4]
                c.vector,c.vx,c.vy=1,other.x,other.y
        x,y = other.x,other.y
        if choice == 9: x,y=city.x,city.y
        if choice == 10: other.owner=15
        dx,dy=(case//16)%2, (case//32)%2
        x,y=x+dx,y+dy
        tiles[y*109+x] = 0x56+dx+2*dy if choice!=11 else 0x55
        slot = 5 if choice==12 else 3 if choice==13 else case%3
        trace.group = f"city menu {case} choice {choice}"
        trace.write(base,bytes(world.cities))
        trace.write(side, words([world.player]))
        trace.write(0x17aa if demo else 0x20ae,bytes(g.city_counts))
        trace.write(players,bytes(g.players))
        if not demo: trace.write(0x209e,bytes(g.enhance))
        trace.write(0x42+2*(y*109+x),words([tiles[y*109+x]]),map_seg)
        menu = CityMenu()
        assert lib.w1_open_city_orders(ct.byref(menu),ct.byref(world),1)
        trace.invoke(opening,[base+100],1)
        trace.expect(0x7c,words([menu.count,menu.slot]),seg)
        trace.expect(roster,words(menu.types[:menu.count]))
        if choice != 3:
            assert lib.w1_select_city_unit(ct.byref(menu),slot)
            trace.write(0x0630, words([0]))
            event(trace,select,[slot,0])
            trace.expect(0x7e,words([menu.slot]),seg)
            trial = CityMenu.from_buffer_copy(menu)
            can_send = lib.w1_choose_city_vector(ct.byref(trial),ct.byref(g))
            trace.expect(0x0630, words([1 if can_send else 2]))
        if choice in (0,3,4,15):
            result=lib.w1_build_selected_city_unit(ct.byref(menu),demo,ct.byref(g))
            event(trace,events,[0x1a])
        elif choice == 1:
            lib.w1_stop_city_order(ct.byref(menu),ct.byref(world))
            event(trace,events,[0x1c])
            result="stop"
        elif choice == 2:
            lib.w1_close_city_orders(ct.byref(menu))
            event(trace,events,[0x1d])
            result="exit"
        elif lib.w1_choose_city_vector(ct.byref(menu),ct.byref(g)):
            event(trace,events,[0x1b])
            event(trace,destination,[x,y])
            result=lib.w1_send_selected_city_unit(ct.byref(menu),demo,ct.byref(g),x,y)
        else:
            assert choice in (5,13)
            result = "single city" if choice == 5 else "navy"
        results.add(result)
        trace.expect(city_ptr,words([0 if menu.mode==0 else base+100]))
        trace.expect(base,bytes(world.cities))
        trace.expect(players,bytes(g.players))
    assert {0,1,2,3,4,"stop","exit","navy","single city"} <= results
    if demo: assert 5 in results
    trace.execute(dosbox,research,edition)
    print(f"{edition}: 64 original menu sessions and {len(trace.checks)} checks matched.")


if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("library",type=Path)
    p.add_argument("--research",type=Path,required=True)
    p.add_argument("--dosbox",type=Path,required=True)
    a=p.parse_args()
    lib=ct.CDLL(str(a.library.resolve()))
    for edition in VERSIONS: compare(lib,edition,a.research.resolve(),a.dosbox.resolve())
