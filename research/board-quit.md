# Original board quit confirmation

Ctrl+Q sends key `11h` through the original board keyboard decoder at demo `1000:29c6` or retail `1312:0540`. It queues action 4 in the deferred board command word at `BC12h`. The Quit menu entry uses the same key value in the menu action rows at demo `DS:1600` and retail `DS:1ea0`.

| Edition | Deferred dispatch and dialog | Exit path |
|---|---|---|
| Demo 1.02 | `1fb6:5d2e → 1000:413e(4) → 1000:7a72` | `1000:358a → 1000:441e(1) → 1000:2360` |
| Retail 2.10 | `2c5c:000c → 1312:20d8(4) → 1888:038a` | `1312:11e0 → 1312:23b8(1) → 1260:033c` |

Both editions open a 264×72 client at board position (56,49). Exit is control 17 at (76,97) and Cancel is control 18 at (256,97). These are the controls' upper-left positions. The button painter measures their widths from the labels.

Exit starts focused with keyboard control. Tab moves focus to Cancel. Enter activates the focused control when the pointer is inside it. Escape, Y and N leave the confirmation open. Cancel returns to the board and restores the previously focused control. Exit dismisses the dialog first and then asks the game to terminate its DOS process.

The [original quit replay](../src/modern/warlords1/tests/compare_board_quit.py) loads a real save, dispatches Ctrl+Q through the board command queue, checks the dialog and controls, and drives Cancel and Exit through the original keyboard path. It substitutes graphics operations and records the game exit request at the termination routine. Cancel preserved every byte in the early and later demo saves (40,544 and 40,592) and retail saves (40,922 and 40,970).

The Windows and DOS boards open this confirmation on Ctrl+Q. The shared board input handlers select Exit or Cancel, and the normal frontend loop observes the game exit request. The [playable board replay](../src/modern/warlords1/tests/replay_board_quit.py) checks both editions with mouse input on Windows and keyboard input on DOS. It compares the saved campaign after Cancel and verifies that Exit closes the process without writing a campaign copy.
