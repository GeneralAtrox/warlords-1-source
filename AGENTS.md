# Warlords I: start here

A standalone C99 reconstruction of Warlords I (DOS retail 2.10, demo 1.02) as a playable Windows game.
Warlords II (`D:\warlords-2-source`) follows the same rules.

## Read before any work

1. [docs/DECOMPILE_RULES.md](docs/DECOMPILE_RULES.md): the shared Warlords I and II ruleset. The finish
   line, the zero-duplication gate, Warlords III as an answer key, the integration gate, proof gates.
2. [docs/USER_FEEDBACK.md](docs/USER_FEEDBACK.md): the owner's decisions. They win over everything else.
3. [docs/GAP_LIST.md](docs/GAP_LIST.md): what the game can do today and the order of work.
4. [docs/CHECK_FUNCTION.md](docs/CHECK_FUNCTION.md): how to rebuild and prove one original function.
5. `LOCATIONS.md` (local only, git-ignored): where the game files, tools, builds and clones are on each
   machine. Read it before saying anything is missing.

## Hard stops

Stop and ask the owner, or the reviewer where noted, instead of going on, when:

- **The duplication gate has not been run** (DECOMPILE_RULES section 2). No function is touched before
  its tables, every branch and worktree, `possibly_in_c` and the cross-edition matches are checked.
- **In-flight work is not landed.** No new decompile wave while `integrate/r7`, `legacy/l2k`,
  `rebuild/r11a-c`, `checker/c2` or `codex/w1-campaign-resource-callers` are unmerged, or before
  `tools/verify_maps.py --write` (after porting `rebuilt-names.tsv`) and `tools/make_rebuild_queue.py`
  regenerate `coverage.tsv` and `rebuild-queue.tsv`.
- **Front-end order would break.** No detail work on gameplay dialogs or single screens until the
  opening, title and setup work completely with keyboard and mouse (GAP_LIST groups 1-3).
- **A new per-function test executable or one-off Python script** would be added. Use a spec row in
  `research/check-specs.tsv` and the shared checker instead.
- **A function would be written a second time**, in `blocks/` or elsewhere, when live C already does it.
  Wrap and prove the live function.
- **Warlords III code would be copied** without checking every branch against the DOS instructions.
  The DOS binary wins every disagreement.
- **A proof is ungated**: fewer than 200 cases, below the 5(a) block-coverage gate, missing 5(b) junk fill,
  warnings at `/W4` (5d), or (once `dos_check` lands) an unexplained 5(c) surviving mutant. Report it as
  ungated; do not call it proven.
- **A push, a licence, or a committed original game file.** Commit locally only; ask before pushing.
- **A source file would pass 400 lines.** Split it, behaviour unchanged.
- **A rule change, an architecture change or a new wave plan.** The reviewer agent sees it first.

## Ground rules

- Work on `main` in the clone `LOCATIONS.md` names for this machine; scratch goes in `.work\<task>`.
- Builds and checks run where `LOCATIONS.md` says, every command bounded by a timeout.
- Never kill a process by name; stop only a PID you started, with its tree.
- One function: its C and its spec row in one commit, then `functions.tsv` and the regenerated queue.
