# Commodore Amiga Warlords I — Archival Comparison with DOS

An archival comparison of the Commodore Amiga 68000 releases (**v1.04** and **v2.04**, Disk 1 of 2 OFS floppy images) against the DOS **Demo 1.02** and **Retail 2.10** binaries reconstructed in this repository.

No original Amiga binaries or assets are committed. The executables were unpacked from the OFS `.adf` images, parsed as Amiga Hunk executables (`0x000003f3`), flattened with all `RELOC32` fixups applied (`base = 0x10000`), and inspected with **Zword v0.2.3** (`firmware select --arch m68k --base 0x10000 --entry 0x10000 --abi gcc`).

---

## 1. Binary & Toolchain Overview

| Property | Amiga v1.04 (`WARLORDS`) | Amiga v2.04 (`wl`) | DOS Demo 1.02 (`WARDEMO.EXE`) | DOS Retail 2.10 (`WARLORDS.EXE`) |
|---|---|---|---|---|
| **CPU / Architecture** | Motorola 68000 (big-endian) | Motorola 68000 (big-endian) | 8086 16-bit real mode (little-endian) | 8086 16-bit real mode (little-endian) |
| **Executable format** | Amiga Hunk (`99` hunks) | Amiga Hunk (`104` hunks) | DOS MZ (Microsoft C medium model) | DOS MZ (Microsoft C medium model) |
| **Executable size** | 236,748 bytes (`308,496` flattened) | 262,972 bytes (`333,328` flattened) | 164 KB load image | 222 KB load image |
| **`RELOC32` fixups** | 4,484 | 4,884 | Segment relocations | Segment relocations |
| **Zword v0.2.3 68k sweep** | — | `605` candidate functions (`29,148` insns from `0x10000`) | N/A (Ghidra/Capstone/Unicorn) | N/A (Ghidra/Capstone/Unicorn) |
| **Symbol tables** | Only `amiga.lib` OS stubs (hunks `91–98`); game hunks `0–90` stripped | Only `amiga.lib` OS stubs (hunks `96–103`); game hunks `0–95` stripped | Stripped | Stripped |

### Retained `HUNK_SYMBOL` Stubs (AmigaOS SDK Only)
Both `v1.04` and `v2.04` preserve `HUNK_SYMBOL` tables exclusively for linked AmigaOS library glue (`dos.library`, `exec.library`, `graphics.library`, `intuition.library`, `diskfont.library`, and `amiga.lib`'s `_RangeSeed` / `_RangeRand` / `_FastRand`). All game code hunks are stripped, so the Amiga binaries contain **no** original game function names.

---

## 2. Notable Differences vs. DOS Retail 2.10

### Audio & Music
- **Amiga v1.04** credits `"Thanks to Teijo Kinnunen"` / `"MED, for music!"` (OctaMED tracker playback via `audio.device`) alongside raw `.scf` sampled sound files (`title/titlesound.scf` 86,208 B, `sound/drumroll.scf` 31,208 B — `.scf` for Steve C. Fawkner).
- **Amiga v2.04** removes the `audio.device` / MED credit strings while retaining `titlesound.scf` and `drumroll.scf`. Both Amiga versions omit the `"Sound On"` / `"Sound Off"` menu command (the on-disk `AMIGA WARLORDS INFO!` notes: *"If you want a quiet game, you can always turn the volume down!"*).
- **DOS Retail 2.10** ships no active background music (its 3-voice PC-speaker tune has zero callers) and mixes `.SJH` sampled effects with a 4-channel PC-speaker beep sequencer.

### Graphics, Palette & Disk Assets
- **Asset format:** Amiga stores raw graphics in `.scf` files (`title/title.scf` 64,000 B, `pics/screen.scf` 64,000 B, `pics/setup.scf` 70,080 B, `pics/armypic.scf` 16,320 B) and loads the Illuria map from Disk 2 as `WarLordsII:map/pelgor.map` (DOS uses `.LBM` in Demo 1.02, `.PCK` in Retail 2.10, and `SCENARIO.DAT`).
- **Faction colors:** Amiga assigns different side colors than the DOS manual/EGA palette:
  - Sirians (white), Storm Giants (yellow), Grey Dwarves (orange), Orcs of Kor (red), Elvallie (green), Selentines (dark blue), Horse Lords (light blue), Lord Bane (black).
- **Production report visualization:** `AMIGA WARLORDS INFO!` (v1.04) documents color-coded city vectoring on the Production Report: red = not producing, white = producing/not sending, yellow box + matching color = sending city, white box + matching color = receiving city.

### Menus, UI & Gameplay Strings
- **Menu placement:** On Amiga, `Observe On` / `Observe Off` sit on the **Turn** menu rather than the **Game** menu, and `About` sits on the **Game** menu.
- **Amiga v2.04 additions over v1.04:**
  - Adds the **`Views` menu** with the same keyboard shortcuts as DOS Retail 2.10: `Stack - M`, `Production - L`, `Heroes - K`, `Ruins - J`, `Control - O`.
  - Adds `"Warning: Computer is in extra tough mode!"`, `"Thanks to YOU for all the new ideas!"`, `"Status of special locations..."`, and `Install_HD`.
  - Drops v1.04's truce/war strings (`"%s sign a truce with %s"`, `"%s declare war on %s"`).
- **Shared lore & rosters:** Both Amiga and DOS share the exact same hero name roster (`Byrhtnoth`, `Eadric`, `Wulfstan`, `Aelfere`, `Comte d'Trout`, `Brus sans Piti`, `Sir Lancelot`, `Sir Galahad`, `Duke Tintagel`, etc.) and regional names (`Western Lauredor`, `pelgor.map`).
