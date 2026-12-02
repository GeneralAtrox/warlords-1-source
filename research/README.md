# DOS research indexes

Each address is a segmented Ghidra address in the corresponding edition's analysis image, loaded at segment 1000h. Two editions can use the same address for different functions. Use the edition column and original executable hash when examining a listing.

| Index | Contents |
| --- | --- |
| [Editions](editions.tsv) | Identity and research location of the original binaries |
| [Coverage](coverage.tsv) | Indexed, compiled and remaining function entries by edition, plus the number of unported direct callers of the reconstructed routines |
| [Functions](functions.tsv) | Every indexed entry with its original listing label, available naming evidence and C name where reconstructed |
| [Calls](calls.tsv) | Calls from the analysis export, including unresolved sites. For a corrected near call, the evidence column preserves the exported target and gives the original instruction bytes. |
| [Calls within the compiled modules](call-map.tsv) | Direct calls between reconstructed routines |
| [Callers still to reconstruct](callers.tsv) | Unported game routines that call a recovered function |

A generated address label or a name from a community listing is a starting point for investigation. The per-module name maps record which names were verified through symbols, Warlords III source, runtime behavior or original instructions. A blank compiled-name column means that entry has no corresponding reconstructed C function in this build. Function-entry counts are per edition and include repeated code.

To check the maps, run `python tools/verify_maps.py PATH_TO_ResearchFiles` from the checkout with the archived executables and per-release Ghidra exports available. Add `--write` to regenerate the tables after reviewing a source change.

The initial retail address work was compared with [the pinned Warlords I research](https://github.com/ateska/warlords/tree/949194416780d9d8c34d38f66add30dea29a267a).

The map checker decodes direct near calls from the hash-verified unpacked executables. These calls keep the current code segment. This corrects six retail and nine demo export entries, including three retail calls from the production turn to the unit allocator's caller. For example, at `2f0e:0c7d` the bytes `e8 90 03` call `2f0e:1010` in the same segment.
