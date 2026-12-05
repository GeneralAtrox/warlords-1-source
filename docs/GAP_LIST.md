# Gap list: from today's build to a game a person can finish

Written 2026-12-04 against `main` at 7c4c64b. The finish line is in [USER_FEEDBACK.md](USER_FEEDBACK.md):
launch the Windows program, see the original opening and title, choose players on the game's own
setup screen, play a whole Illuria match against computer opponents to victory or defeat with the
original sound and music, saving and loading on the way, without a crash.

Work goes in this order. Nothing in a later group starts until the group before it passes, except
splitting an oversized file that the current work touches.

## What a person can do today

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

## The decompilation bar (the Warlords III standard, adapted)

Set 2026-12-05 from the owner's instruction to finish the decompilation "to the same standard as
Warlords 3". Warlords III is judged by: every indexed function named with evidence, a tool that checks
each name sits at its address, and behaviour proven against the retail program. Warlords I has no
original source to rebuild byte for byte, so its bar is:

| Measure | Retail 2.10 today | Bar |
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
| The original start-up sequence (`launch_dos_game`, retail 1260:0004, demo 1000:20c6) | Traced in [startup-sequence.md](../research/startup-sequence.md), not rebuilt. Switches e, x, s, l, w, t. |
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
| Observe and Enhance options from the start | Only the in-game options set them; check the original's defaults at a new game (200C:271C, 200C:25AC, 200C:2414). |
| No-quarter war (1B90:0730) | Not rebuilt; human games only. |
| Level-0 wars last 2,700-5,100 turns | All code involved is rebuilt; unproven against the original. Needs a seeded whole-match comparison with the original, not cheap today. |
| Retail pictures in dialogs (`COMBAT1/2`, `RAZE`, `BEG`, `HEAD`) | Loaders named only. `WLC` is in. |

## 5. Sound and music

| Gap | State |
| --- | --- |
| Sampled effects (`DRAMATIC`, `DRUMROLL`, `HORN`, `RING`, `WAR` `.SJH`, and `FX.RJK`) | Missing. The original player (`play_sampled_effect`, `dispatch_retail_sound_effect`) is named only. |
| Speaker tunes (`queueSoundSequence`, `tickSoundChannels`, four channels) | Missing. |
| Windows output | Only a one-shot beep through `PlaySound`. Needs a mixer that can play a tune and an effect together. |
| Alt+M sound switch | In. |

## 6. Save and load from the game's own screens

| Gap | State |
| --- | --- |
| Slot picker, slot names, retail Alt+S / Alt+L, demo "unavailable" notice | In. |
| Load from the setup screen; saves kept in a sensible folder beside the game | To do with group 3. |
| A saved match with computer sides resumes and plays on the same way | To prove once group 4 passes. |

## Housekeeping that rides along

- `game_board.c` is 2,852 lines; `war_report.c` 496; `player_orders.c` 464. The limit is 400. They
  are split when touched, behaviour unchanged. `game_board.c` needs its hundred or so file-level
  variables moved into one shared internal header first; the save picker (about 315 lines) and the
  board opener are the first pieces out because the front end needs them.
- `tests/` holds 36 C and 115 Python checking programs. They stay as they are and do not grow.
- The 16-bit DOS build keeps compiling but is not the target; the Windows program is.

## How each playable change is proven

One side-by-side comparison with the original DOS program for the thing changed (a screen capture
or a save compared after the same inputs), then a short checklist for the owner to try by playing.
No new per-function test programs or tracing scripts are added to the repository.
