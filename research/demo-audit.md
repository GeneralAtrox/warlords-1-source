# Demo 1.02 gated audit, 2026-12-15

The [sweep](demo-sweep.tsv) records one result per resolved entry and prototype group.
The [integration audit](integration-demo.tsv) has one row per DOS entry. A passing group
can cover the same entry as another group. Gate results are separate from the evidence
required to name a routine or mark it reachable from the Windows game.

## Sweep

| Result | Initial | After address and spec fixes |
| --- | ---: | ---: |
| matches | 59 | 178 |
| weak_spec | 0 | 1 |
| matched_low_coverage | 0 | 2 |
| differs | 303 | 209 |
| error, excluding unresolved entries | 145 | 131 |
| Resolved groups | 507 | 521 |
| No unique entry, distinct base names | 190 | 178 |
| No unique entry, individual diagnostics | 255 | 242 |

The two no-entry rows count the same failures in different units. The runner emits a
diagnostic for each unresolved variant. The final invocation has 763 records, covering
652 rows in resolved groups plus 242 unresolved rows. Of the 517 distinct DOS addresses
tested, 515 already have compiled names and two are the RETF matches described below.
Eighteen of the 533 recorded compiled entries have no resolved group.

Run from the checkout with the checker virtual environment, the Warlords 1 research
directory as `$collection`, and the original files available locally.

```powershell
$env:PYTHONPATH = "tools/dos_check"
python -m dos_check --repo . --research $collection --edition demo-1.02 --all --json --budget 180
python -m dos_check --repo . --research $collection --edition demo-1.02 --json --budget 600 w1_cache_effect_sample w1_play_sampled_effect
python tools/audit_integration.py --edition demo-1.02 --research $collection
```

The checker used seed 1, 200 cases per variant, the default 10-second native mutant
timeout and the default GOG install fallback for file fixtures. The initial run used a
90-second batch limit. The 180-second sweep initially returned 177 matches and
132 errors. The bounded retry of `w1_cache_effect_sample` passed in 290 seconds,
accounting for the final totals. The sampled-effect playback check also passed.

Failures can end on the first case. A `differs` result reports a discrepancy with the
current fixtures. Many inherited specs still contain Retail pointers or depend on
Retail-only initialization, so the cause may be the fixture or the game logic.
Of the 131 errors, 70 involve environment setup and 60 come from Unicorn. The case
watchdog also stopped `w1_switch_board_control_mode` on case 2.

The [address table](demo-spec-addresses.tsv) has 340 code pairs, 294 DS operand pairs
and three segment pairs.
It records the evidence for each translation. The slot scanner reads the immediate
of MOV CX at entry +6 in each image. Other sound checks pass explicit buffer offsets
and keep their test buffers at those offsets. No Retail block waiver applies to Demo.
The [live Demo city threat and garrison checks](check-specs-demo.tsv) hit 15/15 and
11/11 blocks respectively and each killed five mutants. No C implementation was added.

`w1_append_list_payload` has unexplained survivors. `w1_allocate_list_tail` hit 6/13
blocks and `w1_release_picture_planes` hit 9/11. None is counted as passing.

## Integration and Retail regression

The audit verified 178 groups across 175 entries. Eight entries are complete and
61 are block-proven. Another 105 remain indexed and one remains named despite
passing gates because naming evidence or a compiled name is missing. The audit
recomputes each cache key and checks the effective spec, live target and planted faults.

Retail retained the same 697 group resolutions, 691 DOS entries and 839 static
inventory rows. The targeted regression run verified 252 groups across 249 entries
at 200 cases, including every shared group that passed on Demo. The published Retail
audit was left in place. The standalone map verifier stops
at the existing `offer_surrender` label because the definition is `w1_offer_surrender`.
No function or coverage index was regenerated.

## The 294 entries without compiled names

The [entry inventory](demo-remaining.tsv) keeps the original 533/294 split intact.
The direct-caller column excludes indirect-only calls as in `verify_maps.py`.

| Classification | Entries | Direct callers |
| --- | ---: | ---: |
| Microsoft runtime and x87 library | 154 | 0 |
| Hardware wrappers | 9 | 2 |
| False entries or parts of other bodies | 7 | 4 |
| Exact Retail returns | 2 | 0 |
| Remaining application and support routines | 122 | 50 |
| Total | 294 | 56 |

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
