# Demo 1.02 gated audit, 2026-12-16

The [sweep](demo-sweep.tsv) records one result per resolved entry and prototype group.
The [integration audit](integration-demo.tsv) has one row per DOS entry. A passing group
can cover the same entry as another group. Gate results are separate from the evidence
required to name a routine or mark it reachable from the Windows game.

## Merged Steps D2b and D3

All 645 resolved groups matched the original Demo. The sweep and integration
audit agree on exactly 639 distinct DOS addresses. All 521 D2b groups passed
again. D3 added 122 addresses and 124 groups, including two prototypes each
for the plain and framed board windows at 1fb6:e7ca and 1fb6:f0f8.

| Measure | D2b | Merged |
| --- | ---: | ---: |
| Resolved spec rows | 663 | 878 |
| Gated groups | 521 | 645 |
| Distinct passing DOS entries | 517 | 639 |
| Complete | 108 | 108 |
| Block-proven | 409 | 531 |
| Named without a resolved group | 76 | 18 |
| Indexed without naming evidence | 64 | 0 |
| Skipped | 170 | 170 |
| Total DOS entries | 827 | 827 |

There were no differences, errors in resolved groups, weak specs, low-coverage
results or ungated comparisons. The [function map](coverage.tsv) has C names
for all 657 non-runtime entries. The [remaining inventory](demo-remaining.tsv)
contains only 154 runtime entries, 9 drivers and 7 artifacts. The integration
audit counts the 18 named entries without a resolved group as open for proof.
The compilation inventory has zero open entries.

The checker returned exit code 2 for 233 inherited rows in 176 families with
no unique Demo address. The sweep lists these separately as `no unique entry`.
They are diagnostics about spec resolution, not 233 additional DOS functions.
The two cursor-shape accessors now resolve at 1fb6:b408 and 1fb6:b8e4.

### Reproducing the merged sweep

The run used the D2 Demo files, seed 1, 200 cases per row and the default
10-second native mutant timeout. The named batches populated the checker
cache after the kit change. The full run reused all 645 current verdicts.
The audit independently checked their content keys and mutation plans.

```powershell
$env:PYTHONPATH = 'tools/dos_check'
$py = '.work/checker/venv/Scripts/python.exe'
& $py -m dos_check --repo $PWD --edition demo-1.02 --all --json --budget 7200
& $py -I tools/audit_integration.py --edition demo-1.02
```

Of 2,524 planted faults, 2,444 were detected and 80 had documented
equivalence reasons. At 1000:6576 the setup-key poll and its midnight
variant hit 23 of 26 blocks. The original clears DX before comparing it
with FFFF, so the branch to 1000:6614 is unreachable. The two remaining
misses satisfy the coverage gate. Mutant 3 changes the byte counter from
increment to decrement. Starting at zero, both counters are zero at exactly
the same iterations modulo 256, and the loop tests only for zero.

The planar picture fill at 2fac:1e88 hit all 21 blocks and detected all
six mutants. Kit `ed35a54` routes an OS fault during emulation through the
same callback error handling as a Unicorn fault. An interrupted matching
call prefix alone cannot establish a difference.

The map verifier checked 2 executables, 1,666 entries, 1,352 compiled entries
and 6,444 original calls. Both comparison DLLs built with `/W4 /WX` and
exported 2,145 Retail and 2,146 Demo functions. The clean Release build had
zero warnings, all 34 CTests passed, and the longest of 529 tracked C files
and headers was 400 lines.

### Retail regression check

The [Retail audit](integration.tsv) retained all 157 Complete and 531
previously Block-proven entries. The D2b countdown change at 1fe3:01fd
raised Block-proven to 532. Deleting the decrement now times out. The
immediate-resume model checks the port writes and final flag, without
measuring elapsed hardware time. Two timing checks remain weak, four
entries are named and 144 are skipped. There are no differences, ungated
entries or low-coverage results.

For the drawing-context copy at 34b7:02b8, the Retail fixture now includes
DS offset zero so a faulty copy to a null destination stays inside the
compared buffer. The Demo fixture at 1fb6:e2ce retains its relocated active
pointer. Each edition hit all five blocks and detected all four mutants.

## Step D2b

| Measure | After D2 | After D2b |
| --- | ---: | ---: |
| Gated matches, groups | 283 | 521 |
| Differs, groups | 234 | 0 |
| Error, resolved groups | 0 | 0 |
| Weak spec, groups | 1 | 0 |
| Low coverage, groups | 3 | 0 |
| Passing DOS entries in the sweep | 280 | 517 |
| Matches in the integration audit | 280 | 517 |
| Complete | 50 | 108 |
| Block-proven | 230 | 409 |
| Ungated entries | 234 | 0 |
| Weak spec, entries | 1 | 0 |
| Low coverage, entries | 2 | 0 |

The full run used seed 1, 200 cases per spec row, the default mutant
timeout and a 2,100-second worker budget. The commands in Step D2 still
apply. All 283 prior passes held. The 234 previous differences, one weak
spec and three low-coverage groups passed on the same comparison build.
There are 663 resolved rows in 521 groups. Four entries each have two
groups, at 1000:727a, 1fb6:d5a5, 1fb6:e8c0 and 1fb6:fcaf. The 235
unresolved diagnostics still collapse to 178 families without a unique
entry. They are outside the resolved totals and the separate D3 inventory
is unchanged.

The audit accepted the same 517 addresses. The 238 newly passing groups
add 237 passing entries because 1fb6:e8c0 already had a passing draw
variant. All 50 previous Complete entries remain Complete. Two addresses
now have explicit Demo blocks in place of a proposed link to a narrower
live routine. The hero-name dialog at 1000:86a6 includes the picker and
its surrounding calls. The surrender path at 1000:a358 issues three
notices when no human remains and the flag is clear. The Windows
surrender function still returns early for the Demo. Both entries are
Block-proven.

### What the comparisons exercise

* The checker builds the baseline and mutants for the same edition and
  selects the corresponding linker operands. The [translation table](demo-spec-addresses.tsv)
  and [Demo specs](check-specs-demo.tsv) relocate nested calls, immediate
  arguments, record fields and pointers stored inside test data. Both
  previous native faults, in hero ruin entry and battle result processing,
  now pass the gated comparison.
* The Demo uses six menu headings, omits the army-status argument, and
  calls the hero offer directly. Its hero dialog uses the live 62-name
  picker. Separate cases check button dispatch, the army leader at a56a,
  the sixth production slot, and the three fixed battle outcomes.
* The pathfinder skips Retail waypoint 28. The wrapper reports the remaining
  indices in Demo order. The move caller uses a separate temporary cost
  buffer so it cannot overwrite the compared heap. The route builder
  checks the pathfinding results independently.
* The city fixtures supply four valid roster indices and a city income
  between 0 and 30. Both garrison callers load the Demo fortification
  thresholds. The march sweep tests both sides of the six-move threshold,
  destination loss, and reassignment after arrival. Redirects go through
  the same city-selection hook as follow-up orders. With no hook, the
  game still calls the same Demo selector.

### Coverage and limits

The tick countdown remains observable to the compiler. Removing its
decrement now times out. The immediate-resume model checks port writes
and the final active flag. It does not measure elapsed hardware time. The plane-release
fixtures use live DOS allocations at 4f90 and 5091. The picture-storage
wrap case covers valid allocation starts and documents the non-returning
invalid-ring diagnostic. The typed shadow-style check excludes paths with
an undefined return word. The separate void check covers all 20 blocks.

The specs identify coverage waivers and explain equivalent mutants.
Logged calls check arguments and order at the selected boundary. A match
does not certify the internals of a substituted painter, dialog or order
executor.

### Regression checks

The map verifier checked 2 executables, 1,666 entries, 1,230 compiled
entries and 6,444 original calls. Release built without warnings. Both
comparison DLLs built with `/W4 /WX` and exported 1,784 Retail and 1,785 Demo functions.
All 34 CTests passed. Across the implementation, 251 distinct targeted
Retail groups passed 200-case checks, including the 11 rerun after the
last code changes. This was a targeted Retail regression run. The longest
of the 500 tracked C files and headers is 400 lines. The checker subtree
matches the kit tree at `d8c188c`.

## Step D2

| Measure | Before D2 | After D2 |
| --- | ---: | ---: |
| Gated matches, groups | 190 | 283 |
| Differs, groups | 197 | 234 |
| Error, resolved groups | 131 | 0 |
| Weak spec, groups | 1 | 1 |
| Low coverage, groups | 2 | 3 |
| Passing DOS entries | 187 | 280 |
| Complete | 34 | 50 |
| Block-proven | 153 | 230 |
| Ungated entries | 327 | 234 |
| Weak spec, entries | 1 | 1 |
| Low coverage, entries | 2 | 2 |

All 190 previous matches passed again. Of the 131 previous errors, 39 now
pass, 91 differ and one falls below the coverage threshold. Of the previous
197 differences, 52 now pass. The other two new passes were previously weak
or below the coverage threshold.

Three addresses each have two passing groups. At 1fb6:e8c0 the draw variant
passes while the other prototype has low coverage. This accounts for the
different group and entry totals. All 280 passing addresses agree between
the sweep and the audit.

Use the unmodified Demo distribution from the local research collection. The
checker selects `.work/demo` when that directory exists. The D2 run used all
12 files from `references/WARLRD.ZIP`, checked byte for byte against the archive.
The executable and assets stay outside version control. The checker uses the
hash-verified unpacked image of WARDEMO.EXE for DOS execution.

From the repository root, with the checker virtual environment available, run

```powershell
$env:PYTHONPATH = 'tools/dos_check'
$py = '.work/checker/venv/Scripts/python.exe'
& $py -m dos_check --repo $PWD --edition demo-1.02 --all --cases 200 --budget 2100 --json
& $py -I tools/audit_integration.py --edition demo-1.02
```

The sweep uses seed 1 and the default mutant timeout. The batches have an
800-second worker budget except for `w1_load_default_save_slot`, which has
2,100 seconds for three variants using the original loader. The full inventory
has 655 resolved spec rows across 521 groups and 235 unresolved diagnostics.
The unresolved rows collapse to 178 family names. The 122 routines in the
then-current unmapped inventory are unchanged.

### What changed

* [Demo environments](check-envs-demo.tsv) follow the startup at 1000:20c6.
  The video probe at 1fb6:fb74 saves DX at 7bdc. DX=1 selects the VGA LBM
  path. The setup environment follows the SETUP.LBM call at 1fb6:162e..1642.
* The [translation table](demo-spec-addresses.tsv) adds 104 evidenced rows.
  These include indirect calls, embedded pointers, and test buffers used by
  routines that index relative to Retail addresses. For self-referential test
  buffers, the checker initializes the Demo pointer separately and compares
  both buffers. It never mirrors writes between them.
* [Demo specs](check-specs-demo.tsv) add 15 fixture declarations and two
  variants. The keyboard case follows the eight-slot scan at 1fb6:170d..1731
  and the no-save check for L/l at 1fb6:1c0c. The menu case checks all six
  headings from the descriptor at 1688, including the overlap that the
  backwards search at 1000:5354..53a2 resolves in favor of the last heading.
* Demo mutant checks guard each plain global against wrapped 16-bit writes.
  Alternating guard values expose invalid reads that a constant nonzero value
  could hide. Retail keeps its original allocation path.

### Interpretation

All 70 startup errors, 60 Unicorn faults and the board-control input wait
from Wave 2 now reach comparisons. None of the 43 undeclared-memory failures
remains. The checker stops at the first mismatch, so a newly visible mismatch
can still come from the fixture or the Retail C wrapper.

The 234 differences include 15 undeclared interrupt services, 11 calls that
did not return, 15 requests outside the declared buffers and two native
access violations in `w1b_enter_hero_ruin` and `w1b_apply_battle_result`.
The garrison wrapper also faulted in an earlier run. In the final sweep it
requested the Retail address 3f8f:3a60 outside the supplied buffers.
None of these results establishes a gameplay difference.

The tick wait has an unexplained surviving decrement mutant. Picture storage
release, picture plane release and the shadow-style check have incomplete
coverage. The sweep preserves each failure without carrying Retail waivers
into the Demo.

Examples confirmed in the two disassemblies include the following.

* The Demo passes menu descriptor 1688 at 1000:33d1. Retail passes 1f50 at
  1312:036f. The Demo descriptor has six headings and 22 actions.
* After redrawing the board, 1000:b926..b92e calls 1fb6:6ea0 directly.
  Retail 1cdf:0679..0681 pushes the clear argument and removes it after
  calling 2d3c:0348.
* The Demo hero-offer path passes 5a1b to 1fb6:669c at 1fb6:655e..6563.
  Retail 2cad:02f4..02fe calls 1888:0fe2 first and passes a880.

### Retail regression checks

The map verifier checked two executables, 1,666 entries, 1,230 compiled
entries and 6,444 calls. The clean Release build and the 1,774-export compare
DLL built without warnings. All 34 CTests passed. The longest tracked C
source or header is 400 lines. All 16 targeted Retail groups agreed with
the existing Retail audit at 200 cases per variant. Fifteen passed and the
tick wait remained weak. The Retail audit and game sources are unchanged.

## Earlier sweeps

| Result | Initial | Wave 1 | Wave 2 |
| --- | ---: | ---: | ---: |
| matches | 59 | 178 | 190 |
| weak_spec | 0 | 1 | 1 |
| matched_low_coverage | 0 | 2 | 2 |
| differs | 303 | 209 | 197 |
| error, excluding unresolved entries | 145 | 131 | 131 |
| Resolved groups | 507 | 521 | 521 |
| No unique entry, distinct base names | 190 | 178 | 178 |
| No unique entry, individual diagnostics | 255 | 242 | 235 |

The two no-entry rows count the same failures in different units. The runner emits a
diagnostic for each unresolved variant. Wave 2 has 756 records covering 652 rows in
resolved groups and 235 unresolved rows. Removing eight duplicate specs took out seven
unresolved rows and one sampled-effect row. A Demo keyboard variant added one row.
All 517 distinct addresses tested have compiled names. Eighteen of the 535 compiled
entries have no resolved group.

Run from the checkout with the checker virtual environment, the Warlords 1 research
directory as `$collection`, and the original files available locally.

```powershell
python -I tools/check_function.py --research $collection --edition demo-1.02 --all --json --budget 800
python -I tools/audit_integration.py --edition demo-1.02 --research $collection
```

The checker used seed 1, 200 cases per variant, the default 10-second native mutant
timeout and the default GOG install fallback for file fixtures. Wave 2 ran in bounded
parallel batches. The group list was checked against the full runner inventory and
affected groups were rerun after the address changes.

Failures can end on the first case. A `differs` result reports a discrepancy with the
current fixtures. Many inherited specs still contain Retail pointers or depend on
Retail-only initialization, so the cause may be the fixture or the game logic.
Of the 131 errors, 70 involve environment setup and 60 come from Unicorn. The case
watchdog also stopped `w1_switch_board_control_mode` on case 2.

The [address table](demo-spec-addresses.tsv) has 340 code pairs, 307 DS rows
(including two unpadded aliases) and three segment pairs.
It records the evidence for each translation. The slot scanner reads the immediate
of MOV CX at entry +6 in each image. Other sound checks pass explicit buffer offsets
and keep their test buffers at those offsets. No Retail block waiver applies to Demo.
The [live Demo city threat and garrison checks](check-specs-demo.tsv) hit 15/15 and
11/11 blocks respectively and each killed five mutants. No C implementation was added.

The twelve new matches cover the save directory, faction counters, pointer reads,
board tables and marker erasure, cursor direction, the two-bit mask, sound queue and
keyboard polling. The setup-key check hit 23 of 26 blocks. At 1000:65d1 the original
clears DX, so the equality branch comparing DX with -1 cannot reach 1000:6614.
The Demo variant documents this waiver. Two blocks remain unhit. The inherited
equivalence for the byte counter applies because the code tests only for zero.

`w1_append_list_payload` has unexplained survivors. `w1_allocate_list_tail` hit 6/13
blocks and `w1_release_picture_planes` hit 9/11. None is counted as passing.

## Earlier integration and Retail regression

The audit recomputes each cache key and checks the effective spec, live target and
planted faults. All 187 passing entries now have naming and compilation evidence.
The map verifier uses existing edition-specific evidence from `rebuilt-names.tsv`
and `name-map.tsv` where caller and replay records leave a gap. This also brings
previously indexed candidates without a passing proof into the ungated count.

| Demo integration state | Wave 1 | Wave 2 |
| --- | ---: | ---: |
| Complete | 8 | 34 |
| Block-proven | 61 | 153 |
| Ungated | 152 | 327 |
| Weak spec | 1 | 1 |
| Low coverage | 2 | 2 |
| Named | 59 | 76 |
| Indexed | 374 | 64 |
| Skipped | 170 | 170 |
| Total | 827 | 827 |

The regenerated maps and queue leave Retail unchanged. All 839 Retail candidates,
live targets and unresolved-call counts agree with the published audit. Its compiled
names for `offer_surrender` and `select_cycle_group` predate the `w1_` prefixes in
the maps. Both comparisons passed. The targeted Retail rerun covered 18 groups
at 200 cases. Seventeen matched and the existing weak battle-map timing check
remained weak. The published Retail report was retained.

## Historical inventory before D3

The 292 entries without compiled names excluded both newly mapped RETF stubs.
The direct-caller column excludes indirect-only calls as in `verify_maps.py`.

| Classification | Entries | Direct callers |
| --- | ---: | ---: |
| Microsoft runtime and x87 library | 154 | 0 |
| Hardware wrappers | 9 | 2 |
| False entries or parts of other bodies | 7 | 4 |
| Remaining application and support routines | 122 | 50 |
| Total | 292 | 56 |

The CRT region starts at the MZ entry 2fac:5140 and runs through the x87 helper
at 2fac:9015. Three already compiled runtime entries are outside the 154. The driver
count includes the palette wrapper at 1000:23b4 that calls int86 with interrupt 10h.
Only hardware-specific service routines are skipped. Picture decoders, menu behavior
and routines choosing sound effects remain in scope.

Comparing equal-length indexed bodies against compiled Retail entries and checking
reachable instruction bytes found only two exact bodies, both single-byte RETF.
Their callers disambiguate three identical Retail stubs. The second call in the
human-turn routine selects 1000:4512 ↔ 1312:24ac. The idle call between marker
animation and cursor selection selects 1000:57d0 ↔ 1583:10ca. Both pass the checker.

The remaining 122 cannot all be described as exclusive to Demo. Of these, 52 have
a shared Retail evidence label and another 17 have the same instruction shape as
a compiled Retail routine with operands masked. Neither observation proves equality.
Another 39 form a connected component around the Demo IFF/LBM loader in the call
graph restricted to unmapped picture routines. Two more release picture resources
or normalize a far pointer. The last 12 have no confirmed cross-edition relationship.
