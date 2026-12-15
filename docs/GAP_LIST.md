# Gap list: from today's build to a game a person can finish

Written 2026-12-04 against `main` at 7c4c64b. The finish line is in [USER_FEEDBACK.md](USER_FEEDBACK.md):
launch the Windows program, see the original opening and title, choose players on the game's own
setup screen, play a whole Illuria match against computer opponents to victory or defeat with the
original sound and music, saving and loading on the way, without a crash.

Work goes in this order. Nothing in a later group starts until the group before it passes, except
splitting an oversized file that the current work touches.

## Retail 2.10 completion, 2026-12-15

Carbon signed off with **APPROVE**. Run `play game.bat` to build and start the Windows game.
F11 cycles through Original 4:3, Modern 4:3 and Modern Widescreen. New players start in
Modern Widescreen.

The [Retail audit](../research/integration.tsv) records 157 complete and 531 block-proven
entries, with 0 ungated, 0 differing and 0 low-coverage entries. Three timing checks remain
weak, four entries are named and 144 are skipped. Seed 71 at difficulty 2 with one human
matched the original byte for byte, including RNG state, through victory at 312 side-turns.

## Historical baseline, 2026-12-04

The original gap tables below describe the baseline and subsequent work in date order.

- Run `warlords.exe` from a command line with a prepared `SCENARIO.DAT`, a picture folder and a save
  made by the separate `w1new` tool. With no save it opens the eight-slot Load Game picker.
- Play the Illuria board in a resizable window: move, fight, search, recruit heroes, manage items and
  city production, read the reports, save and load to slots (retail Alt+S / Alt+L), end the turn.
- All-human games run round after round. A computer side can take its turn only where the tables it
  needs are present; otherwise the board says "This computer turn is still under reconstruction."
- The only sound is the blocked-move beep.

## Progress

- 2026-12-04: boot, title and setup done for retail on Windows. `play-warlords.exe` starts by
  double-click, finds the game, builds its tables from `WARLORDS.EXE` in C, shows the title with the
  horn and the setup screen (pixel-identical to the original under DOSBox), and Start plays the
  drumroll and opens turn one. Battle and razing play the war sample. `game_board.c` is split into
  files under 400 lines. Still open in groups 1-3: the original command-line switches; the title on
  16-bit DOS (it keeps the slot picker); "%s: Click when ready!" at each human turn and the capital's
  production dialog opening by itself on turn one; the dramatic sample at ruins and the horn at
  victory.

- 2026-12-05: "%s: Click when ready!" opens each human turn (1a12:007E) and the capital's city review
  opens by itself on turn one (1312:226A). The ruin and victory samples play. A new game now opens
  round one like the original's loop (1312:000E): computer sides first, then humans, so a computer
  in seat 0 no longer stops the game. 128 headless matches (8 seeds, levels 0-3, all-computer and one
  passive human, up to 1000 turns) never stalled a computer turn: all-computer wars at levels 1-3 end
  with a winner at turns 274-912. What remains in group 4 is listed there.

- 2026-12-14: sound goes through a software mixer on a `waveOut` stream (`sound_mixer.c`, 22,050 Hz),
  so the speaker sequencer and the samples play together. The original 4-channel sequencer
  (3952:0040..0738) is rebuilt in `speaker_tune.c`, and the feedback tone (1224:0004, 27 callers,
  including casualty flashes) plays through it. `RING.SJH` is in the sample table, but no retail
  code plays it. `FX.RJK` is the AdLib driver: it loads only under sound mode 4, which only
  12AB:000A sets, and nothing calls 12AB:000A. It is never loaded, so it is not rebuilt. Retail
  has no music: nothing calls the three-voice tune at DS:8A8E or the sweeps (1224:0039..00F7).
  Retail dialogs show their pictures:
  - RAZE while a city is razed (3043:009A).
  - BEG behind a surrender scroll (1B90:0434).
  - HEAD at No Quarter (1B90:0730), which was already wired.
  - COMBAT1/COMBAT2 as the battle scene of a human attack (1AE7:04D2). The live C is now
    primary, and spec rows 709-711 are re-proven at 200 cases (blocks 89/89, 87/89, 87/89).

  A picture is skipped when its file is missing, as in the demo. The command-line switches
  (1260:0053) are in:
  - x turns the mouse off. s toggles the sound.
  - l gives a warning on the first turn and frees the battle pictures after each battle.
  - t starts computer sides with Enhance and gives a warning on the first turn.
  - w is accepted; it has nothing to change here.
  - e is accepted and ignored: there is no EGA output.

  With no switch matched, the six help lines print and the game exits with 1. With no
  arguments, it still finds the game by itself. New-game defaults are checked against the
  original: Observe (0x2086) is 1 after Start and after Load, and the per-side observe,
  enhance and intense flags start at 0. 200C:2414, 25AC and 271C are the in-game options
  panel, not defaults.

  Playtest checklist:
  1. Start a game, then press keys that beep (Ctrl+F, a blocked move) while the drumroll plays.
     Both sounds should be heard, and neither should cut the other off. Alt+M silences both at once.
  2. Attack with a hero or army. The right window should show the battle scene: sky, ground or
     sea, both sides' figures and banners. Then the formations and casualties follow as before.
  3. Raze a city (R in a city you own). "Your troops ravage <city>!" should show over the RAZE
     picture while the war sample plays, then "<city> is in ruins!". A tower should show only
     "The tower is destroyed!".
  4. When a side surrenders, the scroll should appear over the BEG picture. Refusing it should
     show HEAD with "No Quarter !!!". The colours should come back afterwards.
  5. From a console, run `play-warlords.exe q`. The six help lines should print. Then run
     `play-warlords.exe t s`. The game should start silent with "Computer is in extra tough mode"
     on the first turn. Double-click should still start normally.

## The decompilation bar (the Warlords III standard, adapted)

Set 2026-12-05 from the owner's instruction to finish the decompilation "to the same standard as
Warlords 3". Warlords III is judged by: every indexed function named with evidence, a tool that checks
each name sits at its address, and behaviour proven against the retail program. Warlords I has no
original source to rebuild byte for byte, so its bar is:

| Measure | Retail 2.10 on 2026-12-05 | Bar |
| --- | --- | --- |
| Functions indexed | 839 | all |
| Named with written evidence | 342 | 839 |
| Rebuilt in C | 243 | every game function; compiler library and hardware layer listed with a reason instead |
| Proven by the shared checker (emulated original against the C) | 0 (243 proven by older DOSBox fixtures) | every rebuilt function |
| Whole-game proof | headless matches, no original comparison | a seeded match compared with the original |

Demo 1.02: 827 indexed, 304 named with evidence, 199 rebuilt. Retail comes first.

## 1. Boot

| Gap | State |
| --- | --- |
| Start by double-click, with no arguments | Missing. `play.c` needs `SCENARIO.DAT PICTURE_DIR [save]`. |
| Find the owner's game folder and read the tables straight from `WARLORDS.EXE` | Missing. Today a Python script plus Deark must be run by hand to make `SCENARIO.DAT`. |
| Plain message when the game files are not found | Missing. |
| One window that hosts screens before the board | Missing. The window loop in `board_win32.c` is wired to the board only. |

## 2. Opening and title

| Gap | State |
| --- | --- |
| The original start-up sequence (`launch_dos_game`, retail 1260:0004, demo 1000:20c6) | Switches x, s, l, w, t in since 2026-12-14 (`launch_switches.c`); e accepted, no EGA output. |
| Title: `MAIN.PCK` full screen with the title palette while `HORN.SJH` plays; the setup screen paints over it once loading ends | Missing. Needs SJH sample playback. |

## 3. Setup and menus

| Gap | State |
| --- | --- |
| The eight-side setup screen (`open_faction_setup_menu` and five helpers, retail 26d5:0008..05e2) | Named only. Traced: `SETUP.PCK`, rows Human, Knight, Baron, Lord, Warlord (no Off), all Human by default, F1-F8, S starts ("Let the War Begin...", `DRUMROLL.SJH`), L loads when a save exists, difficulty rating. Not rebuilt. |
| Starting a new game from that screen | Missing in the window. The world generator exists (`new_game.c`) but only as the `w1new` command-line tool. |
| Continue (load) from that screen | The slot picker exists and works; it needs to be reached from the setup screen. |
| Quit | The original never returns to setup: quitting or the end of the war exits to DOS. Quit confirmation exists (Ctrl+Q). |
| Demo | Has no setup screen; sides are fixed. Retail is the target for the front end. |

## 4. A whole turn loop with computer players

| Gap | State |
| --- | --- |
| Computer turns that never stall | Proven headless 2026-12-05: about 300,000 computer side-turns, no stall, crash or loop. |
| A match played to the end | Headless all-computer wars end with a winner (levels 1-3); a passive human loses at turns 29-90. Not yet played through the window. |
| Computer turns shown and paced like the original | Rebuilt 2026-12-05 (17F0:04C6, 2D3C:083A, 274C:01EA, 16E8:0858): one computer side per board tick, "Sirians are moving!" banner pixel-identical to the original under DOSBox, pointer hidden, Esc with no human alive asks "Hit ESC to stop computer play", Ctrl+F tone. Differs: a fixed 220 ms per side (the original takes as long as the side's moves); supervisor mode's " (turn)" suffix not rebuilt. |
| What a computer turn shows under the show flag (0xD1C2, set by 1312:000E from Observe or the side's observe flag) | Rebuilt 2026-12-05: step-by-step moves (1A12:0B9A); a computer battle, when shown or against a human, opens the combat window after the "attacked" line, waits 10 ticks, flashes each casualty with a tone and closes before the result line (2289:119E; no WAR sample or explosion, which only the human attack plays at 2289:0653); the map redraws at the current view after a lost neutral assault (3257:04C6) or a hero killed at a ruin (1D88:1803, which shows no message); computer eliminations use the 100-tick timed line when Observe is on (1B90:0116). Not compared against the original under DOSBox: a seeded computer battle in both is not cheap today. The minimap redraw at the moment of a capture with the show flag off (2491:0341's 16C7:0150) happens at the end of the side instead. |
| Observe and Enhance options from the start | Checked 2026-12-14: Observe is 1 after Start and Load, the per-side flags 0, as in the original; 200C:2414/25AC/271C are the options panel. |
| No-quarter war (1B90:0730) | In (`show_no_quarter`, HEAD.PCK, palette 2); human games only. |
| Level-0 wars last 2,700-5,100 turns | All code involved is rebuilt; unproven against the original. Needs a seeded whole-match comparison with the original, not cheap today. |
| Retail pictures in dialogs (`COMBAT1/2`, `RAZE`, `BEG`, `HEAD`) | In 2026-12-14 (`board_pictures.c`, `battle_backdrop.c`); skipped when the file is missing. |

## 5. Sound and music

| Gap | State |
| --- | --- |
| Sampled effects (`DRAMATIC`, `DRUMROLL`, `HORN`, `RING`, `WAR` `.SJH`, and `FX.RJK`) | In: every retail caller of 12AB:0048 plays. RING has no retail caller; FX.RJK is the AdLib driver, never loaded. |
| Speaker tunes (`queueSoundSequence`, `tickSoundChannels`, four channels) | In (`speaker_tune.c`); retail uses it only for the feedback tone, and has no music. |
| Windows output | In: `waveOut` mixer (`sound_mixer.c`, `sound_win32.c`) plays the tone and the samples together. |
| Alt+M sound switch | In. |

## 6. Save and load from the game's own screens

| Gap | State |
| --- | --- |
| Slot picker, slot names, retail Alt+S / Alt+L, demo "unavailable" notice | In. |
| Load from the setup screen; saves kept in a sensible folder beside the game | To do with group 3. |
| A saved match with computer sides resumes and plays on the same way | To prove once group 4 passes. |

## Housekeeping that rides along

- The limit is 400 lines per handwritten C or H file. Files over it are split when touched,
  behaviour unchanged.
- `tests/` holds 36 C and 115 Python checking programs. They stay as they are and do not grow.
- The 16-bit DOS build keeps compiling but is not the target; the Windows program is.

## How each playable change is proven

One side-by-side comparison with the original DOS program for the thing changed (a screen capture
or a save compared after the same inputs), then a short checklist for the owner to try by playing.
No new per-function test programs or tracing scripts are added to the repository.
