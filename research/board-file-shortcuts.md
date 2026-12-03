# Original board file shortcuts

Retail 2.10 opens the numbered slot dialog from the human board with Alt+L or Alt+S. The demo 1.02 uses the same keys to display separate unavailable notices and redraw the command panel. The BIOS-style key values are `126h` for Alt+L and `11fh` for Alt+S.

| Edition and key | Original route | Effect |
|---|---|---|
| Retail Alt+L | `1312:0933 → 1312:06ec → 1888:11a8(0)` | Activates load mode and enables only occupied, compatible slots. |
| Retail Alt+S | `1312:098b → 1312:0704 → 1888:11a8(1)` | Activates save mode, enables all slots, and opens the label editor when a row is selected. |
| Demo Alt+L | `1000:2b64 → 1000:4086(96eh) → 1fb6:6c00` | Displays the load-unavailable notice and redraws the normal panel. |
| Demo Alt+S | `1000:2b78 → 1000:4086(98ch) → 1fb6:6c00` | Displays the save-unavailable notice and redraws the normal panel. |

The retail key decoder at `1312:0540` installs the descriptor from `155c:0222` before opening the dialog. The slot row command IDs `24h–2bh` call the original row handler at `1000:03bc` through `1312:17ed`. Load and Save stay disabled until a row is selected. Escape leaves the dialog open. Cancel (`20h`) returns to the existing campaign without changing it.

Load (`22h`) calls `109f:004a` from `1312:1795`, clears the selected army and its marker, closes the dialog, restores the command panel in mode 999 and redraws the tactical and strategic views. Save (`21h`) calls `109f:0108` from `1312:1761` and closes the dialog with the prior board panel mode restored. All three exits call the board disk check with argument 2.

The [original file shortcut replay](../src/modern/warlords1/tests/compare_board_file_shortcuts.py) enters through the original keyboard decoder and exercises the retail slot scanner, row selection, button dispatcher and DOS save reader/writer. It substitutes the screen drawing, the label editor response and disk prompt boundary. The turn-one and later Illuria saves round-tripped as 40,922 and 40,970 bytes respectively. The Save command produced the same campaign payload with the requested new label. The demo replay checks both notice arguments and the return to the normal command panel.

The [playable board replay](../src/modern/warlords1/tests/replay_campaign_files.py) starts in a different campaign on Windows and DOS, ignores an incompatible slot, and loads the selected position. It names a new slot through Alt+S and compares the slot file and final campaign with the original writer's output. A truncated-slot case verifies that the running campaign survives a failed load.
