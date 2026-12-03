"""Drive a DOS board with timed BIOS keys, mouse button transitions and Alt state."""

import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_board_turns import verify


def dos_input(events, pointer=(0, 0)):
    """A test resident adds scan codes to the BIOS keyboard buffer and supplies INT 33h state."""
    # Each sample can override the initial pointer position for drag-and-release sequences.
    samples = [(*event, *pointer) if len(event) == 4 else event for event in events]
    actions = b"".join(struct.pack("<HHBBHH", *sample) for sample in samples)
    asm = f"""
        mov ax,0x351c; int 0x21; mov [old],bx; mov [old+2],es
        lea dx,[tick]; mov ax,0x251c; int 0x21
        lea dx,[mouse]; mov ax,0x2533; int 0x21
        mov dx,0x60; mov ax,0x3100; int 0x21
        mouse:
        cmp ax,0; je reset; cmp ax,3; je read; iret
        reset:
        mov word ptr cs:[now],0; mov word ptr cs:[active],1
        mov ax,0xffff; mov bx,2; iret
        read:
        mov bx,cs:[buttons]; mov cx,cs:[px]; mov dx,cs:[py]; iret
        tick:
        pushf; pusha; push es
        cmp word ptr cs:[active],1; jne finish
        inc word ptr cs:[now]
        mov si,cs:[position]; mov dx,cs:[now]; cmp dx,cs:[si]; jb finish
        mov ax,0x40; mov es,ax
        and byte ptr es:[0x17],0xf7
        mov al,cs:[si+5]; or byte ptr es:[0x17],al
        mov al,cs:[si+4]; xor ah,ah; mov cs:[buttons],ax
        mov ax,cs:[si+6]; mov cs:[px],ax; mov ax,cs:[si+8]; mov cs:[py],ax
        mov ax,cs:[si+2]; or ax,ax; jz advance
        mov bx,es:[0x1c]; mov dx,bx; add dx,2
        cmp dx,0x3e; jb room; mov dx,0x1e
        room: cmp dx,es:[0x1a]; je finish
        mov es:[bx],ax; mov es:[0x1c],dx
        advance: add si,10; mov cs:[position],si
        cmp word ptr cs:[si],0xffff; jne finish; mov word ptr cs:[active],0
        finish: pop es; popa; popf; .byte 0x2e,0xff,0x2e; .word old
        old: .long 0
        px: .word {pointer[0]}
        py: .word {pointer[1]}
        buttons: .word 0
        active: .word 0
        now: .word 0
        position: .word events
        events:
        .byte {",".join(str(x) for x in actions)},255,255
    """
    result = bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(asm, addr=0x100)[0])
    assert len(result) + 256 < 0x600
    return result


def replay_mouse_and_keys(a, table, cases, center, empty):
    suffix = ".LBM" if a.edition == "demo-1.02" else ".PCK"
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        shutil.copyfile(a.dos, folder / "WARLORDS.EXE")
        shutil.copyfile(a.base, folder / "BASE.SAV")
        shutil.copyfile(table, folder / "SCEN.DAT")
        for stem in ("MAIN", "STRAT", "SCENERY", "ARMIES", "CURS", "FONTS", "FANT"):
            shutil.copyfile(a.pictures / (stem + suffix), folder / (stem + suffix))
        batch = ["@echo off"]
        for i, case in enumerate(cases):
            steps, mode, pending = case.steps, case.mode, case.confirm
            # A real BIOS key uses the scan in AH and ASCII in AL.
            at = 15
            events = []

            def queue(delay, scan=0, buttons=0, alt=0):
                nonlocal at
                at += delay
                events.append((at, scan, buttons, 8 if alt else 0))

            queue(0, 0x316E)
            queue(4, 0x0C2D)
            for j, (key, _, alt) in enumerate(steps):
                gap = 24 if mode in ("slow", "mouse-mask") and j else 2
                if mode in ("mouse-fast", "mouse-alt", "mouse-mask"):
                    queue(gap, buttons=key if mode == "mouse-mask" else 1, alt=alt)
                    queue(1)
                else:
                    queue(gap, {0x143: 0x4300, 43: 0x0D2B}[key], alt=alt)
            queue(4, 0x1071)
            if pending:
                queue(3, 0x1579)
            queue(3, 0x011B)
            (folder / f"I{i}.COM").write_bytes(
                dos_input(events, empty if mode == "mouse-away" else center)
            )
            batch += [
                f"i{i}.com",
                f"warlords scen.dat . base.sav D{i}.SAV --seed 71",
                "if errorlevel 1 goto done",
            ]
        batch += ["echo ok>pass.txt", ":done", ""]
        (folder / "PLAY.BAT").write_bytes("\r\n".join(batch).encode())
        conf = folder / "PLAY.CONF"
        conf.write_text(
            "[sdl]\nfullscreen=false\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n"
            "[autoexec]\nmount c .\nc:\ncall play.bat\nexit\n"
        )
        subprocess.run(
            [a.dosbox, "-noconsole", "-conf", conf],
            cwd=folder,
            check=True,
            timeout=100,
            creationflags=subprocess.CREATE_NO_WINDOW,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
        )
        assert (folder / "PASS.TXT").is_file()
        for i, row in enumerate(cases):
            try:
                verify(folder / f"D{i}.SAV", row.save)
            except AssertionError as e:
                raise AssertionError((a.edition, row.name, str(e))) from e
