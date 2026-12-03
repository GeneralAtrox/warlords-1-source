# Strategic focus marker

The focus marker uses a 19 × 9 rectangle at `(96,128)` in the original ARMIES picture. Its screen origin is `(411 + 2 * anchor_x, 7 + anchor_y)`. The draw routine first saves 32 × 9 pixels of the background, aligned down to an eight-pixel boundary. It uses the separate ARMIES mask for the unaligned sprite and restores the same background rectangle when erasing it.

Both editions use transparent palette index 0 with ARMIES and their normal palette. The opaque pixels in the marker use indices 1 and 5. Retail EARMIES uses transparent index 13 and opaque indices 15 and 8 in the same pattern. The published demo archive provides the normal image.

At the far-right anchor `(108,152)`, the marker starts at screen x=627. The original planar blitter writes the portion beyond x=639 into the left edge of the next physical scanline. This anchor is reachable by pressing the last strategic-map pixel at `(622,156)`.

| Routine | Demo 1.02 | Retail 2.10 |
| --- | --- | --- |
| Build the original ARMIES transparency mask | `1000:73be` | `17f0:0662` |
| Initialize marker and backing picture | `1000:a802` | `1b90:0a1c` |
| Erase marker | `1000:aa90` | `1b90:0caa` |
| Save background and draw marker | `1000:aac2` | `1b90:0cdc` |
| Normal strategic redraw | `1000:5c1c` | `16c7:0150` |
| Present an annotated strategic map | `1000:5cb8` | `16c7:01ec` |

## Visibility

Normal strategic redraw and the shared annotated-map presenter erase the old marker before copying the map and draw it again after the copy. Ordinary city production review, city vector destination selection, vector arrival and the hero offer use the shared presenter.

The normal strategic redraw accepts a city-overlay flag and a force flag. With city marks enabled, a second unforced redraw returns zero without touching the screen. A forced redraw rebuilds the city layer. A bare-map redraw always copies the map, omits city marks and clears the cached city-layer flag. The shared annotated-map presenter itself leaves the cache flag intact. The original human-turn controller forces the city layer during side setup. Closing the ordinary city orders panel requests an unforced city redraw, while repeating production and cancelling a route request a bare map. The city overlay draws the neutral marker only on tile type 12 at the neutral city's origin.

| View while displayed | Focus marker |
| --- | --- |
| Cities, Gold and Winning | Visible |
| Hatreds | Retained from the board |
| Army Info, Find Heroes, Armies totals and Production totals | Hidden until report dismissal |
| Special Locations, retail only | Hidden until report dismissal |
| Dedicated Production review and Heroes settings roster, retail only | Hidden by their direct strategic map copies |

## Center callers

The strategic pointer dispatcher centers directly on its translated map coordinates. Tactical redraw feeds the saved `view.x` and `view.y` back into the same centering routine before drawing terrain and armies. During a computer attack, demo `1000:e79b` and retail `2289:119e` center on the destination and set the combat-focus flag if the attack is observed or the defender has human control value 1. This happens before the first timed attack caption and before combat resolution. Unobserved attacks against computer defenders skip centering and the two timed captions.

| Center caller | Demo call site | Retail call site |
| --- | --- | --- |
| Strategic pointer dispatch | `1000:4010` | `1312:1e9e` |
| Normal tactical redraw | `1000:8f34` | `1a12:0222` |
| Observed computer attack | `1000:e832` | `2289:121e` |

The [focus marker replay](../src/modern/warlords1/tests/compare_strategic_focus_marker.py) uses original local game images, exercises the original mask builder and draw/erase routines and compares all four complete frame planes against the compiled marker. It records visibility at the wait call of seven demo and eight retail reports and checks that the marker returns after each report. Hatreds and the two separate retail windows were traced from their drawing calls.

The [tactical replay](../src/modern/warlords1/tests/compare_tactical_display_helpers.py) checks the center coordinates, combat-focus flag and call order for observed attacks, human defenders and unobserved computer defenders.
