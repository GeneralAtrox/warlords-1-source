# Warlords I DOS core

The [exploration module](exploration.c) reconstructs the hero AI's selection of ruins and dropped magic items in both editions. Ruin selection uses the player's six-site preference table, skips used Seer and Oracle sites, and consumes a die roll for every candidate surviving the map and site filters. Item selection ranks distance against signed item value. Failed ruin searches set distance to 10,000. Failed item searches preserve both output words. Compare the native probe with DOSBox using the same `--research` and `--dosbox` arguments described below and `--library PATH_TO_warlords1_gameplay_probe`. [Exploration comparison](tests/compare_exploration.py) · [Optimization proofs](../../../research/optimizations.md)

The retail 2.10 and demo 1.02 implementations preserve the edition differences found in the DOS executables. The [name map](name-map.tsv) records the evidence and the segmented Ghidra address of each reconstructed routine. The original-label column gives the local disassembly label.

| Compiled API | Game behavior |
| --- | --- |
| `w1_lords_direction` | Returns north as 0, then 1 through 7 clockwise, or 255 for the same tile. |
| `w1_lords_distance` | Calls the signed absolute-value helper twice. The DOS game squares the deltas, adds their low 16 bits, returns 10,000 if the resulting sign bit is set, and otherwise truncates the square root. For example, distances for horizontal deltas of 181, 182 and 256 are 181, 10,000 and 0. |
| `w1_ms_abs` | Returns the signed 16-bit absolute value. The DOS minimum value remains −32,768. |
| `w1_ms_rand` and `w1_ms_srand` | Update or seed the same 32-bit Microsoft C random-number state. The caller supplies a pointer to represent the piece of DOS global memory these routines share. |
| `w1_dice` | Rolls the requested number of dice and adds the bonus. A maximum RNG result can roll one above the die size. The 16-bit sum and x87 rounding are reproduced across native and DOS compilers. |
| `w1_nearest_ai_target_city` | Searches 80 cities in descending index order, retaining the first distance tie and treating three island cities specially. Demo excludes the player's own cities. Retail permits them. |
| `w1_initialize_ai_hostility` | Initializes computer players' hostility scores, raises hostility toward a preferred opponent and clears every war target. Demo consumes an additional random draw and uses its own score distribution. |
| `w1_resolve_battle` | Resolves both prepared stacks, updates unit wounds and alive flags and records the casualty order used by the battle display. Retail intense combat uses twelve-sided dice. Demo always uses ten. |
| `w1_allocate_army_slot` and `w1_release_army_slot` | Allocate the earliest free slot in the 2,000-record army pool; a released army reduces its owner's upkeep and becomes available again. |
| `w1_move_attacking_stack` | Moves a selected army or stack onto the attacked tile, charges movement points and scrolls or recenters the viewport. |
| `w1_rebuild_army_occupancy` | Rebuilds the occupancy bit on all 17,004 map tiles from the live army records. |

The geometry names come from matching the order of operations, branches and distinctive return values to the donated code. Warlords III's `xDice` also takes a count, side count and bonus, but clamps rolls to the number of sides. Warlords I's two editions retain their own arithmetic. [Donated Warlords III movement code](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/newmv.cpp) · [Donated Warlords III dice routine](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/Sage4.1/sage4.cpp#L308)

The city search skips distance calculations for geographically ineligible candidates and stops once a qualifying distance is zero. The distance routine reads only its arguments, returns nonnegative values, and equal distances retain the first qualifying city. This preserves the result even when 16-bit squaring wraps to zero. The battle code preserves a DOS data-layout interaction: the casualty log and attacker-strength table overlap after 25 casualties. The comparison includes a crowded city battle that reaches this boundary. Both editions reroll a duel while the two hit tests agree. Certain strength pairs can roll forever, as in the original. [Gameplay source](gameplay.c)

The player and AI attack handlers reach the stack movement, battle and occupancy routines. On the retail disc these handlers start at `2289:0004` and `2289:119e`. Their demo counterparts start at `1000:d6b0` and `1000:e79b`. The aftermath handler releases fallen units at retail `2289:09c0` and demo `1000:dff3`. Each 24-byte army record retains the bytes that allocation and release leave untouched. The occupancy routine clears tiles in contiguous memory order. Each clearance updates a different word, and all tile clearing finishes before any army sets a bit. [Army source](army.c) · [Name and verification map](name-map.tsv)

## Checking the compiled results

The standard CTest runs 23 captured cases without game files. Each row holds four coordinates and an initial RNG state, followed by the movement answers, signed absolute value, RNG return, updated state and state after seeding. The original DOS executables produced the same rows. [Fixture](tests/dos-cases.tsv)

The full comparison executes 905 vectors per edition. It uses signed-coordinate extrema, all direction branches, distances around arithmetic boundaries, and deterministic full-width coordinate and RNG samples. The verifier checks the checksum of each unpacked load image. In a temporary copy, it redirects the original startup call to game main to a test driver. The game initializes its own C and floating-point runtime before the driver calls the five original routines. DOSBox collects the results, which the native C executable then checks. [Comparison script](tests/compare_dos.py) · [DOS test driver](tests/dos_probe.s)

With Python and `keystone-engine==0.9.2`, run the following from the repository root after building the native test. Supply the paths to DOSBox and `warlords1_verify` for your machine.

```powershell
python src/modern/warlords1/tests/compare_dos.py --research "<research collection>/Warlords 1/decompilation" --dosbox "<DOSBox executable>" --native "<warlords1_verify executable>"
```

Pass `--dos-build "<DOS warlords1_verify executable>"` to check the Open Watcom build against the same captured outputs. Both the native x64 and 16-bit DOS builds matched all 905 vectors from each edition.

The gameplay comparison executes 2,374 cases per edition against the native library. Each edition passed 7,323 return-value and memory comparisons. These include the RNG state after every dice call, all 64 diplomacy scores, and each participant's transient and persistent wounds after a battle. The original game's own CRT, random-number routines, x87 helpers and battle loop execute under DOSBox. [Comparison script](tests/compare_gameplay.py) · [DOS probe](tests/gameplay_probe.s)

```powershell
cmake --build build/native --config Release --target warlords1_gameplay_probe
python src/modern/warlords1/tests/compare_gameplay.py "<path to warlords1_gameplay_probe shared library>" --research "<research collection>/Warlords 1/decompilation" --dosbox "<DOSBox executable>"
```

Run `tests/compare_armies.py` in place of `tests/compare_gameplay.py` with the same arguments to replay army management. Each edition passed 320 cases and 2,400 memory and return comparisons. These cover full army pools, complete map occupancy, signed upkeep, duplicate selection slots, viewport scrolling and edges, and exhausted pools. The standard army CTest also runs without the original executable. [Comparison script](tests/compare_armies.py) · [Asset-free test](tests/army_test.c)
