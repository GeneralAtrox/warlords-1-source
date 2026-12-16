# Gap list: from initial build to a finished game

Originally written 2026-12-04 against `main` at `7c4c64b`; updated 2026-12-16 upon completion of both **Retail 2.10** and **Demo 1.02**. The finish line is in [USER_FEEDBACK.md](USER_FEEDBACK.md): launch the Windows program, see the original opening and title, choose players on the game's own setup screen, play a whole Illuria match against computer opponents to victory or defeat with the original sound and music, saving and loading on the way, without a crash.

---

## Final completion status (2026-12-16)

**Both Warlords I DOS editions are complete** (Carbon signed off with **APPROVE**). Run `play game.bat` to build and start the Windows game (`play-warlords.exe`). `F11` cycles through **Original 4:3**, **Modern 4:3**, and **Modern Widescreen** (default for new runs, saved in `warlords-display.ini`).

| Measure | Retail 2.10 | Demo 1.02 |
| --- | ---: | ---: |
| Functions indexed | 839 | 827 |
| Compiled in C (non-runtime) | **695 / 695** | **657 / 657** |
| Skipped (CRT / drivers / export artifacts) | 144 | 170 |
| Open | **0** | **0** |
| Audited `complete` (live + Gates 5a/5b/5c) | **157** | **108** |
| Audited `block-proven` (Gates 5a/5b/5c) | **532** | **531** |
| Weak specs | 2 (timing loops) | **0** |
| Ungated / differs / low coverage | **0** | **0** |
| Named structural dispatchers | 4 (covered by lockstep) | 18 |

- **Whole-match lockstep:** Seed 71 at Difficulty 2 with 1 human matched the original DOS executable byte for byte (including RNG state) through victory at **312 side-turns (Round 40)**; Difficulties 0–3 also matched across 100–1,000 side-turns and multiple seeds.
- **Warlords III `0.10b` naming provenance:** 120 `w3-equivalent` rows and 182 `w3-corroborated` citations across [name-map.tsv](../src/modern/warlords1/name-map.tsv) and [rebuilt-names.tsv](../research/rebuilt-names.tsv); **0** hex-suffixed function names remain.
- **Builds & hygiene:** Release `play-warlords.exe` builds with 0 warnings, compare DLL passes `/W4 /WX`, **34/34 CTests** pass, and all 529 tracked `.c`/`.h` files are ≤ 400 lines.
- **Audits & archival notes:** [Retail audit](../research/integration.tsv) · [Demo audit](../research/integration-demo.tsv) · [Demo summary](../research/demo-audit.md) · [Amiga archival comparison](AMIGA_COMPARISON.md)

---

## 1. Boot

| Gap | State |
| --- | --- |
| Start by double-click, with no arguments | **Done.** `play game.bat` builds and launches `play-warlords.exe`; double-clicking `play-warlords.exe` directly also works. |
| Find the owner's game folder and read the tables straight from `WARLORDS.EXE` | **Done.** Auto-detects Steam (including `libraryfolders.vdf`), GOG Games, adjacent folder, or a folder picker, reading tables directly from the unmodified original executable. |
| Plain message when the game files are not found | **Done.** Rejects Windows PE executables and prompts clearly when no valid Retail 2.10 or Demo 1.02 copy is found. |
| One window that hosts screens before the board | **Done.** `front_end.c` and `board_win32.c` host title, setup, slot picker, and board in one window. |

## 2. Opening and title

| Gap | State |
| --- | --- |
| Original start-up switches (`launch_dos_game`, retail `1260:0004`, demo `1000:20c6`) | **Done.** Switches `x`, `s`, `l`, `w`, `t` implemented in `launch_switches.c`; `e` accepted and ignored; unknown switches print the six help lines and exit with `1`. |
| Title screen (`MAIN.PCK` full screen + `HORN.SJH`) | **Done.** Displays the title with the original palette while `HORN.SJH` plays, transitioning cleanly to setup. |

## 3. Setup and menus

| Gap | State |
| --- | --- |
| Eight-side setup screen (`open_faction_setup_menu`, retail `26d5:0008..05e2`) | **Done.** `SETUP.PCK`, Human/Knight/Baron/Lord/Warlord rows, `F1`–`F8` and mouse, `S` starts (`DRUMROLL.SJH`), `L` loads when a save exists, difficulty rating. |
| Starting a new game from setup | **Done.** Wired directly into `play-warlords.exe` (no external `w1new` step needed). |
| Continue (load) from setup | **Done.** Eight-slot Load Game picker opens directly from setup (`L`) and in-game (`Alt+L`). |
| Quit | **Done.** Quit confirmation (`Ctrl+Q` / menu) exits cleanly. |
| Demo | **Done (function-level).** All 657 non-runtime Demo 1.02 functions are compiled and proven (`645/645` resolved spec groups passing); Retail 2.10 remains the playable Windows front-end target. |

## 4. Whole turn loop with computer players

| Gap | State |
| --- | --- |
| Computer turns that never stall | **Done.** Verified across 128+ headless matches and multi-seed whole-match lockstep without stalls or crashes. |
| A match played to the end | **Done.** Byte-for-byte lockstep verified through Round 40 victory (312 side-turns) and 1,000 side-turns at Difficulty 0. |
| Computer turns shown and paced like the original | **Done.** `"Sirians are moving!"` banner, hidden pointer, `Esc` stop prompt when no human is alive, `Ctrl+F` tone, and stray-dot bottom-panel clear fix (`board_panel.c`). |
| Computer turn observation & battles | **Done.** Step-by-step moves, observed computer battles with casualty flashes/tones, lost neutral assault and fallen hero redraws, and timed elimination lines. |
| Observe and Enhance defaults | **Done.** Checked against DOS (`Observe = 1`, per-side flags `0`). |
| No-quarter war (`1B90:0730`) | **Done.** `HEAD.PCK` with palette 2. |
| Retail pictures in dialogs (`COMBAT1/2`, `RAZE`, `BEG`, `HEAD`) | **Done.** Live `battle_backdrop.c` and `board_pictures.c`; skipped cleanly if missing. |
| Modern UI display modes | **Done.** `F11` / Display menu toggles Original 4:3, Modern 4:3, and Modern Widescreen while keeping `game.view` (`9×8`) and `board->frame` (`640×200`) DOS-exact. |

## 5. Sound and music

| Gap | State |
| --- | --- |
| Sampled effects (`DRAMATIC`, `DRUMROLL`, `HORN`, `WAR` `.SJH`) | **Done.** Every retail caller of `12AB:0048` plays. `RING.SJH` has no retail caller; `FX.RJK` (AdLib) has no caller in retail and is never loaded. |
| Speaker tunes (`speaker_tune.c`, 4-channel sequencer) | **Done.** Rebuilt for the feedback/casualty tone (`1224:0004`, 27 callers); retail has no background music (the 3-voice tune at `DS:8A8E` has zero callers). |
| Windows output | **Done.** 22,050 Hz `waveOut` software mixer (`sound_mixer.c`, `sound_win32.c`) mixes sampled effects and speaker tones simultaneously without cutting each other off. |
| `Alt+M` sound switch | **Done.** Silences both channels immediately. |

## 6. Save and load from the game's own screens

| Gap | State |
| --- | --- |
| Slot picker, slot names, retail `Alt+S` / `Alt+L`, demo "unavailable" notice | **Done.** |
| Load from setup screen; saves kept beside the build without touching original files | **Done.** Runtime saves and `warlords.ini` stay inside `build\native\...`; original game directories are read-only. |
| Saved match with computer sides resumes identically | **Done.** Save reader (`109f:01a5`) and writer (`109f:07b4`) are both live and proven at 200 cases under Gates 5a/5b/5c. |

---

## Historical progress log

- **2026-12-04:** Boot, title, and setup screen built for Retail on Windows; `game_board.c` split under 400 lines.
- **2026-12-05:** `"Click when ready!"`, turn-1 capital review, ruin/victory samples, and full computer turn loop verified across 128 headless matches.
- **2026-12-14:** `waveOut` 22,050 Hz mixer + 4-channel PC-speaker sequencer (`speaker_tune.c`), `COMBAT1`/`COMBAT2`/`RAZE`/`BEG`/`HEAD` dialog pictures, and CLI switches (`x/s/l/w/t/e`).
- **2026-12-15:** One-click `play game.bat`, whole-match lockstep matching DOS through Round 40 victory, Modern UI (Original 4:3 / Modern 4:3 / Modern Widescreen), stray-dot panel fix, shared `dos_check` toolkit (`tools/dos_check`), and Carbon **APPROVE** sign-off on Retail 2.10 (`0` ungated, `0` differs, `0` low coverage).
- **2026-12-16:** Demo 1.02 completed (`657/657` compiled, `645/645` resolved spec groups passing, `0` differs/weak/low-coverage), Warlords III `0.10b` naming sweep (`120 w3-equivalent`, `182 w3-corroborated`, `0` hex-suffixed names), and Commodore Amiga archival comparison (`docs/AMIGA_COMPARISON.md`).

## Playtest checklist (for manual verification)

1. Run `play game.bat` — starts in **Modern Widescreen** at `1280×960` (or fits screen) with sharp text; maximize to see expanded map; press `F11` three times to cycle Original 4:3 / Modern 4:3 / Modern Widescreen; close and reopen to verify mode persistence.
2. Press keys that beep (`Ctrl+F`, blocked move) while the drumroll plays — both sounds mix without cutting each other off; `Alt+M` silences both.
3. Attack with a hero or army — `COMBAT1`/`COMBAT2` battle backdrop appears with formations and casualties.
4. Raze an owned city (`R`) — shows `RAZE` picture with war sample; razing a tower shows only `"The tower is destroyed!"`.
5. Surrender scroll shows `BEG`; refusing shows `HEAD` with `"No Quarter !!!"`.
6. Console switches: `play-warlords.exe q` prints six help lines; `play-warlords.exe t s` starts silent with `"Computer is in extra tough mode"`.
