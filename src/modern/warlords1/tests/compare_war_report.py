"""Compare every pixel of the original DOS Winning panel, including its two palette paths."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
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
            t.execute(dosbox,root/"decompilation",ed,files={name:raw})
            print(f"{ed}: all four planes matched in six complete Winning reports and {2*len(messages)} end messages")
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
