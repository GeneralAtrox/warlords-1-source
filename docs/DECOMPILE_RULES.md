# Warlords I and II: decompilation and porting rules

One ruleset for both reconstructions: `D:\warlords-1-source` (this file is the canonical copy) and
`D:\warlords-2-source` (points here). Reviewed by Carbon on 2026-12-14 before decompiling or porting
resumes. Where rules disagree, this order wins: the owner's [USER_FEEDBACK.md](USER_FEEDBACK.md) (and
W2's), then this file, then the procedures in [CHECK_FUNCTION.md](CHECK_FUNCTION.md), [GAP_LIST.md](GAP_LIST.md)
and W2's `docs/ROADMAP.md`. The global agent rules (`~\.claude\CLAUDE.md`) apply throughout.

## 1. Finish line and the dual bar

### 1.1 The owner's direction (2026-12-04, unchanged)

- **Standalone public C repositories.** Not part of Phangrade, its launcher, DecompPipeline or PortPipeline.
  No licence is added. Original game files (executables, maps, pictures, sounds, saves) are never committed.
- **A whole playable Windows game first, front end first.** Order: boot, opening, title, setup and menus;
  then a whole turn loop with computer players; then sound and music; then save and load from the game's
  own screens. Warlords I first; Warlords II Classic next, Deluxe on the same code.
- **C99**, at most **400 lines per handwritten C or H file**; oversized files are split when touched,
  behaviour unchanged. (MSVC has no C99 switch: write C99, build with `/std:c11`; no C11-only features.)
- **No new per-function C test executables and no new one-off Python verifier or tracing scripts**
  (`tests/compare_*.py`, `tools/replay_*.py`, `tests/*_test.c`). The existing ones stay as they are and do
  not grow. Submodules of the single shared checker (`tools/check_*.py`, destined for `dos_check`) are
  permitted. Behaviour is proven by spec rows in the shared checker, one comparison per playable change,
  and a short checklist for the owner.
- **Commit locally; ask the owner before any push.**

### 1.2 The Warlords III standard, adapted to 16-bit DOS

A function counts toward the bar only when it meets all five points. The release bar is every game
function at state `complete`; runtime and hardware rows are listed with a skip reason instead (section 4.3).

| # | Point | Evidence that settles it |
|---|---|---|
| 1 | **Named with evidence.** No `FUN_`, `sub_` or address-only names. | `research/functions.tsv` `evidence_label` and `naming_evidence`, provenance-tagged (3.2) |
| 2 | **Rebuilt in C99.** | `compiled_name` on the edition's row of `functions.tsv` |
| 3 | **Proven equal to the original** in Unicorn by `tools/check_function.py`. | Its `check-specs.tsv` row matches with every gate of section 5 |
| 4 | **Call graph complete.** Every call, including through stored pointers, resolves. | `research/calls.tsv`: no unresolved target in the function's out-edges |
| 5 | **Integrated in the playable game.** | Section 4: called from `play-warlords.exe` / `WAR2.exe`, or proven against the live function |

Function states, in order (each needs the one before): `indexed` → `named` → `block-proven` (points 1-3)
→ `integrated` (point 5) → `complete` (all five, with point 4). A report or commit claims a state only with
its evidence. "Rebuilt" alone is not a state.

## 2. Zero-duplication gate (run before claiming any function)

Every agent runs the whole gate before touching a function, and again before opening a new wave. A
function found anywhere below is refined, wrapped or proven where it is; it is never written a second time.

**(a) The tables.** Look the entry up in `research/functions.tsv`, `research/rebuild-queue.tsv` and
`research/check-specs.tsv` (W2 also `research/check-specs-deluxe.tsv`, `proven-older.tsv`, `rebuilt-names.tsv`).
A row with a `compiled_name`, a spec row or a non-`open` queue status is taken: stop.

**(b) Branches, worktrees and the working tree.**
```
git status --short ; git branch -a ; git worktree list
git log --oneline main..<branch>          # for every local branch not merged into main
git grep -n "<entry or proposed_name>" $(git for-each-ref --format='%(refname:short)' refs/heads)
```
A function already on any branch or in an uncommitted file is taken. **No new wave opens** until the
in-flight work is landed or set aside on `main`, and `functions.tsv`, `coverage.tsv` and
`rebuild-queue.tsv` are regenerated and committed (`tools/verify_maps.py --write` for `functions.tsv` and
`coverage.tsv`, then `py -3.12 -I tools/make_rebuild_queue.py` for the queue). **W1 guard:** do NOT run
`tools/verify_maps.py --write` in W1 until W2's `rebuilt-names.tsv` hook and `D:\` research-path fallback
are ported into W1's `verify_maps.py` and `make_rebuild_queue.py` (otherwise `verify_maps.py --write`
would wipe 431 `compiled_name` entries). In flight on 2026-12-14:

| Repo | Must be landed or explicitly set aside first |
|---|---|
| W1 | 7 unmerged branches: `integrate/r7` (`26ee6ac`, absorbs `rebuild/r10c..e` and `legacy/l2e..j`), `legacy/l2k` (`19c16ea`, 14 WIP specs), `rebuild/r11a` (`25f5054`, 5 WIP specs), `codex/w1-campaign-resource-callers` (`3da71e2`), plus 3 zero-unique-commit pointers (`rebuild/r11b`, `rebuild/r11c`, `checker/c2`). All other `rebuild/r7b6..r8d` and 32 `codex/w1-*` branches are already merged into `main` and may be pruned. |
| W2 | 30 uncommitted paths on `main` (18 untracked + 12 modified): split cleanly into (1) Classic checker submodules (`tools/check_devices.py`, `tools/check_stops.py`, both imported by `check_function.py`, plus modified checker tools) and Classic FE pilot (`fe_devices.*`, `fe_input.c`, `pilot_fe.*`, `CMakeLists.txt`, passing `check-specs.tsv` rows) to land on `main`; and (2) paused Deluxe gameplay edits (`computer_assault.*`, `first_turn.*`, `production.c` and non-block Deluxe edits) to park on `claude/rescue-deluxe-round7` per `ROADMAP.md`. Confirm the 7 existing `claude/*` and `codex/deluxe-sorcery-*` branches stay parked. |

**(c) Modern C that already exists.** Read the queue's `possibly_in_c` column and search the live trees
(`src/modern/warlords1`, `src/modern/warlords2-classic`, `src/modern/warlords2-deluxe`, `src/modern/common`)
for the behaviour, not only the name. If live code does the job, write a block-form wrapper that calls it
(or point the spec at it when the arguments already match) and prove that. Never write a second copy in
`blocks/` or a `pilot_*.c`.

**(d) Cross-edition and cross-game matches.** Check W1's `research/editions.tsv`,
`research/shared-leaf-caller-names.tsv` (17 retail/demo pairs with callers) and
`D:\Warlords 3 Darklords Rising Source\ResearchFiles\Warlords 1\decompilation\unique-leaf-matches.tsv`
(29 byte-identical retail 2.10 ↔ demo 1.02 leaf functions); in W2 check `classic-edition-matches.tsv`
(1.02, 1.02a, 1.11), `classic-deluxe-matches.tsv`, `donor-symbols.tsv` and `linked-donor-symbols.tsv`.
An identical function (byte for byte after masking relocations and call operands) is decompiled once: one
C function, proven on every matching edition by one spec row per edition entry (or one multi-edition row),
and adopted by relocation-masked match elsewhere. It is never re-decompiled by hand for another edition.

**(e) The canonical clone.** Work only in the clone `LOCATIONS.md` names for this machine. The repositories
now sit at `D:\warlords-1-source` and `D:\warlords-2-source` (with `D:\Warlords 3 Darklords Rising Source`
holding `ResearchFiles`), but both `LOCATIONS.md` files (checked 2026-12-04) still name
`C:\Projects\warlords-*-source`, and the moved worktree checkouts still sit on disk at
`D:\warlords-1-source\.work\wt32..wtint` and `D:\warlords-2-source\build\*` while git lists their old
`C:\Projects\...` paths as `prunable`. Update both `LOCATIONS.md` files and the hardcoded `C:\Projects\...`
fallbacks in both `make_rebuild_queue.py` scripts before any work; once branches are reconciled (b), run
`git worktree prune` and delete the orphaned `.work\wt*` / `build\*` worktree directories so stale
checkouts cannot be mistaken for active workspaces.

**Claiming.** One function, one owner. A wave is one branch, `rebuild/<wave>`, whose first commit lists the
queue entries it takes. An entry listed on another live branch is not taken again.

## 3. Warlords III as a partial answer key

### 3.1 Where it is

| What | Where (under `D:\Warlords 3 Darklords Rising Source`) |
|---|---|
| Donated game source, C++ (W2-era `newmv.cpp` "NEWMV.C 930128", 24 `Ai*.cpp` + `computer.cpp`, `Fight.cpp` + `Combat.cpp` + `Ftorder.cpp`, `prod.cpp`, `load.cpp`, `turn.cpp`, `ds.cpp`, random maps `Randmap.cpp`/`rm_grass.cpp`/`rm_struc.cpp`/`smooth.cpp`, quests/ruins/diplomacy/vectoring `quest.cpp`/`ruininit.cpp`/`Bribe.cpp`/`Dip*.cpp`/`Vector.cpp`/`Sack.cpp`/`Chkraze.cpp`) | `src\versions\0.10b\War3\*.cpp` |
| Donated SAGE engine (`dialog`, `button`, `lbox`, `window`, `event`, `digi`, `midi`, `pcx`, `pal`, `shade`, `memory` — direct ancestors of W2's UI/sound engine) and its header of 77 declarations | `src\versions\0.10b\Sage4.1\*.cpp`, `Sage4.1\xsage3.h` |
| Cross-game reference index (binaries, hashes, matches found so far) | `research\early-warlords-references.md` |
| Borland symbols matched to `xsage3.h` (55 names, six donors) | `research\warlords-ii-sage-symbols.tsv`, `research\warlords-ii-binary-matches.tsv` |

### 3.2 What it is good for

- **Source precedence:** Always consult donated `src\versions\0.10b\` C++ source **first** (it is
  chronologically closest to W2 and preserves SSG identifiers and comments). Use `zword` MCP on retail W3
  `Darklord.exe` only when `0.10b` lacks or stubs a routine, or when inspecting 32-bit PE codegen on
  `Darklord.exe`, `play-warlords.exe` or `WAR2.exe`.
- **Naming hypotheses**, recorded in the upstream evidence TSVs (`verified-names.tsv`, `*-caller-names.tsv`,
  `anchors.tsv`, `donor-symbols.tsv`, `linked-donor-symbols.tsv`, `name-map.tsv`) so `verify_maps.py --write`
  preserves them, using `verify_maps.py`'s exact provenance tags:

  | Tag (`verify_maps.py` `BASES`) | Means | Example |
  |---|---|---|
  | `original-symbol` | An original debug symbol from a shipped binary (e.g. Borland `TDINFO`), matched byte for byte | `_xFadePortionToColor` in Deluxe 2.2.4 |
  | `runtime-equivalent` | Matches compiler/DOS run-time behaviour | `w1_ms_rand` |
  | `w3-equivalent` | Body matches a donated W3 function: cite `file:line` plus **≥ 3 matched structural features** (constants, loop order, callees) | Classic `1555:000A` ↔ `newmv.cpp:testMovement` |
  | `community-label` | A label from published research (Teska, jstrand), confirmed by the code (add to `verify_maps.py` `BASES`) | `pathfind` |
  | `descriptive` | Our name, from behaviour the checker proved | `w1_refill_packed_picture_window` |

  A W3 name is never recorded as `original-symbol`. `w3-equivalent` names are hypotheses for W1 and W2
  until the body evidence is written down.
- **Subsystem grouping** (which file a function belongs in) and **struct field meaning** (`City`, `Army`,
  `Player`, `MoveData`, `StorePath`). Field offsets and sizes always come from the DOS layout.
- **Understanding an algorithm** before reading the bytes, chiefly movement (`newmv.cpp`), AI (`Ai*.cpp`),
  combat (`Fight.cpp`), production (`prod.cpp`), loading (`load.cpp`), turn order (`turn.cpp`).

### 3.3 Hard rule: the DOS binary wins every disagreement

W3 C++ is never copied into a rebuilt function without checking every branch against the DOS instructions,
and every behavioural detail passes `check_function.py` against the DOS binary. Known traps:

| Area | Warlords III / later | DOS original |
|---|---|---|
| Dice | `xDice` clamps a roll to the die's sides | W1 `w1_dice` can return `sides + 1` |
| Pathfinding | W2/W3 wavefront search (`doScan`, two passes, margins 6, 50, 20) | W1: greedy route with retries, waypoints and smoothing |
| Distance | `lordsDistance` in floating point | W1 `3257` routine: signed 16-bit sum of squares that can overflow; same 10,000 fallback |
| Gold | Edition caps differ | W2 Classic 1.02 wraps signed 16-bit; 1.11 caps at 30,000 |
| Struct sizes | 32-bit `int`, padding | 16-bit `int`, DOS packing; `int` in a block is `int16_t` |
| Loop direction & tie-breaking | W3 list iterators | DOS W1/W2 routinely scan descending (`79..0` cities, `19..0` cache slots, `count-1..0` armies), fixing tie-break winners and RNG call order |
| x87 80-bit rounding & buffer aliasing | Clean 32-bit C++ | DOS x87 64-bit significand rounding at integer boundaries (`W1 gameplay.c`) and real memory aliasing (e.g. 26th battle casualty overwriting `attackers[casualty-25].strength`) must match DOS |

A new trap found during work is added to this table in the same commit.

## 4. Integration gate: no split between `blocks/` and the playable game

### 4.1 The gap today

W1's 189 `src/modern/warlords1/blocks/*.c` files build only into `warlords1_compare.dll`; `play-warlords.exe`
links `warlords1_core` and the board files, not the blocks. W2 has 178 `pilot_*` files (116 `.c` + 62 `.h`,
including 15 untracked): 101 tracked Classic `pilot_*.c` files are compiled into `warlords2_classic_core`,
yet **0 of their 400 `w2c_*` functions are called by any non-pilot Classic `.c` file**. Dead-linking a
block file into `*_core` without calling it on the live game path does NOT count as `integrated`.

### 4.2 Lifecycle

- **`block-proven`:** the block-form C passes section 5 in the compare DLL, but is absent from or
  unreachable in the live game call graph. Not counted for the release bar.
- **`integrated`:** verified by `tools/audit_integration.py` (`research/integration.tsv`, rooted at `main` /
  `WinMain` in `CMakeLists.txt` live targets, excluding `*_compare`, `*_probe`, `tests/*`):
  1. `compiled_name` is reachable from `main` in `play-warlords.exe` / `WAR2.exe` / `w2dplay.exe`, and any
     older duplicate copy of the same behaviour is removed in the same change; or
  2. `compiled_name` is a thin compare-DLL wrapper (`blocks/*.c`, `pilot_*.c`, `proven-older.tsv`) that
     directly calls a `main`-reachable live symbol without duplicating game logic.

  Either way, one comparison per playable change and the owner's checklist follow (USER_FEEDBACK). Do NOT
  add a `live_name` column to `functions.tsv` (its 8-column schema is enforced by `verify_maps.py`).
- **Wave cap:** W1 finishes its final ≤ 25 open retail rows first to reach 100% retail `block-proven`, then
  runs its `GAP_LIST.md`-ordered integration pass into `play-warlords.exe`. In W2 (where 400 `pilot_*`
  functions are already unintegrated), no new wave of block-only functions opens while the integration
  backlog for the active front-end/gameplay group exceeds one wave.

### 4.3 Skip and native-replacement policy

Every queue row is one of two kinds. W2's 812 `front-end — reserved` rows are split into these before
front-end porting starts; none stays `reserved`.

| May be skipped, with a recorded reason | Must be rebuilt and proven |
|---|---|
| Compiler run-time (Borland / Microsoft C): string, memory, long arithmetic, stdio, start-up, exit: `skip runtime` | Every game rule: movement, combat, production, economy, heroes, ruins, quests, diplomacy, victory |
| Overlay manager and `FBOV` stubs, DOS memory manager: `skip runtime` | Computer players (AI), every decision and score |
| Hardware drivers: EGA/VGA register and plane code, BIOS and `INT` wrappers, PIT and speaker driver, MIDPAK, DIGPAK, mouse-driver glue: `skip driver` | Random-number generator and every call order that consumes it |
| | Save and load formats, scenario and map loading, start-up tables |
| | UI state and dialog logic: which items exist, what each key and click does, which text is chosen, what state changes, even where the pixels are drawn natively |

A skipped row names its native replacement in `notes` (`replaced by w2_screen_media.c`). Native drawing is
proven by a frame comparison with the original for the playable change, not by `check_function.py`.

## 5. Proof gates (from PortPipeline, adapted to 16-bit DOS Unicorn)

A spec row is `block-proven` only when all of these hold. The gates live in the one shared checker, never in
a per-function script.

- **Cases.** `check_function.py NAME --cases 200` (or more) prints `matches`; the commit notes say what the
  cases cover. Fix the C, never the comparison.
- **(a) Basic-block coverage.** The checker counts original basic blocks with `UC_HOOK_BLOCK` across all
  cases. Pass at ≥ 90 % of blocks, or with at most one unreached block for a function of 3 or more blocks; a
  function of 1-2 blocks needs all. A block no input can reach (dead DOS path, unreachable error exit) is
  waived in the spec's `notes` as `waive=SSSS:OOOO reason`. Below the gate the row is `matched_low_coverage`:
  more seed ranges are needed, and it does not count.
- **(b) Junk fill.** Before each case both sides' stack, unseeded globals and the far arena are filled with
  the same seeded non-zero pattern (varied per case), so a read of uninitialised memory shows as a difference.
- **(c) Planted faults.** Every non-trivial game-rule row (AI, combat, movement, economy, production, save;
  or any function of 6 or more blocks), and every row after any checker change, runs the mutation pass:
  flip a comparison, change a constant by ±1, swap `+`/`-` or `&`/`|`, delete one store, `return 0`. Each
  mutant must fail. A surviving mutant is killed by widening the seeds, or explained in `notes` as equivalent
  (for example `<=` where equality cannot occur). A row with an unexplained survivor is `weak_spec`.
- **(d) Strict compilation.** New and touched C99 files compile with zero warnings at `/W4` in both the
  compare DLL and the game build. The DLL build (`tools/build_compare_dll.py`, `/W3` today) moves to
  `/W4 /WX` once the existing tree is clean; until then touched files are checked at `/W4` by hand.
- **Whole-match proof.** One lockstep divergence runner per repository (later in `dos_check`): a seeded match
  run in the original under emulation and in the native game, compared at every side-turn boundary (game
  state bytes and RNG position), reporting the first divergence. It replaces new per-function scripts and
  the "not cheap today" whole-match gaps in GAP_LIST group 4.

**Staged rollout (no self-deadlock):**
1. **Before W1's final ≤ 25 open retail rows:** land W1's in-flight branches first, add lightweight **5(a)
   (`UC_HOOK_BLOCK` coverage)** and **5(b) (seeded non-zero junk fill)** directly to W1's checker, enforce
   **5(d) (`/W4`)** on new/touched files, and run manual `--extra` broken-mutant checks on functions ≥ 6
   blocks.
2. **In `dos_check` unification (right after W1 hits 0 open retail rows, before W2 waves resume):** build
   automated **5(c) (C token mutator + content-hash verdict cache)** once in `dos_check`, vendor into both
   repos, and sweep all existing W1 + W2 specs to promote `matched (ungated)` rows.

## 6. Tooling and workflow

- **DOS binaries (2 W1 + 9 W2, 16-bit MZ, Borland `FBOV` overlays in W2):** Ghidra 12.1.2
  (`C:\Tools\ghidra_12.1.2_PUBLIC_20260605`), Capstone and Unicorn (`.work\checker\venv`; ensure `capstone`
  is installed alongside `unicorn`). Proven names and struct layouts are written back into the Ghidra
  projects headlessly, from `functions.tsv`, so the exports stay in step; W2's remaining overlays and its
  1,141 unresolved indirect-call records come next that way.
- **Zword (v0.2.2, MCP)** only for 32-bit Windows PE: Warlords III `Darklord.exe` (when `0.10b` C++ source
  does not answer the question) and our own Windows builds. Never for 16-bit DOS MZ; it does not support them.
- **Toolkit.** W1 and W2 stay standalone, not in PortPipeline. Order: (1) W1 lands its in-flight branches,
  adds 5(a)+5(b) + `audit_integration.py`, and finishes its remaining ≤ 25 open retail rows; (2) W1 runs its
  `GAP_LIST.md` integration pass into `play-warlords.exe`; (3) the forked `tools/check_*.py` of both
  repositories plus 5(c) become one canonical package, `dos_check` (`D:\dos-decomp-kit`), vendored into
  both repositories via `git subtree`. Until then a checker fix is made in W1 and ported to W2 in the same
  session, noted in both commits. Note: W2 `ROADMAP.md`'s "on the launcher's path" means `WAR2.exe`'s own
  double-click Windows start-up path, never Phangrade's launcher.
- **Builds and checks** run where `LOCATIONS.md` says, bounded, scratch in `.work\<task>`.
- **Agents.** Implementation agents (Astra 6.3 Fast, Opus 5.5, Sonnet 5.5) write C, spec rows and docs.
  The reviewer and planning agent (Carbon) reviews rule changes, architecture and wave plans before a wave
  of porting or decompiling starts.
- **Commits.** A function's C and its spec row land in one commit, then `functions.tsv` gets the
  `compiled_name` and `verify_maps.py --write` / `make_rebuild_queue.py` regenerate the indexes. Plain
  subjects, the usual Co-Authored-By line. Local only; ask before pushing.
