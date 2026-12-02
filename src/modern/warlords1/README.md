# Warlords I DOS core

Retail 2.10's hero orders now call the reconstructed ruin and item selectors and, with a flying escort, the Warlord strike routine. A strike rolls once per eligible enemy city. It compares strength plus the roll with the best threshold, then saves the winning city's **unmodified** strength for the next comparison. The original inventory list, RNG state and all 24 bytes of each tested army agree across 960 DOS calls. [Strategy source](strategy.c) · [Original comparison](tests/compare_strategy.py)

The city AI follows the scenario's six links per city. When it expands, it collects neutral cities and selects the last undefended enemy city in the list. The tests check duplicates, occupied city tiles and the unused part of the result buffer against both originals. The demo weighs enemy distance and difficulty when assessing a threat. Retail instead checks for a human opponent or an army already targeting the city. [City source](cities.c) · [Original comparison](tests/compare_cities.py)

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
| `w1_find_army` | Counts armies on a tile, lists up to eight in descending slot order and returns the first. The donated W3 routine serves the same purpose. Both W1 editions compare the selected army's display priority with itself. |
| `w1_refresh_tile_occupancy`, `w1_refresh_army_tile_occupancy`, `w1_mark_army_tile_occupied` | Maintain one tile's occupancy. The refresh routines clear the bit if the tile is empty and return the lowest matching slot's byte offset in both DOS register words. A match at slot zero returns zero while preserving the occupied bit. |
| `w1_build_object_list` | Lists items carried by a particular army, items on a tile, all items or all named sites. Keeps the 50-entry ID list and its parallel display-name pointers in sync. |
| `w1_drop_fallen_hero_items` | Clears a dead hero's registration and places all carried items on the specified tile. The AI can then select the dropped items. |
| `w1_hero_strength_item_bonus` | Totals signed strength bonuses from each effect-1 item a hero carries. Retail calls this routine during battle preparation. The demo calculates the individual hero bonus inside its battle setup. |

The geometry names come from matching the order of operations, branches and distinctive return values to the donated code. Warlords III's `xDice` also takes a count, side count and bonus, but clamps rolls to the number of sides. Warlords I's two editions retain their own arithmetic. [Donated Warlords III movement code](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/newmv.cpp) · [Donated Warlords III dice routine](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/Sage4.1/sage4.cpp#L308)

The city search skips distance calculations for geographically ineligible candidates and stops once a qualifying distance is zero. The distance routine reads only its arguments, returns nonnegative values, and equal distances retain the first qualifying city. This preserves the result even when 16-bit squaring wraps to zero. The battle code preserves a DOS data-layout interaction: the casualty log and attacker-strength table overlap after 25 casualties. The comparison includes a crowded city battle that reaches this boundary. Both editions reroll a duel while the two hit tests agree. Certain strength pairs can roll forever, as in the original. [Gameplay source](gameplay.c)

The player and AI attack handlers reach the stack movement, battle and occupancy routines. On the retail disc these handlers start at `2289:0004` and `2289:119e`. Their demo counterparts start at `1000:d6b0` and `1000:e79b`. The aftermath handler releases fallen units at retail `2289:09c0` and demo `1000:dff3`. Each 24-byte army record retains the bytes that allocation and release leave untouched. The occupancy routine clears tiles in contiguous memory order. Each clearance updates a different word, and all tile clearing finishes before any army sets a bit. [Army source](army.c) · [Name and verification map](name-map.tsv)

## Checking the compiled results

City production allocates army slots, copies the producing city's unit statistics, assigns its serial number, charges upkeep and either places the army or sends it to another city. The turn routine also delivers earlier transfers, releases armies that have lost their destination, and checks city and port capacity. Each edition passed 80 direct recruitments and 80 complete city turns. The 1,440 comparisons include all 80 city records, 2,000 army slots, 17,004 map tiles, 800 serial counters, and the final group selection. Run `tests/compare_production.py` with the gameplay script's arguments below. [Production source](production.c) · [Comparison](tests/compare_production.py) · [Asset-free test](tests/production_test.c) · [Related Warlords III production code](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/prod.cpp#L210)

The stack-search comparison covers variable priorities, empty tiles, slot zero and crowds larger than eight. Each edition passed 384 original stack searches and occupancy updates, with 960 comparisons of return values, pointers, counts and affected map and army memory. Use `tests/compare_army_search.py` with the same arguments as the gameplay script below. [Comparison](tests/compare_army_search.py) · [Donated Warlords III findArmy](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/army.cpp#L175)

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

The inventory comparison uses the same arguments. For each edition it replays 160 object-list requests and 80 hero deaths. Retail also passed 128 calls to the separate hero strength-bonus routine. Checks include all stored names and IDs, the hero registration flags, and every item record, including carried items belonging to another hero. The donated Warlords III army code also clears a hero registration and drops equipment on death. Warlords I attaches each carried item to an army slot and always uses the supplied drop coordinates. [Inventory comparison](tests/compare_inventory.py) · [Asset-free test](tests/inventory_test.c) · [Warlords III hero death](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source/blob/3752fc74c82e56526333277f5e3837ada87b5bf2/src/versions/0.10b/War3/army.cpp#L135)
