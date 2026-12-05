# Rebuilding one retail 2.10 function

The judge is `tools/check_function.py`: it runs the original function from `WARLORDS.mz.exe` in Unicorn and
your C from `warlords1_compare.dll` on the same generated inputs, and compares the return value and every byte
of every buffer and global. No per-function test programs: one spec row per function is all.

## Pick and read
1. Take the first open row of `research/rebuild-queue.tsv` assigned to you. `leaf=yes` rows need no callee
   hooks; `ready=yes` rows may call unbuilt callees through `W1C_CALL`. `blocked_by` rows cannot be checked yet.
2. If `possibly_in_c` names a modern function, read it first. If it already does the job, write only a
   block-form wrapper (or use it directly when its arguments already match the original's).
3. Read the Ghidra C (`.work/checker/research/functions/SSSS_OOOO.c` on laptop2) and its callees. Ghidra hides far pointers: `les`
   or `mov es,[global]` in the bytes means a far pointer or a segment global, not a near one.

## Write the C
- New block-form functions go in `src/modern/warlords1/blocks/<area>.c` (one file per area, at most 400
  lines), named `w1_<proposed_name>`. Globals come in as pointers to bytes with the original layout
  (`uint8_t *` or a struct whose layout matches byte for byte); DOS `int` is `int16_t`.
- A callee with no C yet: `W1C_CALLEE_HOOK(ret, w1c_callee, (params))` once in the library, then
  `W1C_CALL(w1c_callee)(args)`; list it in the spec's `originals` (see `blocks/block_hooks.h`).
- Do not edit game sources outside `blocks/`; do not add test programs.

## Add the spec row
One tab-separated row in `research/check-specs.tsv`; the column syntax is the docstring of
`tools/check_function.py`. Typical shapes (all in the table already):
- pure leaf: `key=pick(27,101,0,65535)`; blank `dos_args`/`c_args`
- near buffers: `tx=words(1,-5..120)` passed as `near(tx)` (the default) and `ptr(tx)`
- DS global: `state@ds:0x8fa2=bytes(4)`, C gets `ptr(state)`
- far pointer arg: `far(army)`; segment global: `tiles@ds:0x9372=segptr(words(17037))`, C `ptr(tiles+0x42)`
- original callee: `originals` = `int16_t w1c_ms_abs(int16_t value) @ ms_c_abs`
Put `entry` = `SSSS:OOOO` (the queue's entry) until functions.tsv has your compiled_name.
Seed ranges that reach every branch (edges come from `int(LO..HI)` ends and the first/last `pick`).

## Run it (laptop2)
```
cd /d D:\Projects\warlords-1-source
.work\checker\venv\Scripts\python -I tools\build_compare_dll.py
.work\checker\venv\Scripts\python -I tools\check_function.py w1_your_function [--cases 500]
```
`matches (N cases)` passes. `differs: case K input ...: what` is a real difference (or a spec seeding a global
the function never reads the same way); fix the C, never the comparison. `original wrote undeclared memory at
ds:0xNNNN` means add that global to `globals` and to your C. `cannot be checked` means the spec or the
function's call tree is outside what the checker runs (interrupts, port I/O): say so and move on.
A build takes about 15 s, a 200-case check about a second.

## Done means
- `check_function.py NAME` prints `matches` with at least 200 cases, and your notes say what the cases cover;
- the spec row and the C are committed together (plain subject, the usual Co-Authored-By line);
- `research/functions.tsv` gets your `compiled_name` on the retail row, then
  `py -3.12 -I tools/make_rebuild_queue.py` is re-run and its output committed.
