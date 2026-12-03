"""Compare the original DOS reports and strategic army markers in both palette paths."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile
import zipfile

from compare_armies import Army, VERSIONS
from compare_board_overlays import Picture, bytes_of
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import Production, City, LAYOUT as PRODUCTION
from compare_production_report import INFO
from compare_saves import LAYOUT
from compare_terrain_view import addresses, check_planes
from compare_turns import branch


class ReportText(ct.Structure):
    _fields_=[("widths",ct.c_uint8*96),("title",ct.c_char*12)]


def compare(lib,root,installation,dosbox,demo):
    ed="demo-1.02" if demo else "retail-2.10"
    image=(root/"decompilation"/ed/EDITIONS[ed][0]).read_bytes()
    ds=LAYOUT[ed][-1]
    name="FANT.LBM" if demo else "FANT.PCK"
    if demo:
        with zipfile.ZipFile(root/"references/WARLRD.ZIP") as z: raw=z.read(name)
    else: raw=(installation/"PICTS"/name).read_bytes()
    widths=0x1d62 if demo else 0x2668
    title=0x608e if demo else 0x6c24
    info=ReportText()
    info.widths[:]=image[ds+widths:ds+widths+96]
    info.title=image[ds+title:ds+title+12].split(b"\0")[0]
    assert info.title==b"Winning"
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/name
        path.write_bytes(raw)
        font,canvas=Picture(),Picture()
        if demo: assert lib.w1_load_ilbm_pixels(ct.byref(font),bytes(path))
        else: assert lib.w1_load_packed_picture(ct.byref(font),b"",bytes(path))
        assert lib.w1_create_picture(ct.byref(canvas),640,200)
        try:
            t=Trace()
            conf,load,allocate,*_=addresses(demo)
            big=0x434 if demo else 0x474
            screen,ctx=0x1e00,0x1e40
            t.command(10,*conf,2,words([1]))
            t.write(big,bytes(30))
            t.write(0x1f00,b"\0"+name.encode()+b"\0")
            t.invoke(load,(big,0x1f01) if demo else (big,0x1f00,0x1f01),0 if demo else 1)
            t.write(screen,bytes(30))
            t.invoke(allocate,(screen,640,200),1)
            t.write(0x1baa if demo else 0x24b0,words([1]))
            t.write(0xa0c6 if demo else 0xae2e,words([ctx]))
            t.write(0xa014 if demo else 0xad76,words([ctx]))
            t.write(ctx,words([screen,0,0])+bytes(80))
            # The display-adapter detector sets this for both supported planar modes.
            t.write(0x7bd8 if demo else 0x8712,words([1]))
            # Stop the message routine at its normal wait for player input.
            # Its unmodified font selection, centered text and panel draw have run.
            branch(t,0 if demo else 0x312,0x40e0 if demo else 0x207a,0x4139 if demo else 0x20d3)
            for vga in (0,1):
                t.write(0x7bdc if demo else 0x8716,words([vga]))
                t.command(10,*((0,0x7568) if demo else (0x870,0xc)),0)
                # Draw the real save-table descriptors against an identical nonuniform canvas.
                for enabled in (0, 1):
                    for plane in range(4):
                        initial = bytes(((i + plane * 37) % 251 for i in range(16000)))
                        ct.memmove(canvas.planes[plane], initial, len(initial))
                        t.write(0, initial, screen + 10 + plane * 2)
                    t.write(ctx + 2, words([119, 33]))
                    for ident in (32, 34, *range(36, 44)):
                        entry = (0xc58 if demo else 0xece) + (ident - 31) * 22
                        t.write(entry + 4, words([enabled]))
                        t.command(10, *((0, 0x58e2) if demo else (0x69c, 0x004c)), 2, words([entry]))
                        lib.w1_draw_save_button(ct.byref(canvas), ct.byref(font), info.widths,
                                                ident, enabled, vga, 119, 33)
                    check_planes(t, screen, bytes_of(canvas))
                    t.write(ctx + 2, words([0, 0]))
                for n,values in enumerate(((0,1,2,3,4,7,8,9),(400,450,499,500,10,15,16,17),
                                           (500,129,254,255,256,34,1,0))):
                    t.group=f"{ed} vga {vga} case {n}"
                    for plane in range(4):
                        data=bytes(((i*17 + plane*61 + n*67)%251 for i in range(16000)))
                        ct.memmove(canvas.planes[plane],data,len(data))
                        t.write(0,data,screen+10+2*plane)
                    t.command(10,*((0xfb6,0x6b48) if demo else (0x1d3c,0)),0)
                    t.command(10,*((0xfb6,0x8744) if demo else (0x1e41,0xb48)),2,words([title]))
                    for side,score in enumerate(values):
                        t.command(10,*((0xfb6,0x87f2) if demo else (0x1e41,0xbf6)),4,words([side,score]))
                    scores=(ct.c_int16*8)(*values)
                    lib.w1_draw_war_report(ct.byref(canvas),ct.byref(font),ct.byref(info),scores,vga)
                    check_planes(t,screen,bytes_of(canvas))
                messages=(0x2bcd,0x2bf1,0x2c16,0x2c34,0x2c5a,0x2c82,0x2cbb,0x2cdb,0x2a20,0x2a4e) if demo else (
                    0x34ab,0x34cf,0x34f4,0x3512,0x3538,0x355c,0x357a,0x359c,0x35de,0x35fe,0xb6c)
                for ptr in messages:
                    t.group=f"{ed} centered message {ptr:04x} palette {vga}"
                    t.command(10,*((0,0x4086) if demo else (0x312,0x2016)),2,words([ptr]))
                    msg=image[ds+ptr:ds+ptr+70].split(b"\0")[0]
                    lib.w1_draw_war_notice(ct.byref(canvas),ct.byref(font),ct.byref(info),msg,vga)
                    check_planes(t,screen,bytes_of(canvas))
                # Execute the computer battle message renderer, including the original
                # font, panel clear and blit. Only the final input wait returns immediately.
                timed = (0xfb6,0x51de) if demo else (0x19b2,0xa6a)
                wait = (0,0xacf0) if demo else (0xc65,0x1bf)
                t.command(1,*wait,1,b"\xcb")
                for caption in (b"Lord Bane: you are being attacked!",b"The Sirians: you are victorious!",
                                b"Marcus has won the battle!",b"The Grey Dwarves: you have lost!",None):
                    ptr = 0x1210 if caption is not None else 0
                    if caption is not None: t.write(ptr,caption+b"\0")
                    t.group=f"{ed} timed battle message {caption} palette {vga}"
                    t.command(10,*timed,4,words([ptr,30]))
                    if caption is not None:
                        lib.w1_draw_war_notice(ct.byref(canvas),ct.byref(font),ct.byref(info),caption,vga)
                    check_planes(t,screen,bytes_of(canvas))
            # Drive the report keys through the actual keyboard decoder and action table.
            # Keep the completed report on our offscreen picture instead of waiting
            # for input and restoring the ordinary map panel.
            from compare_city_orders import address, event
            for entry in (("1000:5c1c", "1000:4086", "1fb6:6c00", "1000:aa90") if demo else
                          ("16c7:0150", "1312:2016", "2d3c:00b8", "1b90:0caa")):
                t.command(1, *address(entry), 4, bytes.fromhex("b8 01 00 cb"))
            player_base = 0x17da if demo else 0x20de
            treasury = bytes(160)
            armies = (Army * 525)()
            world = Production()
            world.pool = armies
            for i, unit in enumerate(armies):
                unit.owner = i % 8 if i < 20 else 2
                unit.x, unit.y = i % 5, i % 4
            armies[0].x, armies[1].x, armies[2].owner, armies[3].x = -1, 108, -1, -1
            armies[1].y, armies[7].x, armies[7].y = 155, 108, 155
            army_segment = 0x8850 if demo else 0x938a
            army_high = 0x9f6a if demo else 0xacc8
            report_armies = address("1fb6:8298" if demo else "2e41:069c")
            lib.w1_draw_report_armies.restype = ct.c_int16
            for vga in (0, 1):
                t.write(0x7bdc if demo else 0x8716,words([vga]))
                event(t, address("1000:7568" if demo else "1870:000c"))
                for amounts in ((-32768,-1,0,1,19,20,39,40),(59,60,9980,9999,10000,10019,10020,32767)):
                    players = bytearray(treasury)
                    for side, gold in enumerate(amounts):
                        struct.pack_into("<h", players, 20*side+2, gold)
                    t.write(player_base, bytes(players))
                    t.write(0x958 if demo else 0xb8c,words([1]))
                    t.write(0x960 if demo else 0xb94,bytes(2))
                    event(t, address("1000:29c6" if demo else "1312:0540"), [ord("g"),0])
                    t.expect(0xbc12, words([0x22]), 0x878e if demo else 0x92b8)
                    t.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                    native_players = (ct.c_ubyte * len(players)).from_buffer_copy(players)
                    lib.w1_draw_gold_report(ct.byref(canvas),ct.byref(font),ct.byref(info),native_players,vga)
                    check_planes(t,screen,bytes_of(canvas))
                for counts in ((0,1,2,3,4,5,6,7),(80,0,0,0,0,0,0,0),(9,10,11,12,13,14,10,1)):
                    t.write(0x17aa if demo else 0x20ae, words(counts))
                    event(t, address("1000:29c6" if demo else "1312:0540"), [ord("s"),0])
                    t.expect(0xbc12, words([0x23]), 0x878e if demo else 0x92b8)
                    t.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                    city_counts = (ct.c_int16*8)(*counts)
                    lib.w1_draw_cities_report(ct.byref(canvas),ct.byref(font),ct.byref(info),city_counts,vga)
                    check_planes(t,screen,bytes_of(canvas))
                t.write(0, bytes(armies), army_segment)
                for high in (0, 20, len(armies)):
                    world.high = high
                    t.write(army_high, words([high]))
                    t.group = f"{ed} Armies report palette {vga}, {high} slots"
                    for side in range(8):
                        count = lib.w1_draw_report_armies(None, ct.byref(world), side, vga)
                        t.invoke(report_armies, [side, 0], count)
                    for plane in range(4):
                        data = bytes((i*17 + plane*61 + high) % 251 for i in range(16000))
                        ct.memmove(canvas.planes[plane], data, len(data))
                        t.write(0, data, screen+10+2*plane)
                    event(t, address("1000:29c6" if demo else "1312:0540"), [ord("a"),0])
                    t.expect(0xbc12, words([0x25]), 0x878e if demo else 0x92b8)
                    t.invoke(address("1fb6:5d2e" if demo else "2c5c:000c"), [], 1)
                    lib.w1_draw_armies_report(ct.byref(canvas), ct.byref(font), ct.byref(info), ct.byref(world), vga)
                    check_planes(t, screen, bytes_of(canvas))
            # Let the original delivery routine compose, measure and paint a real arrival.
            # Stub the map redraw, buttons and input so the caption remains on our canvas.
            for entry in INFO[ed][-1][:3]:
                t.command(1, *entry, 1, b"\xcb")
            button, poll, deliver = (("1fb6:26ec", "1fb6:25ac", "1fb6:22c8") if demo else
                                     ("277d:06aa", "277d:056a", "277d:0286"))
            t.command(1, *address(button), 1, b"\xcb")
            t.command(1, *address(poll), 4, bytes.fromhex("b8 01 00 cb"))
            tile_seg, army_seg, high, side = VERSIONS[ed][4:8]
            cities, corners = PRODUCTION[ed][2], PRODUCTION[ed][5]
            city = City()
            city.x, city.y, city.owner = 42, 37, 1
            city.name[:5] = b"Port\0"
            t.write(cities, bytes(city))
            t.write(corners, words([0, 1, 0, 1, 0, 0, 1, 1]))
            t.write(high, words([1]))
            t.write(side, words([1]))
            for vga in (0, 1):
                t.group = f"{ed} vector arrival caption, palette {vga}"
                t.write(0x7bdc if demo else 0x8716, words([vga]))
                event(t, address("1000:7568" if demo else "1870:000c"))
                unit = Army()
                unit.x, unit.y, unit.type, unit.owner = -1, -1, 0, 1
                unit.serial, unit.destination_y = 23, 101
                t.write(0, bytes(unit), army_seg)
                t.write(0x42 + 2 * (109 * city.y + city.x), bytes(2), tile_seg)
                for plane in range(4):
                    pattern = bytes((i * 17 + plane * 23) % 251 for i in range(16000))
                    ct.memmove(canvas.planes[plane], pattern, len(pattern))
                    t.write(0, pattern, screen+10+2*plane)
                event(t, address(deliver), [0])
                ptr = ds + struct.unpack_from("<H", image, ds + INFO[ed][4])[0]
                unit_name = image[ptr:image.index(0, ptr)]
                caption = b"Port 23rd " + unit_name + b" reaches Port"
                lib.w1_draw_notice_caption(ct.byref(canvas), ct.byref(font), ct.byref(info), caption, 172, vga)
                check_planes(t, screen, bytes_of(canvas))
            t.execute(dosbox,root/"decompilation",ed,files={name:raw})
            print(f"{ed}: all four planes matched in six Winning, four Gold, six Cities and six Armies reports and {2*len(messages)} end messages plus ten timed battle frames and two vector arrival captions")
        finally:
            lib.w1_release_picture(ct.byref(canvas))
            lib.w1_release_picture(ct.byref(font))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("research","installation","dosbox","library"): p.add_argument(key,type=Path)
    p.add_argument("--edition",choices=EDITIONS)
    a=p.parse_args()
    lib=ct.CDLL(str(a.library.resolve()))
    for ed in ([a.edition] if a.edition else EDITIONS):
        compare(lib,a.research,a.installation,a.dosbox,ed=="demo-1.02")
