# Retail board Production review

Plain L opens the retail Production review. It is a separate command from P, which displays a production chart, and Alt+L, which opens the load dialog. The demo leaves the board active when L is pressed.

The retail board decoder at `1312:0540` routes L through its letter jump table to `1312:07a0`. The city lookup at `200c:0dda` searches the active side's cities against the board focus, starting at the highest index and retaining the first equal-distance result. If it finds a city, `155c:0206` installs the control and pointer tables and `1888:144a` opens the 332Ãƒâ€”146 client at (22,12). If there are no owned cities, the board remains active.

| Control | ID or key | Original effect |
|---|---|---|
| Production choice | F5Ã¢â‚¬â€œF8 | Selects up to four available unit types in their city order. Prod and Loc are disabled when gold cannot cover the selected cost. Ship type 5 enables only local production. |
| Prod | `5d` | Pays for the selected unit, restarts its production and clears vectoring. |
| Loc | `5e` | Starts destination selection and switches to the destination controls. |
| Destination arrows | `5f`, `60` | Cycle through owned cities by index in either direction, wrapping at the ends. |
| Destination star | `61` | Chooses the displayed city. A valid order pays the production cost and sets the route coordinates. |
| Stop | `62` | Clears remaining production time and the vector flag without changing the destination coordinates or the treasury. |
| Next, Prev | `63`, `64` | Cycle the reviewed owned city in either direction. |
| Incoming routes | `65Ã¢â‚¬â€œ68` | Open the source city for the selected incoming row. |
| Outgoing route | `69` | Opens the outgoing destination city. |
| OK | `5c` | Returns to the board with any changes already applied. |

The strategic map selection helper at `200c:0ed8` ignores the nearest candidate when it is more than six tiles away. It rejects the source city and a destination with four existing routes from the active side. The route table at `200c:000c` lists up to four incoming sources in descending record order. The production choice applies through the existing original setter at `200c:13f4`, which resets production progress before writing an optional route.

The [original Production review replay](../src/modern/warlords1/tests/compare_board_vector_review.py) loads early and later Illuria saves, stages a known route and two known production choices, and exercises the original board decoder and button dispatch. It verifies both accepted production orders and their exact treasury debits, rejected choices, route browsing, and the Stop order. The original loader restores the saved route and remaining production. The fixture supplies graphics boundaries and, when only one city is owned, grants a second existing city for the route test. The demo comparison preserves every save byte.

The [playable board replay](../src/modern/warlords1/tests/replay_vector_review.py) stages two friendly cities in an Illuria campaign and compares all save bytes after local production, a paid route, and a Stop order. Windows uses the on-screen buttons and DOS uses the keyboard. The roster, production orders and armies in transit use the original army sheet. [Icon comparisons](../src/modern/warlords1/tests/compare_board_overlays.py) check the rendered units against both retail artwork sets. The [keyboard focus replay](../src/modern/warlords1/tests/compare_vector_review_focus.py) checks 270 transitions and 42 visibility flags against the retail executable, covering all button positions before unit selection, after selection, and while choosing a destination. Disabled visible buttons can receive focus. Loc replaces Prod, Loc and Stop with the two destination arrows and the star, while keeping the city-browsing controls visible. The complete panel image still needs comparison.

The overview shows owned cities, with separate markers for the reviewed city, active production and idle production. Its border identifies a receiver even when the only sender belongs to another faction. The [four-plane comparison](../src/modern/warlords1/tests/compare_city_vector_map.py) covers both retail artwork sets. The board confines drawing to its overview when a malformed city occupies the final map row; the original can write beyond its picture allocation in that case.

The [map and roster selection replay](../src/modern/warlords1/tests/compare_vector_review_picks.py) checks the six-tile selection radius, coincident cities, full destinations, insufficient funds, ship production and repeated empty roster choices. The star resolves the displayed coordinates through the same nearest-city search as a map click. Invalid destinations request the original feedback tone and display the corresponding 34 by 16 scenery glyph. When self-routing and the incoming limit both apply, the full-destination glyph takes precedence.

When the player owns one city, Next and Prev preserve the selected unit. The [navigation replay](../src/modern/warlords1/tests/compare_vector_review_navigation.py) exercises both directions, table wraparound, all four incoming rows and the outgoing route. It also checks a linked source owned by another faction. The playable board replay verifies that the player can place the selected order after browsing a single city.
