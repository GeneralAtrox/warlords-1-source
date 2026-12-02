"""Compare first-turn saves written by the native and DOS builds with the original games."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile

from compare_armies import VERSIONS
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_recruitment import LAYOUT, setup_display
from compare_saves import LAYOUT as SAVES
from compare_world_start import STARTS, extract

def compare(edition,args):
    research=args.research.resolve()
    demo=int(edition=="demo-1.02")
    exe=research/edition/EDITIONS[edition][0]
    image=exe.read_bytes()
    refs=research.parent/"references"
    if demo:
        with zipfile.ZipFile(refs/"WARLRD.ZIP") as archive: original_map=archive.read("ILLURIA.MAP")
    else:original_map=(refs/"local-builds/retail-dos-2.10/ILLURIA.MAP").read_bytes()
    _,tables=extract(exe)
    _,save,filename,slot,label,_,_,_,ds=SAVES[edition]
    _,_,name_entry,event,human_turn,ai_turn,_,_,name_buf,_=LAYOUT[edition]
    seg_word=VERSIONS[edition][5]
    t=Trace();t.capture("seg",seg_word,2);t.execute(args.dosbox.resolve(),research,edition)
    base=struct.unpack("<H",t.captures["seg"])[0]-struct.unpack_from("<H",image,ds+seg_word)[0]
    with tempfile.TemporaryDirectory() as temp:
        folder=Path(temp)
        (folder/"ILLURIA.MAP").write_bytes(original_map)
        (folder/"SCEN.DAT").write_bytes(tables)
        if args.dos_build:shutil.copyfile(args.dos_build,folder/"W1NEW.EXE")
        commands=["@echo off"]
        total=0
        for case in range(8):
            side=case
            human=case%2==0
            seed=(1,100,173,1990,2,158,909,77)[case]
            entered="Alaric" if case%4==0 else ""
            cli=["SCEN.DAT","ILLURIA.MAP",str(seed),f"N{case}.SAV","--first-turn",str(side),"human" if human else "computer"]
            if human and entered:cli.append(entered)
            subprocess.run([str(args.native.resolve()),*cli],cwd=folder,input="\n",text=True,check=True,stdout=subprocess.DEVNULL)
            trace=Trace();trace.group=f"{edition} side {side}, human {human}"
            following=setup_display(trace,demo,base,name_entry)
            if not human:
                for entry in following:trace.command(1,*entry,4,b"\xb8\x01\x00\xcb")
            trace.invoke(STARTS[edition][0],(),1)
            sides=[int(i==4) for i in range(8)] if demo else [1]*8
            sides[side]=int(human)
            trace.write(0x7358 if demo else 0x7e86,words(sides))
            if demo:trace.write(0x7368,words([1,0,3,1,3,3,3,3]))
            trace.write(EDITIONS[edition][-1],struct.pack("<I",seed))
            trace.command(10,*STARTS[edition][3],0)
            trace.invoke(human_turn if human else ai_turn,(side,),1)
            if human:
                if entered:trace.write(name_buf,entered.encode()+b"\0")
                trace.command(10,*event,2,words([0x1e]))
            trace.write(filename,b"ORIGINAL.SAV\0");trace.write(slot,words([0]))
            trace.write(label,b"Illuria".ljust(16,b"\0"));trace.invoke(save,(),1)
            original=trace.execute(args.dosbox.resolve(),research,edition,files={"ILLURIA.MAP":original_map},
                                    output_files=("ORIGINAL.SAV",))["ORIGINAL.SAV"]
            result=(folder/cli[3]).read_bytes()
            if original!=result:
                off=next((i for i,(a,b) in enumerate(zip(original,result)) if a!=b),min(len(original),len(result)))
                raise AssertionError(f"{trace.group}: at {off:#x}, DOS {original[off:off+16].hex()} native {result[off:off+16].hex()}")
            total+=len(original)
            cli[3]=f"D{case}.SAV"
            command="W1NEW "+" ".join(cli)
            if human and not entered:
                commands+=["echo.>ENTER.TXT"]
                command+=" < ENTER.TXT"
            commands+=[command,"if errorlevel 1 goto done"]
        if args.dos_build:
            commands+=["echo passed>PASS.TXT",":done"]
            (folder/"RUN.BAT").write_bytes(("\r\n".join(commands)+"\r\n").encode("ascii"))
            cfg=folder/"dosbox.conf"
            cfg.write_text("[cpu]\ncycles=max\n[mixer]\nnosound=true\n[autoexec]\nmount c .\nc:\ncall RUN.BAT\nexit\n")
            subprocess.run([str(args.dosbox.resolve()),"-noconsole","-conf",str(cfg)],cwd=folder,timeout=120,check=True,
                           env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy"),
                           creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0),stdout=subprocess.DEVNULL)
            assert (folder/"PASS.TXT").exists()
            for case in range(8):assert (folder/f"N{case}.SAV").read_bytes()==(folder/f"D{case}.SAV").read_bytes()
        print(f"{edition}: 8 complete saves ({total} bytes) match the original after recruitment.")

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native",type=Path);parser.add_argument("--research",required=True,type=Path)
    parser.add_argument("--dosbox",required=True,type=Path);parser.add_argument("--dos-build",type=Path)
    args=parser.parse_args()
    for version in LAYOUT:compare(version,args)
