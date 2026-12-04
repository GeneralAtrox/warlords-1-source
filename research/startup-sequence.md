# Warlords I retail 2.10: launch to first human turn

Source of evidence: Ghidra listings in
`...\ResearchFiles\Warlords 1\decompilation\retail-2.10\functions\*.c`, plus my own
capstone disassembly of `WARLORDS.mz.exe` (image = file + 0x3000, segment 1000h at image 0) and
DGROUP strings/tables read from the same image. **DGROUP base = image offset 0x44C00** (DS:0x5A0 =
"picts\"). Far-call segments in raw disassembly are unrelocated (add 1000h).
Pictures were decoded (scratch only, not kept in the repo) with the project's PCK algorithm and the
game's own DAC tables to see what they show.

Tags: **READ** = seen in listing/disassembly/data at the address given. **INFERRED** = my reading,
not proven by the listing.

Ghidra's decompile of `launch_dos_game` 1260:0004 is wrong: it took the switch jump table at
1260:010A for code and pulled in bodies of unrelated functions (cases 0..0x13). Use the
disassembly summarised here, not that listing.

---

## 1. Start-up order (retail)

`main` → `launch_dos_game` 1260:0004 (args argc, argv).

| # | Address | What | Tag |
|---|---------|------|-----|
| 1 | 1260:0016 → 369d:0008 | BIOS INT 12h conventional memory → 0x8704. If < 240 KB returns -1 → prints DS:0x796 "Sorry, not enough memory to load game.\n" (39e5:09FA) and exit(1) (39e5:019C). Also stores memory class 1/3/5/7/9 in 0x8706. | READ |
| 2 | 1260:0036 → 1224:02EB | CPU speed measure → word 0x208A (`w1_measure_cpu_speed`). | READ |
| 3 | 1260:003E → 1224:0246 | Timer calibration, result kept in a local only (cached in 0x792). | READ |
| 4 | 1260:0046..0050 | Defaults: byte 0x9E66=1 (display descriptor request), 0x246E=0, 0x2470=0. | READ |
| 5 | 1260:0053..013B | Command-line switch loop (see 1a). | READ |
| 6 | 1260:019B → 369d:0085(0x9E66=1) | INT 10h AX=1A00h; if display code BL=7 or 8 (VGA mono/colour) sets 0x8716=1 (**VGA flag**). With argument 1 it sets 0x8712=1, 0x8710=1 and returns descriptor 1. | READ |
| 7 | 1260:01AA → 3845:0064(1) | `initialize_campaign_display` with descriptor 1 = the EGA 640x200 4-plane screen (BIOS mode 0Eh). Same mode on VGA; VGA only adds DAC palettes. | READ (call), INFERRED (mode 0Eh, from the project's description of 3845:0064) |
| 8 | 1260:01B2 | If 0x8712==0 and 0x8716==0: DS:0x87E "'WARLORDS' supports EGA and VGA only." and exit(1). Never fires with descriptor 1, which always sets 0x8712. | READ / INFERRED (never fires) |
| 9 | 1260:01D8 → 352b:0000 | Window/drawing context init. | READ |
| 10 | 1260:01DD | If switch `e` was given: 0x8716=0 (forces the EGA path even on VGA). | READ |
| 11 | 1260:01E9 | Text glyph callback 0xAE1E:0xAE20 = 105F:02EA (if 0x8712) else 105F:0090. Used by 16e8:022a, the plain-text message writer. 0x9E67=1. | READ |
| 12 | 1260:020A..0214 | `_initKybdInt`, `_initBrkInt`, `_initErrInt` (368a). | READ |
| 13 | 1260:0219 → 1000:0000 | `initialize_save_directory`: current dir → 0xB2E8 (root "\" on failure, trailing "\" added), copy to 0xA92C, then 1000:008E `w1_scan_saved_game_slots`, which sets **0xB28C = 1 if any saved game exists** (1000:008E lines 22/115). | READ |
| 14 | 1260:021E → 1224:0128 | Sound/timer services init (39e5:0264, 39d7:0030, 3952:0000). | READ |
| 15 | 1260:0223..0275 | Path = 0xB2E8 + "picts\" (DS:0x8A4) + "main.pck" (DS:0x8AB). 12ea:000A loads it into picture record 0x8CE. **No E-variant: EGA uses the same file.** | READ |
| 16 | 1260:027D | If not VGA (0x8716==0): 11a6:047A `remap_planar_picture_colors`(0x8CE, table DS:0x8EC). | READ |
| 17 | 1260:0294 → 1260:03D0(3) | `w1_apply_game_palette`(3). Only when 0x8716!=0: for i=15..0 calls 1260:0442 `w1_set_vga_dac_color`(reg, R,G,B) with R/G/B from word tables DS:0x940/0x9C0/0xA40 at index 16*n+i. reg = i for i<=7, i+8 for i>=8. Palettes: 0=board/setup, 1=BEG surrender, 2=HEAD No Quarter, 3=title. | READ |
| 18 | 1260:02B7 | Blit (callback [0xA6B0]) picture 0x8CE src (0,0) size [0x8D2]x[0x8D4] (640x200) → screen 0x880E at (0,0). **This is the title screen.** | READ |
| 19 | 1260:02C2 → 3845:094E | MAIN picture freed. | READ |
| 20 | 1260:02CE → 12ab:0048(3) | `dispatch_retail_sound_effect`(3). With 0xAC0==0 (default, DGROUP init 0) it calls 1fac:00F8 `play_sampled_effect`(3): if sound flag 0x208C!=0, loads effect 3 = **horn.sjh** (table DS:0x3BA0 + 3*10 → name DS:0x3B82) through 1fac:0282 (every byte +1), plays it through driver entry 2 (far ptr DS:0x3B94+2*4 = 1fe3:0139), restores the timer, and frees the sample unless (0x246E && effect==0). | READ |
| 21 | 1260:02D6 → 11a6:005A | `load_interface_pictures`, order: mouse.pck → 0x2EE (EGA remap DS:0x580) → duplicated to 0x438, freed; curs.pck → 0x348 → mask 0x366 (key 0xD) via 17f0:0662; fonts.pck → 0x456 and fant.pck → 0x474 (either missing → 11a6:0008 "could not find pck file" and exit); 17f0:000A(0x438,9,1); EGA remap DS:0x5FE on both fonts; scenery.pck (VGA) / escenery.pck (EGA) → 0x2EE → duplicated to 0x528. A load failure of mouse.pck → 1260:033C exit. | READ |
| 22 | 1260:02DB → 1870:000C | `initialize_campaign_bitmap_fonts` (7 fonts from 24-px bands + title font). | READ |
| 23 | 1260:02E0..02FC | 3435:0020 rect (0,0,9,11); 17f0:0022 `initialize_campaign_pointer`(rect, mouse_off), where mouse_off = switch `x`. | READ |
| 24 | 1260:0304 | If 0x9E66==2: draws DS:0x8B4 "This is mode EGA3" at text (0,0), colour 15, and waits for a key (16e8:082E). No switch sets 2 → dead in retail. | READ / INFERRED (dead) |
| 25 | 1260:0328 → 1260:0332 `run_game_session` | 1312:000E main loop; if it returns → 1260:033C `exit_game_to_dos`. | READ |
| 26 | 1312:000E | 1b90:0096 `seed_turn_random_generator`: seed = 39e5:27D4(&tmp) (clock; probably C `time()`, INFERRED) → 0xAA42, ms_c_srand(seed). **Seeded before the setup screen.** Then 155c:000E board control table, b9c=1, keyboard pointer focus if no mouse, b8c=0, b8a=1, bc12=0, then **11a6:01E2** (setup + world resources, section 2). | READ |

### 1a. Command-line switches (READ: jump table at 1260:010A, chars 'e'..'x')

Each argv entry: leading '-' and '/' skipped; only the first character is used, lower-cased by
39e5:220A. Several switches may be given.

| Switch | Code | Effect |
|--------|------|--------|
| e | 1260:00EA | 0x9E66=1, local "force EGA"=1 → 0x8716 cleared after detection (step 10). E*.PCK pictures and EGA remaps are used. |
| v | 1260:00F8 | 0x9E66=1 only. That is already the default, so `v` does nothing (VGA is auto-detected). |
| x | 1260:0102 | local mouse_off=1 → passed to 17f0:0022 (mouse not used). |
| s | 1260:00D8 | 1698:0026 `w1_toggle_sound`(0x208C): sound flag starts 1 → 0. |
| l | 1260:00BA | 0x2472=1 low-memory mode: 11a6:01E2 skips 11a6:0388 (COMBAT1/COMBAT2 load); first human turn shows DS:0x333A "Warning: The computer is in low memory mode." once (1a12:007E). |
| w | 1260:00CE | 0x246E=1: war.sjh (effect 0) is not freed after playing (1fac:00F8). |
| t | 1260:00C4 | 0x2470=1 (undocumented): on Start every non-human side gets 0x209E[i]=1 (26d5:0008), and the first human turn shows DS:0x3310 "Warning: Computer is in extra tough mode!" once. |

If argc>1 but **no** argument matched (di stays 0, 1260:0141): prints six help lines via 39e5:244E
then exit(1). The six lines are DS:0x7BE "'e' switches on EGA mode", 0x7D7 "'v' switches on VGA mode", 0x7F0
"'x' switches off the mouse", 0x80B "'s' switches off the sound", 0x826 "'l' switches on low
memory mode (hard disk users)", 0x858 "'w' makes 'war' sound memory resident". (READ.) GOG
launches plain `warlords.exe` (dosbox_warlords.conf autoexec), so it uses no switch.

### 1b. Title picture: the answer

- **The title is MAIN.PCK** (640x200), drawn full screen at (0,0) with palette 3, and it is the
  first picture shown (READ 1260:0269..02B7). HEAD.PCK, BEG.PCK, WLC.PCK and RAZE.PCK are not on the
  start path: they are the dialog pictures loaded by 11a6:067C
  `load_retail_dialog_picture` (0=raze, 1=wlc, 2=beg (surrender 1b90:0434), 3=head (No Quarter 1b90:0730)) (READ).
- Content (decoded): the left 360x160 window shows the armoured knight with the red "WARLORDS"
  lettering. The right 224x160 window shows a stone wall with the SSG logo. The rest is the board
  frame: the button column (rune icons, Ctr, Nxt, Quit, Def) and the empty status strip at the bottom. So
  MAIN.PCK is both the title art and the permanent board frame. The modern board already loads
  MAIN as its frame (game_board.c:2648) (READ).
- **No text is drawn over it** (READ: nothing is drawn between 1260:02B7 and the setup screen).
- **Sound:** horn.sjh (effect 3) through 12ab:0048 → 1fac:00F8 (READ). Playback is called
  directly and then the timer handler is restored, so it is synchronous (INFERRED).
- **What ends it:** there is no key wait, click or timeout. The title stays up while the horn plays and
  through the loading of interface pictures, fonts, the pointer and (after 11a6:01E2 starts) the
  setup picture. Then `open_faction_setup_menu` paints over both windows. Its length is load time
  plus horn time (READ that no wait is called; length INFERRED).
- EGA path: same MAIN.PCK, remapped with DS:0x8EC (16-entry table) instead of a DAC palette.
  Whether the table is bytes or words is unclear. Read as words it is
  [0,1,15,7,8,8,8,6,3,4,8,7,12,7,14,3] (READ bytes, layout per 11a6:047A UNCLEAR).

---

## 2. Setup screen (11a6:01E2 → 26d5:0008 `open_faction_setup_menu`)

### 2a. Wrapper 11a6:01E2 (READ)
1. 3845:09F2 + 3845:029E: allocate the off-screen picture 0x50A (360x160). On failure: text DS:0x61E
   "can't allocate off screen bitmap" (16e8:022A at 0,0 colour 15), tone 1224:0004, wait key,
   1260:033C exit.
2. **26d5:0008 setup** → result r (1 = Start/new game, 0 = Load).
3. 1000:059C(2) `wait_for_resource_disk`, hide pointer.
4. strat.pck (VGA) / estrat.pck (EGA) → 0x2EE → duplicated to 0x32A.
5. armies.pck / earmies.pck → 0x3FC, mask 0x41A (key 0xD on EGA, 0 on VGA).
6. If not `l`: 11a6:0388 `load_retail_combat_pictures` (COMBAT2, COMBAT1).
7. Blit the strategic map 0x32A (0,0,224,160) → screen (408,5) (this covers "Let the War Begin...").
8. 109f:0F9C `w1_load_illuria_map`. On failure: DS:0x672 "Couldn't load Illuria map", tone, key, exit.
9. Restore the pointer and return r.

### 2b. Setup screen drawing (26d5:0008, READ)
- Picture: 0xB2E8 + "picts\" (DS:0x3E82) + `setup.pck` (VGA, DS:0x3E89) or `esetup.pck` (EGA,
  0x8716==0, DS:0x3E93) → record 0x3EAE. **ESETUP is selected by the EGA flag 0x8716 alone**,
  and likewise ESCENERY/ESTRAT/EARMIES.
- 3845:0838 fills 0x50A with colour 0, then 34EF:0070 copies the blank (0,0,360,160) to window (8,5) and
  (0,0,224,160) to (408,5), which clears both map windows of the title.
- 1260:03D0(0): game palette 0.
- Blits from SETUP to the screen:
  - src (0,0) 360x160 → (8,5): grey panel with the **eight side names baked into the art** ("The
    Sirians", "Storm Giants", "Grey Dwarves", "Orcs of Kor", "Elvallie", "The Selentines", "Horse
    Lords", "Lord Bane", each in its own colour) and a **Start** button.
  - src (360,0) 216x157 → (412,7): heraldic crest with the "WARLORDS" scroll.
  - If 0xB28C (a save exists): src (528,178) 109x18 → (48,137): the **Load** button. Without a
    save there is no Load button.
- Font: 34B7:0370(*(0x25E6)) (pointer 0xB7C0; which of the eight fonts it is is not resolved).
- For i=0..7: **0x7E96[i]=0 (level Knight), 0x7E86[i]=1 (Human)**, so every side defaults to Human
  on every open. Then 26d5:03D4(i), and 3587:0138 `draw_bitmap_text`(x=324, y=0x3ECE[i], "F1".."F8") (strings
  DS:0x3E6A.., pointers DS:0x3F0C).
- Restore the pointer and enter the input loop.

### 2c. Row layout (DGROUP tables, READ)
| Item | Value |
|------|-------|
| Row hit rect | x=30, y=0x3EE0[i]=13+15i (13,28,...,118), w=314, h=15, passed through 34B7:033C `window_rectangle_to_screen` (the window origin at that moment is assumed (0,0): UNCLEAR) |
| Control marker sprite | 32x15 at dst x=0x3EDE=176, y=13+15i |
| Control label | 3587:020E `w1_draw_label_field`(x=0x3ECC=224, y=0x3ECE[i]=17+15i, text, field width 0x60=96) |
| F-key text | x=324, y=17+15i |
| Name of the side | baked into SETUP art (left panel), not drawn by code. Runtime names are at 0x7EAC[i] → "Sirians", "Storm Giants", "Grey Dwarves", "Orcs of Kor", "Elvallie", "Selentines", "Horse Lords", "Lord Bane" (DGROUP init data) |

Marker sprite sources in SETUP.PCK (26d5:03D4): Human (464,161) [DS:0x3F00/02]; computer level L
uses x=0x3EF0[L], y=0x3EF8[L]: Knight (464,177), Baron (496,161), Lord (496,177), Warlord (528,161).
Decoded, these are small helmet and castle icons in the strip at y≈160..195.

### 2d. Control states, order and labels (26d5:030C, READ)
Order per click/key: **Human → Knight → Baron → Lord → Warlord → Human**.
Labels exactly: "Human" (DS:0x3F3C), "Knight" (0x3E50), "Baron" (0x3E57), "Lord" (0x3E5D), "Warlord"
(0x3E62). There is no "Off" state: all eight sides always play.
- Human (0x7E86==1) → 0x7E86=0, 0x7E96=0. Level 3 → 0x7E96=0, 0x7E86=1. Otherwise level+1.
- After every change: redraw the row; difficulty = sum over computer sides of DS:0x3F34[level] =
  {5,8,11,14}; if >97 then 100. Formatted with DS:0x3F1C "Difficulty Rating %d%%" into buffer 0xA1DA and
  drawn with 3587:020E at (240,178), field width 256 (the bottom status strip).
- The rating is **not drawn when the screen opens**, only after the first change (READ: 26d5:0008
  never calls it). Before that the strip shows whatever MAIN.PCK left there (blank).

### 2e. Input (26d5:046A / 050C / 05E2, READ)
- 352B:003A refresh pointer; 3457:000E(-1,-1,&ev) dequeue an event. Types 2 and 4 → mouse hit test
  050C. Type 7 → key decode 05E2. Types 0, 1, 3 and others are ignored. (That 2/4 are button
  down/up is INFERRED.)
- Mouse rects (17f0:051E, inclusive left/top): **Start (216,137,108,18)** → 0xF; **Load
  (48,137,108,18)** only if 0xB28C → 0x10; rows as above → 0..7.
- Keys: F1..F8 (0x13B..0x142) → rows 0..7; 'S'/'s' → Start; 'L'/'l' → Load only if 0xB28C. No
  Esc or quit key: the screen cannot be left except by Start or Load.
- A row result (0..7) → 26d5:030C cycle; the loop continues.

### 2f. Start vs Load (26d5:0008 tail, READ)
- **Start (0xF):** pressed image SETUP (352,160) 108x18 → (216,137); 26d5:0690
  `draw_new_game_setup_panel`: ink 7 (EGA) or 0 (VGA), fill (408,5,224,160), then blit the four words
  of "Let the War Begin..." from the SETUP strip: (0,162,64,38)→(472,12), (64,162,64,38)→(472,46),
  (136,162,88,38)→(468,80), (224,162,120,38)→(464,118).
- **Load (0x10):** pressed image SETUP (352,178) 108x18 → (48,137).
- Both: 0x2086=0 then 1698:0002 `w1_toggle_observe`(0x2086), which sets **0x2086=1** and the button label ptr
  0x1CC0=DS:0x1C9E " Observe Off". Free SETUP (3845:094E).
- Start only: if `t`, then 0x209E[i]=1 for every side with 0x7E86[i]!=1. **12ab:0048(1) =
  drumroll.sjh** (effect 1, DS:0x3B68).
- Both: 2D3C:083A `draw_board_status_line`(DS:0x3E9E "Please wait ...") centred at (320,178).
- Return 1 (Start) or 0 (Load).

Variables written by the screen: 0x7E86[8] human flag (1=human, 0=computer), 0x7E96[8] computer
level 0..3, 0x2086 observe flag and 0x1CC0, 0x209E[8] extra-tough (only with `t`), 0xA1DA text buffer.
The result goes to 0xAE30 in 1312:000E (1=new game running, 0=load pending).

### 2g. What Start and Load do next (1312:000E, READ)
- 0xAE30 = r; **1b90:0006 `w1_start_new_game`** is called unconditionally: 1b90:001C → 16c7:000C
  `w1_initialize_world_state`, then 2de9:0004 `w1_place_ruin_contents` (random via 1b90:0026
  `w1_dice`, using the seed from step 26). The world comes from ILLURIA.MAP (already loaded in
  11a6:01E2). Capitals are fixed by the map: there is no capital placement in this path.
- 1b90:0A1C `initialize_strategic_focus_marker` (map 56,137, 19x9); 1312:100E
  `switch_board_control_mode`(1); 0xB6D4 (turn) = 1.
- If 0x2086==0, centre the view on the first human's capital and redraw. After setup 0x2086 is 1, so this
  is skipped (READ condition; INFERRED it never runs from setup).
- **Load:** inside the first pass of the human loop, `if (0xAE30==0)`: 0xB94=1, 155c:0222
  `get_save_load_control_table`, **1888:11A8 `open_save_slot_dialog`(2)**, then 0xAE30=1. What
  happens if the player cancels that dialog was not traced (UNCLEAR).

---

## 3. From Start to the first human turn (READ unless noted)

Round loop in 1312:000E:
1. For all sides: 0x20EA[i*0x14] = 0x20E8[i*0x14] = (0x2476 != 0) (war-over flag).
2. If 0xAE30: hide the pointer; **all live computer sides move first**, in side order: 0xD1C2 = observe
   (0x2086 || 0x208E[i]); 274C:0000 `w1_begin_computer_strategy`; 16C7:0150 redraw the strategic map; 16E8:0858
   poll keys (Esc → 0x8C6). If Esc and no human is alive: 1312:2016(DS:0xB6C "Hit ESC to stop
   computer play"), and a second Esc makes every side human (0x7E86[*]=1). The modern turns.c
   `next_computer`/`next_human` already follows this order.
3. Then each live human side in order: 16C7:0150, **1a12:007E `w1_begin_side_turn`**(side):
   - 0x7EA6=side; finds the capital city (0x20E4/0x20E6); if not owned, 2289:1075
     `w1_relocate_captured_capital`; cursor (31E1:04E0); 1A12:0000 movement refresh; 274C:0274;
     1C8B:0004; view centred on the capital (0xAF00/0xAF04, clamp); 1A12:0214 redraw the tactical view.
   - **Notice: "%s: Click when ready!"** (DS:0x32FA with 0x7EAC[side] name) through 1312:2016
     `w1_draw_war_notice`. That the notice waits for a click is INFERRED from the text.
   - Once per game: `t` → "Warning: Computer is in extra tough mode!"; `l` → "Warning: The computer is
     in low memory mode."
   - 2E41:0186 `w1_settle_turn_treasury`; **2CAD:0006 `w1_offer_hero`** (hero offer; when it returns 0,
     0x20E8[side]=1); 0xBC14=999; 31E1:0042.
4. Input loop. **On turn 1** (0xB6D4==1, not loading, 0x20EA==0): finds the city at the capital
   coordinates (scan of 80 cities at 0x4632, stride 100), then 1312:226A `open_city_production_review` (the
   capital's production dialog opens by itself), 0xBC14=7, 0x20EA=1. From turn 2 onward, 2F0E:091A
   `finish_human_setup` (continues vector deliveries 277D:0286, then city production reports
   2F0E:095C) runs there instead.
5. The turn ends through the deferred action 0x16 (0xBC12) → 19D8:0038, then 1B90:0434 `offer_surrender`
   returns 0. The next human side follows; after the last, 1B90:0116 `w1_finish_war_round` and turn+1.

Pictures and sound on this path: "Let the War Begin..." panel + drumroll (Start), "Please wait ...",
then the strategic map replaces the panel. No other picture or sound is started until play (READ for
the listed functions; I did not trace sounds inside 274C/2CAD).

---

## 4. Game end and quitting (READ)

There is no path back to the setup screen: 11a6:01E2/26d5:0008 is called once, before the endless
round loop in 1312:000E.
- **1B90:0116 `w1_finish_war_round`** (each round end):
  - A side wiped out: human → "Wretched  %s!  For you, the war is over!" (DS:0x344C); computer →
    "%s are no longer a threat!" (0x3490 notice, or 0x3475 through 29B2:0A6A when observing).
  - No side left alive: "As no players are involved in the.." / "game I bid you a fond 'FAREWELL'
    ..." / "Hit any key to return to DOS." → **1260:033C exit to DOS**.
  - No human left alive (humans existed): 0x2476=1, five notices (DS:0x3512.. "As no further human
    resistance is ..." ... "Hit 'ESC' to stop the war and ..." "visit the sites of your old
    battles."), observe forced on; the game continues as computers only.
  - One human alive and no computer alive: 0x2476=1, **horn.sjh** (12AB:0048(3)), "Player %d, %s: You have
    won!", "You now rule all of Illuria ...", "You may now inspect your domain." Play continues
    (inspection).
- **1B90:0434 `offer_surrender`**: no human and 0x2082==0 → "And so the war continues..." /
  "...without you!". A single human with more than 40 cities and more than 15 above the best computer → 0x2474=1, "Please
  wait ...", **BEG.PCK** with palette 1 in both windows, "Your seneschal reports strangers at the
  gate!", "Crawling towards you they humbly present a scroll", then dialog 1312:20D8(0xE) (Accept /
  Off with their heads strings at DS:0x5890/0x58B1, INFERRED pairing).
- **No Quarter** 1B90:0730: HEAD.PCK with palette 2, "No Quarter !!!" (not an ending).
- **Quit:** Ctrl+Q / Quit button → quit confirmation (dialog 4) → Exit → 1260:033C. A nonzero
  return from 1312:0540 `dispatch_board_shortcut` also leaves 1312:000E → 1260:0332 → 1260:033C.
- **1260:033C `exit_game_to_dos`:** 12AB:00B4 (sound driver off), 2947:0008(3) (text mode 3,
  INFERRED), 1224:01B5, remove the interrupt hooks, 1FAC:023C free samples, speaker/PIT reset (1FAC:0088(2,2),
  1FAC:0064(0)), 11A6:0032, 17F0:05FA, print DS:0x90C "Warlords Version 2.10  (c) Strategic Studies
  Group\n", exit(0).

---

## 5. Demo 1.02 (WARDEMO) differences (READ: demo 1000:20C6, 1000:191A, calls.tsv)

- DGROUP base in the image = 0x3F8F0. Switches: e, v, x, s, t only. Demo `s` sets 0x1B6A (the analogue of retail's
  "war resident" flag, help text "'s' makes 'war' sound memory resident"), and the code then sets
  0x1B6A=1 regardless. `t` → 0x1B6C (extra tough). Four help lines. No `l`, no `w`.
- Title picture: `main.lbm` (VGA) / `emain.lbm` (EGA) (DS:0x749/0x752). The demo has a separate EGA title
  file, unlike retail. Palette 3, horn effect 3 (1000:D19C(3)), same order.
- **No setup screen:** `open_faction_setup_menu` 1fb6:160E is in the demo but has no caller in
  calls.tsv. 1000:191A `load_world_resources` sets the sides itself: every side a computer at level 3
  (Warlord), then Sirians level 1 (Baron), Storm Giants 0 (Knight), Orcs of Kor 1 (Baron), and
  **Elvallie (side 4) human** (0x7358[4]=1). Observe toggled on as in retail.
- Load/save refused ("No load game is demo version."). The demo closes at turn 40 (modern turns.c:78
  `W1_DEMO_LIMIT`).

---

## 6. Already rebuilt vs to write

Rebuilt (compiled_name in research\functions.tsv; a C definition was found):
| Original | C name | File(s) |
|---|---|---|
| 1224:02EB | w1_measure_cpu_speed | army_pick.c |
| 1260:03D0 | w1_apply_game_palette | graphics/palette.c, game_board.c |
| 1260:0442 | w1_set_vga_dac_color | graphics/palette.c, board_dos.c |
| 12EA:000A | w1_load_packed_picture | graphics/picture.c |
| 1000:008E | w1_scan_saved_game_slots | savegame.c |
| 1698:0002 / 0026 | w1_toggle_observe / w1_toggle_sound | game_board.c, alert_sound.c |
| 3587:020E | w1_draw_label_field | game_board.c, faction_options.c |
| 109F:0F9C | w1_load_illuria_map | scenario.c |
| 1B90:0006, 001C/16C7:000C, 2DE9:0004 | w1_start_new_game, w1_initialize_world_state, w1_place_ruin_contents | new_game.c, scenario.c |
| 1B90:0026 | w1_dice | gameplay.c |
| 1A12:007E | w1_begin_side_turn | turns.c, hero_recruitment.c |
| 274C:0000 | w1_begin_computer_strategy | turns.c |
| 2F0E:091A | finish_human_setup | turns.c |
| 2CAD:0006 | w1_offer_hero | hero_recruitment.c |
| 2E41:0186 | w1_settle_turn_treasury | economy.c |
| 2289:1075 | w1_relocate_captured_capital | battlefield.c |
| 1312:2016 | w1_draw_war_notice | war_report.c |
| 1B90:0116 | w1_finish_war_round | endgame.c |
| 1888:11A8 path | 8-slot save picker (existing) | savegame / board |
| MAIN frame | board->frame load | game_board.c:2648 |

The C runtime `ms_c_srand` and the dice also exist (new_game.c uses w1_ms_srand). The turn controller
(turns.c w1_open_turns/next_computer/next_human/start_next_round) already covers sections 3 and 4.

To write (no C equivalent found):
- The launch sequence 1260:0004: switch parsing, EGA/VGA choice, the title blit, horn, the order of steps.
- The title screen itself (MAIN.PCK at palette 3 full-screen; the frame then stays).
- 26d5:0008/030C/03D4/046A/050C/05E2/0690: the whole setup screen (the modern faction_options.c is
  the in-game Options panel, not this).
- 11a6:01E2 sequencing (setup → STRAT/ARMIES/COMBAT/map) and 11a6:005A `load_interface_pictures`
  (the board may load the same files separately; check before duplicating).
- 11a6:047A EGA colour remap (needed only if the EGA look is kept; there are E*.PCK files for the others).
- **Sampled sound**: no SJH/RJK playback exists in the modern tree (grep found none). Needed:
  12AB:0048, 1FAC:00F8/018C/0282 (load the bytes, add 1 to each = unsigned 8-bit PCM), the 1FE3 driver
  entries. Sample rates for driver entry 1 (1fe3:00F0) vs entry 2 (1fe3:0139, horn only) are
  unknown.
- 1260:033C exit messages (the version line), "Please wait ..." strip (2D3C:083A may already exist under
  another name; it was not checked).

---

## 7. Open uncertainties
1. **Title duration:** there is no wait in code. It lasts as long as the synchronous horn plus loading. Whether 1FE3's
   playback really blocks was not proven (1FE3:00F0/0139 not read). A modern port needs a chosen
   minimum time or must wait for the horn.
2. The window origin for row hit tests (34B7:033C) at setup time. I assume (0,0), which makes the rows
   y=13+15i in screen coordinates and matches the art.
3. Remap table element size (DS:0x8EC, DS:0x5FE, 0x580): bytes or words.
4. Which font 0x25E6 (→0xB7C0) points at.
5. Load from setup, then Cancel in the slot dialog: what state results (the world from w1_start_new_game
   would still be present).
6. That 1312:2016 waits for a click, and the exact Accept/Reject pairing for the surrender dialog
   (1312:20D8(0xE)), are inferred.
7. Sample rates of the SJH files (8-bit unsigned after +1) and what 0xAC0==4 (driver path 12B7) is
   (some other sound device; never set at start-up as far as traced).
8. The five icons in SETUP.PCK's right column (x≈590) are not referenced by the setup code; their use is
   unknown.
