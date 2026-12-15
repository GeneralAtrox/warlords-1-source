# Demo 1.02 gated audit, 2026-12-15

The [sweep](demo-sweep.tsv) records one result per resolved entry and prototype group.
The [integration audit](integration-demo.tsv) has one row per DOS entry. A passing group
can cover the same entry as another group. Gate results are separate from the evidence
required to name a routine or mark it reachable from the Windows game.

## Sweep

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

## Integration and Retail regression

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

## The 292 entries without compiled names

The [entry inventory](demo-remaining.tsv) excludes both newly mapped RETF stubs.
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
