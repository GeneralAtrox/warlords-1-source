# Warlords I DOS core

Retail 2.10 and demo 1.02 share five reconstructed functions. The [name map](name-map.tsv) records the evidence and the segmented Ghidra address of every routine in each executable. The original-label column gives the local disassembly label. The game executables lack original function symbols for these routines.

| Compiled API | Game behavior |
| --- | --- |
| `w1_lords_direction` | Returns north as 0, then 1 through 7 clockwise, or 255 for the same tile. |
| `w1_lords_distance` | Calls the signed absolute-value helper twice. The DOS game squares the deltas, adds their low 16 bits, returns 10,000 if the resulting sign bit is set, and otherwise truncates the square root. For example, distances for horizontal deltas of 181, 182 and 256 are 181, 10,000 and 0. |
| `w1_ms_abs` | Returns the signed 16-bit absolute value. The DOS minimum value remains −32,768. |
| `w1_ms_rand` and `w1_ms_srand` | Update or seed the same 32-bit Microsoft C random-number state. The caller supplies a pointer to represent the piece of DOS global memory these routines share. |

The geometry names come from matching the order of operations, branches and distinctive return values to the donated code. A helper introduced during reconstruction, `signed_dos_word`, preserves the signed result of 16-bit subtraction on host compilers. [Donated Warlords III movement code](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/newmv.cpp)

## Checking the compiled results

The standard CTest runs 23 captured cases without game files. Each row holds four coordinates and an initial RNG state, followed by the movement answers, signed absolute value, RNG return, updated state and state after seeding. The original DOS executables produced the same rows. [Fixture](tests/dos-cases.tsv)

The full comparison executes 905 vectors per edition. It uses signed-coordinate extrema, all direction branches, distances around arithmetic boundaries, and deterministic full-width coordinate and RNG samples. The verifier checks the checksum of each unpacked load image. In a temporary copy, it redirects the original startup call to game main to a test driver. The game initializes its own C and floating-point runtime before the driver calls the five original routines. DOSBox collects the results, which the native C executable then checks. [Comparison script](tests/compare_dos.py) · [DOS test driver](tests/dos_probe.s)

With Python and `keystone-engine==0.9.2`, run the following from the repository root after building the native test. Supply the paths to DOSBox and `warlords1_verify` for your machine.

```powershell
python src/modern/warlords1/tests/compare_dos.py --research "ResearchFiles/Warlords 1/decompilation" --dosbox "<DOSBox executable>" --native "<warlords1_verify executable>"
```

Pass `--dos-build "<DOS warlords1_verify executable>"` to check the Open Watcom build against the same captured outputs. Both the native x64 and 16-bit DOS builds matched all 905 vectors from each edition.
