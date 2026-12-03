# Retail board Options command

Plain O opens Options from the normal human board in retail 2.10. The key decoder at `1312:0540` folds uppercase letters, sets the modal flag and calls `155c:01ea` at `1312:076c`, then opens the panel through `1888:140a` at `1312:0774`. The demo board decoder at `1000:29c6` leaves its normal controls active. Alt+O separately toggles Observe in both editions. The original retail Alt+V menu reaches Options after four Down presses and Enter. The same menu also contains Stack in row one and Heroes in row three. Stack requires a selected army, and Heroes requires an owned hero. The demo has no Alt+V menu.

| Control | IDs | Board coordinates | Immediate change |
|---|---|---|---|
| Observe | `43–4a` | `x=29, y=22+15*side` | Toggles that side's Observe flag. Available for live computer factions. |
| Player | `4b–52` | `x=203, y=22+15*side` | Toggles that side between human and computer. Available for live factions. |
| Intense Combat | `53` | `x=203, y=142` | Toggles the global Intense Combat flag. |
| Enhance | `54–5b` | `x=315, y=22+15*side` | Toggles that side's Enhance flag. Available for live factions. |
| OK | `6a` | `x=289, y=144` | Closes the panel, restores standard controls and redraws the board. |

Coordinates are original DOS pixels for the top-left corner of each control. The 332×146 client begins at (22,12). Faction controls and Intense Combat use 32×16 rectangles. The text-button painter measures OK.

The control descriptor points at `DS:1634`. The button table reached by `1312:11e0` routes Observe, Player, Intense Combat and Enhance to their handlers from `1312:13b9`, `1312:13c9`, `1312:13d5` and `1312:13e5`, respectively. The OK branch at `1312:1426` dismisses the dialog with redraw enabled, then refreshes the strategic display.

The Player control keeps the current difficulty when switching to human. When switching to computer, it restores the difficulty captured at panel open. A faction already human when the panel opened uses difficulty 3. Observe stays recorded while its control is disabled on a human faction. Tab and right move right along the row, Shift+Tab and left move left, and up/down move to the nearest eligible row. Enter activates the focused control when the pointer is inside it. Escape leaves the panel open. The options change when activated, and OK preserves the changes.

The [Settings route replay](../src/modern/warlords1/tests/compare_settings_menu_route.py) checks these three menu rows, their control descriptors, and return to regular board controls. The [original Options replay](../src/modern/warlords1/tests/compare_board_options.py) exercises the original keyboard decoder, options initializer and button handlers. It checks the translated layout, all 26 control states, keyboard focus and activation, live setting changes, dismissal, and the demo key path. The fixture substitutes graphics calls and supplies measured dimensions for the OK text button.

The [playable panel](../src/modern/warlords1/faction_options.c) maps the original initializer at `200c:2414` to `w1_open_faction_options`. The control IDs above select the matching branches of `w1_apply_faction_option`. Both board frontends share the control positions, input handling and saved settings. The reconstructed panel displays checkboxes and numeric computer levels. The [board replay](../src/modern/warlords1/tests/replay_faction_options.py) loads an existing human-turn save with a positioned viewport, changes Player/Human, Enhance and Intense Combat, and compares the whole output file from each frontend with the original. Windows uses mouse clicks and DOS uses focus movement and Enter.
