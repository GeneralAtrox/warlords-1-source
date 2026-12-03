# Board menu pointer input

## Opening a heading from the board

The human-turn idle branch samples the cursor role and dispatches the live pointer. A nonzero menu command goes to the board shortcut dispatcher. The demo calls `1000:3f44` at `1000:283c`, then calls the shortcut dispatcher `1000:29c6`. The retail calls `1312:1dca` at `1312:03a6`, then calls `1312:0540`. Both pointer dispatchers stop when the board is busy or the driver's low three button bits are zero.

| Enabled normal-board area | Origin | Size |
| --- | --- | --- |
| Strategic map | (405, 1) | 218 × 156 |
| Tactical map | (8, 5) | 360 × 160 |
| Menu activation | (0, 0) | 639 × 5 |

The normal control table stores these areas in the same order in both editions. The dispatcher examines the enabled areas in reverse. Rectangle hit tests include the left and top edges and exclude the right and bottom edges. The menu activation area additionally requires cursor shape zero. The demo checks it at `1000:4034` and calls the menu in pointer mode at `1000:404a`. The corresponding retail instructions are at `1312:1eb6` and `1312:1eca`.

At y=1–4, the strategic cursor has shape 9 across x=405–623. Within x=405–622 the press goes to the strategic map. At x=623 both menu activation and strategic dispatch are suppressed. At y=0 the last heading is available in that span. At x=624–638 it is available across all five activation rows. At y=5 the tactical-map rectangle starts. The demo idle branch routes that rectangle to tactical orders. Retail processes tactical presses in its separate held-pointer dispatcher `1312:1f84`, called for the primary and secondary press events.

The strategic dispatch tests the raw pointer position, reads the active cursor hotspot offset, then calls the focus routine with `(pointer_x + hotspot_x - 411) / 2` and `pointer_y + hotspot_y - 7`. This uses signed division with truncation toward zero. Shape 9 adds `(13,7)` in both editions, so a normal press at `(405,1)` centers on map coordinates `(3,1)`, and the last strategic pixel at `(622,156)` centers on `(112,156)`. The focus routine clamps the tactical viewport's top-left tile after subtracting four from each coordinate.

The original tactical redraw recenters from the same saved focus. Both editions write the six viewport words in order `top, left, bottom, right, x, y`. The replay verified complete saves after `(405,1)`, which writes `0, 0, 7, 8, 3, 1`, and `(622,156)`, which writes `148, 100, 155, 108, 112, 156`. The latter preserves the out-of-map focus while the tactical bounds remain within the map. Primary and secondary presses yield identical saves.

## Heading and row geometry

The menu resolves headings back to front using y=0–8, so the next heading's x origin wins wherever two heading rectangles overlap. An initial press at x=0–7 reaches the menu controller and finds no heading. After activation, the moving pointer can reach the last heading beyond the activation area's right edge because heading lookup uses its own rectangles.

The panel top is y=10. The original campaign font metrics and menu strings produce these sizes and row offsets with all rows available.

| Heading | Panel x | Width × height | Accelerator x offset | Row top offsets |
| --- | ---: | ---: | ---: | --- |
| Alt+A | 8 | 151 × 13 | 132 | 2 |
| Alt+G | 72 | 159 × 57 | 108 | 2, 12, 24, 34, 46 |
| Alt+C | 120 | 111 × 43 | 76 | 2, 12, 22, 32 |
| Alt+R | 200 | 135 × 63 | 100 | 2, 12, 22, 32, 42, 52 |
| Alt+H | 272 | 103 × 53 | 68 | 2, 12, 22, 32, 42 |
| Alt+V, retail | 336 | 135 × 55 | 100 | 2, 12, 22, 32, 44 |
| Alt+E | 336 demo, 384 retail | 135 × 13 | 84 | 2 |

Available row hitboxes span the panel width and nine pixels starting at the row top. A separator adds two pixels to subsequent row offsets. The row highlight starts one pixel right of the panel and one pixel above the row top, with width equal to the panel width minus three and height nine.

## Available rows, check marks and captions

Both DOS builds store separate 32-bit availability and check-mark masks at offsets `0x12` and `0x18` in each heading record. The shipped campaign table enables every listed row and starts with all check marks clear. The human board calls the one-instruction idle hook at demo `1000:57d0` and retail `1583:10ca` before updating its cursor. The hook leaves both masks intact. The original entry inventory has no incoming callers for the row availability and check-mark setters.

The renderer still honors either mask when populated. An unavailable row retains its vertical spacing, receives the sentinel `255` in the hit-test table and uses the disabled font. A nonzero check-mark mask reserves seven pixels before the row label, and selected bits draw the `&` glyph in that column. Labels and accelerator captions use the FONTS band at y=48 for available rows and y=72 for disabled rows. These campaign fonts use eight-pixel glyphs. Their color word is 1 in the normal palette and 15 in the alternate palette. The glyph renderer copies pixels from the selected source band.

Observe and Sound change their caption pointers directly. Both flags start at one with the captions `Observe Off` and `Sound Off`. Turning a flag off changes the caption to `On`, offering the opposite action. Neither command sets a check mark. The [menu display replay](../src/modern/warlords1/tests/compare_board_menu_display.py) verifies the preset masks, both directions of each toggle, and the original drawing coordinates and font bands for normal, disabled and checked rows.

## Drag and release

The controller resamples the heading and row during each pointer-mode poll. Moving across a heading switches panels. Moving outside all headings keeps the current panel open and recomputes its row from the pointer. The original poll converts primary and secondary button releases into events 2 and 4. Either event ends pointer mode after a last heading and row lookup at the release coordinates. Releasing on an available row returns its command. Releasing on a heading, divider or other non-row position returns zero. The mouse driver's third button bit can start the modal. The event poll creates release events only for the primary and secondary buttons.

| Routine | Demo 1.02 | Retail 2.10 |
| --- | --- | --- |
| Normal board controls | `1000:4514` | `155c:000e` |
| Cursor role update | `1fb6:b40c` | `31e1:0042` |
| Menu controller | `1000:4830` | `1583:012a` |
| Open and lay out menu | `1000:4c82` | `1583:057c` |
| Pointer selection update | `1000:4be8` | `1583:04e2` |
| Pointer heading lookup | `1000:5338` | `1583:0c32` |
| Pointer row lookup | `1000:51d6` | `1583:0ad0` |
| Sample button transitions | `1fb6:db16` | `3457:0100` |

The [original pointer replay](../src/modern/warlords1/tests/compare_board_pointer_menu.py) runs the original board descriptor and menu setup, dispatchers, font measurement, row layout and event queue. It supplies mouse coordinates and button states, records map dispatch and replaces framebuffer operations and host services. It tests each heading boundary, both map overlaps, movement between headings and rows, both release buttons, the right and bottom edges of a real row, and release over a divider.

The rebuilt board uses the ten rows at y=190 in the local ARMIES sheet for the menu bar. Its heading and row highlights apply the original color masks, 7 and 15 respectively. The active-row text uses glyph band 48 in FONTS. Windows and DOS accept drag selection through their normal mouse input paths. The About replay also releases outside a highlighted row on Windows, then verifies that the board background is restored. The strategic map replay compares complete saves for raw coordinates (405,1), (407,80) and (622,156) and reloads the last save to verify that focus (112,156) survives a round trip. [Mouse menu replay](../src/modern/warlords1/tests/replay_about_board.py) | [Strategic map replay](../src/modern/warlords1/tests/replay_strategic_click.py)
