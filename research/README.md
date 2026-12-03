# DOS research indexes

Each address is a segmented Ghidra address in the corresponding edition's analysis image, loaded at segment 1000h. Two editions can use the same address for different functions. Use the edition column and original executable hash when examining a listing.

| Index | Contents |
| --- | --- |
| [Editions](editions.tsv) | Identity and research location of the original binaries |
| [Source file map](source-file-map.tsv) | Previous and current paths for files moved during source organization. |
| [EGA callbacks](ega-callbacks.tsv) | Four installed graphics pointers per edition. The [original setup replay](../src/modern/warlords1/tests/compare_ega_callbacks.py) reads each pointer before and after EGA setup. The calls index marks instructions using those slots with the target observed in that mode. |
| [Coverage](coverage.tsv) | Indexed, compiled and remaining function entries by edition, plus the number of unported direct callers of the reconstructed routines |
| [Shared leaf routines](shared-leaf-caller-names.tsv) | Seventeen matching routines per edition identified from identical instruction bytes and original DOS execution. Tests cover rectangle changes, string and memory operations, signed decimal conversion EGA plane selection and masked sprite copies. |
| [Functions](functions.tsv) | Every indexed entry with its original listing label, available naming evidence and C name where reconstructed |
| [DOS interrupt functions](dos-interrupt-symbols.tsv) | Seven shared library names recovered in retail 2.10 and demo 1.02, with the original Warlords I addresses and hashes. The [companion program index](dos-interrupt-donors.tsv) identifies the seven Warlords II files that preserve these names. |
| [Board caller names](board-caller-names.tsv) | Descriptive names for paired demo and retail board routines, with original call sites and unpacked byte hashes |
| [Combat caller names](combat-caller-names.tsv) | Names for the battle animation routines in both editions |
| [Strategic caller names](strategic-caller-names.tsv) | Names for computer-turn display, production dispatch and board focus helpers |
| [Player input caller names](player-input-caller-names.tsv) | Names for pointer and field selection, selection markers and city review dispatch |
| [Dialog caller names](dialog-caller-names.tsv) | Names for construction confirmations, paid hero offers, shared dialog dispatch and the original window stack |
| [Save caller names](save-caller-names.tsv) | Names for slot scanning, the save/load dialog, save/load dispatch and removable-media prompts |
| [Resource caller names](resource-caller-names.tsv) | Names for DOS startup, disk probes and interface and world picture loading |
| [Setup menu names](menu-caller-names.tsv) | Names for faction control selection, drawing and menu input |
| [Production and board action names](production-action-caller-names.tsv) | Original production review and vectoring, inventory dispatch, status and navigation callers |
| [Army report caller names](army-report-caller-names.tsv) | Original army and hero report windows, selection updates and board status panels |
| [Battle and city caller names](battle-city-caller-names.tsv) | Original board keys, confirmed razing and retail production vector review |
| [Calls](calls.tsv) | Calls from the analysis export, including unresolved sites. For a corrected near call, the evidence column preserves the exported target and gives the original instruction bytes. |
| [Calls within the compiled modules](call-map.tsv) | Calls between reconstructed routines, with any mode-specific indirect targets marked in the evidence column |
| [Callers still to reconstruct](callers.tsv) | Unported game routines that call a recovered function |

A generated address label or a name from a community listing is a starting point for investigation. The per-module name maps record which names were verified through symbols, Warlords III source, runtime behavior or original instructions. A blank compiled-name column means that entry has no corresponding reconstructed C function in this build. Function-entry counts are per edition and include repeated code.

To check the maps, run `python tools/verify_maps.py PATH_TO_ResearchFiles` from the checkout with the archived executables and per-release Ghidra exports available. Add `--write` to regenerate the tables after reviewing a source change.

The initial retail address work was compared with [the pinned Warlords I research](https://github.com/ateska/warlords/tree/949194416780d9d8c34d38f66add30dea29a267a).

The map checker decodes direct near calls from the hash-verified unpacked executables. These calls keep the current code segment. This corrects six retail and nine demo export entries, including three retail calls from the production turn to the unit allocator's caller. For example, at `2f0e:0c7d` the bytes `e8 90 03` call `2f0e:1010` in the same segment.

Both Warlords I editions contain the same 296-byte interrupt module as the Warlords II scenario editors, installers and diagnostic tools listed above. Each tool's embedded Borland debug table names the vector setter and the three install/restore pairs. All instructions, handler offsets, calls and branch destinations agree after accounting for the placement of four saved vectors and three installed flags. Run `python tools/match_interrupt_symbols.py PATH_TO_ResearchFiles` to reproduce the comparison. It stops at the last return in the shared module.

With Python Unicorn 2 installed, run `python tools/replay_interrupt_handlers.py PATH_TO_ResearchFiles` to execute the original Warlords I instructions from both editions. The replay supplies the DOS vector service and keyboard port, verifies that installation and removal preserve the previous handlers, and checks Ctrl+C filtering, Ctrl+Break and critical-error handling. These names identify the library code used by Warlords I. The function index records C reconstruction separately.

The [timed-message routines](timed-messages.tsv) have descriptive names derived from the original battle callers. The [replay](../src/modern/warlords1/tests/compare_timed_message.py) executes both DOS routines together and checks centering, color, null text, input dismissal, timeout, a clock-word rollover and a backwards clock step in each edition.

The board, combat and strategic caller names were assigned from observed control flow and draw arguments in both editions. The map verifier checks the original code hashes and decodes each cited near or far call. Warlords III names identify later routines with a comparable role where the source supports that comparison.

The battle and capture callers were traced through city-footprint lookup, tactical and strategic selection markers, and the backdrop drawn before formations. Direct DOS replay checked the four footprint tiles, overlaps and misses, marker clearing and restore coordinates, and the retail plain, city, woodland and water backdrop draw calls. The demo backdrop returns immediately. The [battlefield replay](../src/modern/warlords1/tests/compare_battlefield.py) also covers capture and defeat for regular and neutral battles.

The original ruin overlay replay checked six calls per DOS edition for the arrival and casualty images, viewport coordinates and final viewport blit. The [hero site order replay](../src/modern/warlords1/tests/compare_site_orders.py) checks the surrounding gameplay state. The original sound routines were replayed with simulated DOS interrupt and timer services. The replay checked muted playback, sample cache and cleanup, the port writes for three divisors, vector restoration and the retail sound-driver dispatch. Sample file I/O and audio output were supplied by the replay.

The original player control replay checked 49 demo calls and 54 retail calls. It covered descriptor state, pointer hit tests, held-button feedback, the order of button redraws and button frame arguments under both display settings. The retail replay also checked held tactical pointer dispatch. The [player order replay](../src/modern/warlords1/tests/compare_player_orders.py) checks selection, movement and attacks through the original DOS gameplay routines.

The original board input dispatch replay checked 60 calls per DOS edition, including modal keys, menu accelerators, button and pointer tables, nested cursor hiding, startup focus and queued computer-turn keys. The replay supplied mouse-driver input, draw call capture and menu return values.

The turn and strategy replay checked 63 original calls per edition, including every deferred action value through 43, out-of-range actions, setup drawing, marker timing, post-surrender inspection and setup keys. The [strategic report replay](../src/modern/warlords1/tests/compare_army_map_reports.py) checks the Find and Army Info paths through their original dispatchers. The [turn replay](../src/modern/warlords1/tests/compare_turns.py) checks full saves and production and warning boundaries.

The original window-event and board transition replay checked 36 cases per DOS edition. It exercised event record creation, queue insertion, filtering and removal, mouse and keyboard event collection, second presses, window coordinates, hero object navigation and the return from city production review. The replay supplied hardware state and recorded draw calls. The [city order replay](../src/modern/warlords1/tests/compare_city_orders.py) and [inventory replay](../src/modern/warlords1/tests/compare_inventory.py) also check the surrounding original gameplay.

The original campaign resource replay checked 46 calls per DOS edition for display setup, aligned picture allocation, plane filling and release, resource streams, and valid and missing picture files. The [terrain replay](../src/modern/warlords1/tests/compare_terrain_view.py) compared 28 complete original picture loads and 24 terrain windows, and the [world start replay](../src/modern/warlords1/tests/compare_world_start.py) compared seven new campaigns per edition and reloaded their saves in DOS.

Both original editions were also exercised directly for campaign cursor setup and screen-edge clamping, the two DOS mouse movement scaling branches, one-plane mask allocation, display stride and pixel packing, and the eight campaign font descriptors under each palette setting.

The [demo truce item-order aliases](demo-truce-item-aliases.md) trace item orders 204–213 to their original DOS memory writers and verify the order outcomes on saved Illuria boards.

The [retail board Options command](retail-board-options.md) records its original menu, keyboard and button paths, the controls, and each setting's immediate effect.

The [original board file shortcuts](board-file-shortcuts.md) record the retail Alt+L and Alt+S slot workflows and the corresponding demo notices.

The [original board quit confirmation](board-quit.md) records Ctrl+Q routing, keyboard focus, and the Exit and Cancel paths in both DOS editions.

The [retail Production review](retail-vector-review.md) records the plain L shortcut, city and route controls, treasury changes and order persistence.

The [vector arrival controls replay](../src/modern/warlords1/tests/compare_vector_arrival_controls.py) checks 42 original cases per edition, including notice dismissal while units continue arriving, blocked production and the city roster icon draw calls.

The [production panel helper replay](../src/modern/warlords1/tests/compare_production_panel_helpers.py) checks both editions for city control initialization, caption placement, font metrics, glyph advances, original CRT formatting, and all four EGA planes for context-relative and explicit picture rectangles and span drawing.

The [army and combat helper replay](../src/modern/warlords1/tests/compare_army_combat_helpers.py) checks cursor actions, attack fallback directions, marker state, aligned sprites and original BIOS tick handling in both DOS editions.

The [battle window helper replay](../src/modern/warlords1/tests/compare_battle_window_helpers.py) checks both DOS editions for window creation phases, nested window restoration, drawing context initialization and stacking, screen-to-window translation, BIOS key polling and compiler stack reservation. The same replay checks the pointer redraw guard, menu heading and row hit tests, and the elapsed clock used by army movement. The window fixture records drawing-context and pointer calls, and the clock fixture supplies fixed time samples. The replay also checks the original altar, throne and army disband dialog controls and caption arguments.

The [tactical display replay](../src/modern/warlords1/tests/compare_tactical_display_helpers.py) checks both editions for bounded focus steps, report ink remapping and BIOS delay behavior across a tick-word rollover. It records tactical redraw calls and supplies fixed BIOS tick samples.

The [human turn opener replay](../src/modern/warlords1/tests/compare_start_turn_notices.py) checks notice order, the demo round-40 transition, selection reset, and what each edition focuses after a capital changes hands. It records notice calls and supplies the formatted turn label. It also checks war notice input and cleanup using supplied window events. The battle window replay also verifies the two surrender controls and seven caption positions.

The [original pull-down replay](../src/modern/warlords1/tests/compare_board_menu_dispatch.py) checks eleven command selections per edition through keyboard and pointer events. It covers unavailable rows, saved selection, heading changes, cancellation, panel restoration and reverse command lookup. The fixture supplies event records and records panel calls.

The [original board pointer menu trace](board-pointer-menu.md) records the map and menu activation rectangles, edition-specific heading geometry, measured dropdown dimensions and release behavior. Its replay supplies mouse samples to both original DOS editions and retains their event decoding and command lookup.

The [strategic focus marker trace](strategic-focus-marker.md) records the original mask, palette indices, background restore and visibility through the shared strategic redraw and visible reports.

The [original menu display replay](../src/modern/warlords1/tests/compare_board_menu_display.py) checks row layout, highlight rectangles, saved-background restoration, ASCII shortcut folding and button focus in both DOS editions. It records the original panel's drawing and picture callbacks and supplies fixed font metrics.

The [original report menu replay](../src/modern/warlords1/tests/compare_original_report_menu.py) initializes the board menu through its original control-mode transition and opens Cities through Alt+R, Down and Enter. Both DOS editions return the Cities command and scale eight bar values. The replay supplies keyboard events and records menu drawing and report bar calls.

The [original Disband menu replay](../src/modern/warlords1/tests/compare_disband_menu_route.py) selects Disband through Alt+C, Down, Down and Enter in both DOS editions. It checks the confirmation control descriptor, both choices, upkeep and protection of a hero in a group. The same replay selects Build through Alt+C and Enter, then checks the 100-gold quote and tower terrain after both choices. The Raze cases check the demo restriction and both retail confirmation choices, including city neutralization, lost income and cancellation of an incoming production route. The fixture supplies menu events and replaces drawing calls.

The [original About replay](../src/modern/warlords1/tests/compare_about_menu.py) opens the credits with the question-mark key and Alt+A followed by Enter in both DOS editions. It verifies the client rectangle, eleven text draw calls, and restoration of board controls through Cancel. Escape leaves the dialog open.
