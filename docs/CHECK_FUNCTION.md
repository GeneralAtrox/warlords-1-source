# Rebuilding and proving one Warlords I function

`tools/check_function.py` runs [dos_check](../tools/dos_check/README.md) for both **Retail 2.10** (`WARLORDS.mz.exe`, `research/check-specs.tsv`) and **Demo 1.02** (`--edition demo-1.02`, `research/check-specs-demo.tsv` + `research/demo-spec-addresses.tsv`). It compares the original function in Unicorn with the kit's C baseline DLL on the same generated inputs, then tests planted faults (Gates 5a coverage, 5b junk fill, and 5c mutation). The comparisons cover return values, buffers, globals and event logs.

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
[the MSC adapter](../tools/dos_check/dos_check/msc/check_function.py). Typical shapes (all in the table already):
- pure leaf: `key=pick(27,101,0,65535)`; blank `dos_args`/`c_args`
- near buffers: `tx=words(1,-5..120)` passed as `near(tx)` (the default) and `ptr(tx)`
- DS global: `state@ds:0x8fa2=bytes(4)`, C gets `ptr(state)`
- far pointer arg: `far(army)`; segment global: `tiles@ds:0x9372=segptr(words(17037))`, C `ptr(tiles+0x42)`
- original callee: `originals` = `int16_t w1c_ms_abs(int16_t value) @ ms_c_abs`
  A pointer argument outside every block is copied by its pointee size; give the bytes as `uint8_t *rect[8]`.
Put `entry` = `SSSS:OOOO` (the queue's entry) until functions.tsv has your compiled_name.
Seed ranges that reach every branch (edges come from `int(LO..HI)` ends and the first/last `pick`).

## Port I/O, interrupts and indirect calls
The queue's `models` column says what a row's call tree needs declared; `blocked_by` is what is still not
modelled (other interrupts, calls through a register). `INT 21h.?` is an AH chosen at run time: declare
the services the cases reach.
- Port I/O: where the original runs IN or OUT, the C calls `w1_port_in(port, width)` / `w1_port_out(port,
  value, width)` (`blocks/block_io.h`, width 1 or 2). Every OUT and IN, and every interrupt, goes in order into
  one log per side; the two logs must be equal. What an IN reads comes from `setup`: `port:0x3da=int(0..255)`
  (drawn per read), `port:0x61=0x20` (fixed) or `port:0x3da=seq(0,8,8,0)` (in turn, repeating); both sides
  read the same values. An undeclared IN is not checkable; OUT needs no declaration.
- Interrupts: the C fills a `W1DosRegs` and calls `w1_interrupt(0x21, &regs)`; `regs.data` stands for DS:DX
  (a buffer or a file name). `setup` declares each service the call tree reaches: `int:21.19=regs(al=int(0..25))`
  sets output registers (ax..es, al..dh, cf, zf), `int:21.3f=read(bytes(32))` fills DS:DX and sets AX,
  `int:21.40=write` returns AX = CX; `int:10.*=..` covers every AH. The logged inputs are per service (CX and
  the file name for 3Ch, BX CX and the bytes for 40h, ...; `check_io.py` INPUTS), else AX BX CX DX; override
  with `log=bx+cx` inside the service. An original callee that runs an interrupt uses the same model.
- Video memory: declare it as a global at `video:0xOFF` (A000:OFF; the far arena then moves to B000:0). There
  is no EGA latch or plane model: the plane selects are compared in the port log, the bytes as memory.
- Indirect calls: seed the far pointer global with `code(PLACE)`, e.g. `probe@ds:0xb2de=code(ms_c_abs)`, and
  list the callee as `int16_t w1c_probe(int16_t line) @ *probe` in `originals`; the C calls
  `W1C_CALL(w1c_probe)` and the checker runs whatever original the C copy of `probe` holds at that moment.
  A far call through a table or struct (`pin [bx+0x2]` in `models`): seed the table with a code() overlay,
  `style@ds:0x9a00=bytes(8) +0x2:code(draw_frame)`, and name the callee `@ *style+2`.
- Examples: `blocks/io_checked.c` and its four spec rows.

## Call logs, register conventions and fragments (`dos_check/msc/check_calls.py`)
- Every call to an `originals` callee, on either side and at any depth, goes into the I/O log in order with all
  its arguments by the callee's prototype (pointers as their pointee bytes at call time; a parameter named
  `unused*` is not compared). A callee called several times is compared call by call; a callback pinned with
  `code(PLACE)` and named `@ *g` gets its own trampoline, so two pointers pinned to one original keep their own
  prototypes (an 11-argument masked blit pinned to the 8-argument pixel copy logs all 11). To compare a callback
  the C never calls itself, list it with the option `log` (no hook needed).
- Callee options after PLACE: `stdcall` / `pascal` (the callee pops its words, e.g. the run-time long divide
  `39e5:301e stdcall`), `regs=ax+ds+dx+di` (register convention: the C parameters in order go in those
  registers), `ret=cf` (result from a register or flag).
- A function that takes inputs in registers: setup `reg:dx=port` (any input, number or `near(b)[0]`, `b.seg`;
  registers ax..di, ds, es, bp, 8-bit halves, cf, zf) with the same values as explicit C arguments in `c_args`;
  `ret=cf` compares the C return value with CF (or any register). `frame=NAME` runs a code fragment in a
  caller frame made of input buffer NAME (its locals below BP). Examples: `blocks/hard_checked.c`.
- Variadic callees (printf-style): end the prototype with `, ...` and give `words=N` (default 8); the C's extra
  arguments go on as N words, only the fixed parameters are logged; the formatted bytes are compared as memory.
  Several fixed-arity aliases at one place log the parameters of the one with fewest.
- Exit to DOS: `int:21.4c=exit` ends a side's run at INT 21h 4Ch (logged with AL), as if it returned, also from
  inside an original callee such as the run-time's exit() 39e5:019c; the original's result is then not compared
  and the C returns right after. Example: `w1_exit_game_to_dos` in `blocks/hard_checked.c`.
- Stack frames that grow below the stack area (deep original callees) are scratch on both sides. The rebuilt side
  makes each callee call at the SP the original had for the call at the same log position, so stack addresses a
  callee keeps or passes on (a stream buffer, a pointer to its local) match.
- INT logs: `log=` takes ax bx cx dx si di ds es, 8-bit halves, cf, zf, name, data (a typo is a spec error);
  `log=reads` compares only what the service reads (INT 33h: AX and the registers of mouse function AX), so C
  need not fake registers the original leaves undefined.

## DOS memory and the run-time heap (`dosmem` in `models`)
`setup` `dosmem` models INT 21h 48h (allocate), 49h (free) and 4Ah (resize) on an arena of free paragraphs
above DGROUP (54C0h-9000h; `dosmem=0x400` makes it smaller), first fit with an MCB before each block, as DOS
does: refusals set CF, AX = 8 or 9 and BX = the largest free block. `dosblocks=0x100+0x40` allocates blocks
before the call; the first is at segment 54C1h, the next at 54C1h + 100h + 1 = 55C2h, so globals can be seeded
with live segments. Both sides start each case from the same arena and the log compares every call's BX and
ES; the arena's bytes are a block, compared like a global.
- The C calls `w1_interrupt(0x21, &regs)` with AH 48h/49h/4Ah (and `regs.es`), or the rebuilt wrappers
  `w1_dos_allocate_memory_segment` / `w1_dos_free_memory_segment` (`blocks/mem_checked.c`). The bytes of a
  segment are `w1_dos_pointer(segment, offset)` (`blocks/block_io.h`).
- The run-time's malloc runs as original code: list `uint16_t w1c_ms_nmalloc(uint16_t size) @ 39e5:1d1c` (free:
  `w1c_free_near_heap_block @ 39e5:1d0a`; both declared in `block_hooks.h`) and call `W1C_CALL(w1c_ms_nmalloc)`.
  `dosmem` also seeds the run-time's heap globals as its start-up leaves them, with the near heap at DGROUP
  F000h; it grows by 4Ah on the program block up to FC00h, so large requests fail as they would when DOS has
  no room. A near pointer it returns is `w1_near_pointer(offset)` in C; near buffers then end at F000h.
- Examples: `blocks/mem_checked.c` and its six spec rows (`w1_allocate_list_tail` runs malloc and the original
  remove_list_node).

## Ready environments and DOS files (`dos_check/msc/check_env.py`, `dos_check/msc/check_files.py`)
A function that draws in a window, opens a dialog or loads a picture needs the state start-up leaves. Name an
environment in `setup`: `env=interface`. Its row in `research/check-envs.tsv` lists ORIGINAL steps run once in the
emulator, in order, before the cases; memory, the DOS arena and the open files are then kept and every case of
both sides starts from them. Steps: `369d:0085(1)` (far call with word arguments), `ds:0x9e67=01` (bytes),
`ds:0xae1e=code(105f:02ea)` (far code pointer), `env:screen` (another environment first). Its setup tokens (int:,
port:, dosmem, files) join the spec's, which win per key. Reuse a row; add steps only in the order the game runs them.
- Globals the C reads but the spec does not vary: `keep(N)`, the N bytes there before the case (the environment's,
  else the load image's), with overlays as usual: `ctx@ds:0xae2e=keep(0x4a) +0x3a:words(1,0..15)`.
- `files` models INT 21h 0Eh 19h 3Bh-44h 47h 57h on the real game folder (`--install`, default `.work\retail`, else the
  GOG folder; read-only, writes stay in memory) plus seeded files `file:SAVE1.SAV=bytes(2048)` (drawn per case).
  Handles start at 5; 47h reports `\WARLORDS` (`files=DIR` changes it). Every call is logged with its inputs, and
  the files each side wrote are compared at the end. The C side calls `w1_interrupt(0x21, &regs)` with `regs.data`
  for the name or buffer (DS:SI for 47h), or calls the run-time's fopen/fread as `originals`.
- Nothing the steps do is compared. A step that needs an undeclared interrupt or port, or does not return, makes
  the row uncheckable and names the step. Examples: `blocks/env_checked.c` and its rows.

## Input, limits and fragments (`dos_check/msc/check_input.py`, `dos_check/msc/check_limits.py`)
- Every case is bounded: `limit=N` instructions and `seconds=S` (default 60) of wall clock, both sides; `--budget S`
  (default 840) bounds the run, which then exits by itself. An original that keeps polling the keyboard or mouse ends
  with `cannot be checked: waits for input at SSSS:OOOO (INT 16h AH=01h poll, ...)` (exit code 2); the rebuilt C still
  waiting after the original returned is a difference. `--all` and name lists run in a supervised worker process, so
  a stuck row costs one case's time. Stop only the PID you started and its tree.
- `input=key(0x1c0d),idle(3),mouse(120,40,1),mouse(120,40,0),key(0x011b)` scripts INT 16h, INT 33h and the DOS console
  reads (21h 01h, 06h-08h, 0Bh, 0Ch) alike for both sides, so a function that waits for a key or a click is checked
  when the script ends its loop; `polls=N` (default 2000) is how long it may poll after the script. The spec's own
  `int:16.AH`/`int:33.AH` still win. Example: `w1_run_board_pull_down_menu`.
- Near fragments: `near` enters by a near call from the same segment (returns just after the first near call in
  calls.tsv, or `near=OFF`); BP points at the caller's saved BP, so `dos_args` are the caller's arguments (BP+6 on),
  with `reg:si=..` and `ret=si` as usual. Example: `w1_refill_packed_picture_window`.
- `flip:DISK.2=1` (with `files`): the file is missing for its first open (a missing one appears), e.g. a disk-swap
  retry loop (`w1_wait_for_resource_disk~retry`).
- Environment steps run with the environment's own `int:`/`port:` declarations only (a spec's INT 21h override applies
  to its cases). Each environment's start is built once and kept in `.work/envcache` for later rows and runs.

## Run from the repository root
```
.work\checker\venv\Scripts\python -I tools\check_function.py w1_your_function [--cases 500]
```
`--all` checks every group. Use `--json` for one record per result. The kit builds its own DLL.
For whole matches, run `tools/build_compare_dll.py` first, then `tools/lockstep_match.py`.
`matches (N cases)` passes. `differs: case K input ...: what` is a real difference (or a spec seeding a global
the function never reads the same way); fix the C, never the comparison. `original wrote undeclared memory at
ds:0xNNNN` means add that global to `globals` and to your C. `cannot be checked` means the spec or the
function's call tree is outside what the checker runs (interrupts, port I/O): say so and move on.
A build takes about 15 s; a 200-case check a second, rows on an environment 0.05-1 s a case.

## Done means
- `check_function.py NAME` prints `matches` with at least 200 cases under Gates 5a/5b/5c, and your notes say what the cases cover (plus any justified `waive=` / `equivalent=` notes);
- the spec row and the C are committed together (every `.c`/`.h` ≤ 400 lines, `/W4 /WX` clean);
- `src/modern/warlords1/name-map.tsv` or `research/rebuilt-names.tsv` has the mapping, then
  `py -3 tools/verify_maps.py "<ResearchFiles>" --write`, `py -3 tools/make_rebuild_queue.py`, and
  `py -3 tools/audit_integration.py` (plus `--edition demo-1.02` for Demo) are re-run and committed.
