"""Replay the demo's final battle on the Windows board and compare its captions and save."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile
import time
import zipfile

from PIL import Image, ImageChops
import win32con
import win32gui

from check_board_window import capture
from replay_board_saves import replay
from compare_board_overlays import Picture, bytes_of
from compare_world_start import extract
from compare_war_report import ReportText


def caption_masks(lib, pictures, tables):
    factions = tables.index(b"W1ADVICE")+10+12*16
    suffixes = tables.index(b"W1BATTXT")+10
    widths = tables.index(b"W1WINREP")+10
    info = ReportText()
    info.widths[:] = tables[widths:widths+96]
    font, frame = Picture(), Picture()
    assert lib.w1_load_ilbm_pixels(ct.byref(font),bytes(pictures/"FANT.LBM"))
    assert lib.w1_create_picture(ct.byref(frame),640,200)
    masks = {}
    try:
        for side in range(8):
            name = bytes(tables[factions+20*side:factions+20*side+20]).split(b"\0")[0]
            for kind in range(3):
                suffix = bytes(tables[suffixes+40*kind:suffixes+40*kind+40]).split(b"\0")[0]
                caption = name+suffix
                lib.w1_draw_war_notice(ct.byref(frame),ct.byref(font),ct.byref(info),caption,1)
                raw = bytes_of(frame)
                mask = Image.new("1",(640,200))
                for plane in range(4):
                    bits = Image.frombytes("1",mask.size,raw[plane*16000:(plane+1)*16000])
                    if plane < 2: bits = ImageChops.invert(bits)
                    mask = ImageChops.logical_or(mask,bits)
                masks[mask.crop((8,167,632,199)).tobytes()] = caption.decode()
    finally:
        lib.w1_release_picture(ct.byref(font))
        lib.w1_release_picture(ct.byref(frame))
    return masks


def compare(args):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        with zipfile.ZipFile(args.research/"references/WARLRD.ZIP") as archive:
            for sheet in ("MAIN","STRAT","SCENERY","ARMIES","CURS","FONTS","FANT"):
                name = sheet+".LBM"
                (folder/name).write_bytes(archive.read(name))
        tables = extract(args.research/"decompilation/demo-1.02/WARDEMO.mz.exe")[1]
        scenario = folder/"SCEN.DAT"
        scenario.write_bytes(tables)
        lib = ct.CDLL(str(args.library))
        masks = caption_masks(lib,folder,tables)
        def inspect(window,_):
            # Preserve the board's aspect ratio and sample each source pixel at its center.
            left,top,right,bottom = win32gui.GetWindowRect(window)
            _,_,width,height = win32gui.GetClientRect(window)
            win32gui.SetWindowPos(window,0,0,0,right-left-width+1280,bottom-top-height+960,
                                  win32con.SWP_NOMOVE|win32con.SWP_NOACTIVATE|win32con.SWP_NOZORDER)
            win32gui.PostMessage(window,win32con.WM_SYSKEYDOWN,ord("E"),1<<29)
            messages = []
            deadline = time.monotonic()+15
            while time.monotonic() < deadline:
                image = capture(window).resize((640,200),Image.Resampling.NEAREST).crop((8,167,632,199))
                background = Image.new("RGB",image.size,image.getpixel((0,0)))
                delta = ImageChops.difference(image,background)
                mask = delta.convert("L").point(lambda value: 255 if value else 0,mode="1")
                caption = masks.get(mask.tobytes())
                if caption and (not messages or caption != messages[-1]):
                    messages.append(caption)
                    if len(messages) == 2:
                        win32gui.PostMessage(window,win32con.WM_KEYDOWN,ord("X"),0)
                    elif len(messages) > 2:
                        win32gui.PostMessage(window,win32con.WM_LBUTTONDOWN,1,100 | (100 << 16))
                        win32gui.PostMessage(window,win32con.WM_LBUTTONUP,0,100 | (100 << 16))
                    # Let the first caption expire naturally.
                elif not caption and len(messages) == 4:
                    break
                time.sleep(.02)
            assert messages == ["Elvallie: you are being attacked!", "Elvallie: you have lost!",
                                "Horse Lords: you are being attacked!", "Horse Lords: you have lost!"], messages

        expected = (args.checkpoints/"T28.SAV").read_bytes()
        replay(args.windows,args.dos,scenario,folder,args.dosbox,
               [(args.checkpoints/"T27.SAV",expected,97,b"\0\x12")],inspect)
        print("Demo turn 28: four battle captions matched on Windows and both graphical builds matched the original save.")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("research","library","windows","checkpoints","dos","dosbox"):
        p.add_argument(name,type=lambda s:Path(s).resolve())
    compare(p.parse_args())
