# User feedback ledger

Direction given by the project owner, newest first. Each entry says what was decided and why, so a
fresh session can pick the work up without the old conversation.

## 2026-12-04: finish one game a person can play, front end first

A review of the three Warlords reconstructions found the exactness method sound but the order wrong:
no game had a title screen, a main menu, music or a full match against the computer. Warlords I had
spent 84 of 196 commits on the City Orders dialog, and the checking scripts were as large as the game.

Decisions:

- **One game at a time, Warlords I first.** Warlords II and III wait.
- **The finish line:** launch the Windows program, see the original opening and title screen, choose
  players on the game's own setup screens, play a complete Illuria match against computer opponents
  to victory or defeat, with the original sound and music, saving and loading on the way, without a
  crash.
- **Order of work:** boot, opening, title, setup and menus; then a whole turn loop with computer
  players; then sound and music; then save and load from the game's own screens.
- **Front end first.** No more detail work on City Orders or any single dialog until the opening,
  title and setup screens work completely with keyboard and mouse.
- **The original DOS program stays the answer key,** but no new per-function test executables and no
  new one-off Python tracing scripts go into the repository. One comparison per playable change, then
  a short checklist for the owner to try by playing.
- **Source files stay at or below 400 lines.** `game_board.c` and the other oversized files are split
  as they are touched, without changing behaviour.
- **The project stands alone.** It does not move into Phangrade and does not use its launcher or
  DecompPipeline.
- **Work happens on `main` in `C:\Projects\warlords-1-source`.** Scratch goes in `.work\<task>`
  (git-ignored). Nothing loose in `C:\Projects`.
- **Commit locally; ask before the first push.** The repository is public with no licence, and the
  owner has not yet said whether that should stay so.
- **Original game files are never committed.** The game needs the owner's own `WARLORDS.EXE` or
  `WARDEMO.EXE`, `ILLURIA.MAP`, fonts and pictures.

Answers from the owner, 2026-12-04:

- The repository stays public. No licence was named, so none is added.
- The eleven finished `C:\Projects\warlords-1-*` worktrees were removed. Their branches remain.
