# Warlords I source reconstruction

Warlords I source reconstruction and DOS research. Retail 2.10 is complete (695 of 695 non-runtime functions compiled and verified; 535 of 827 Demo 1.02 functions mapped).

Retail 2.10 and the 1.02 demo. On Windows, run `play game.bat` (or double-click `play-warlords.exe`): it builds the native binary, finds your own copy of the game (Steam, GOG Games, beside the executable, or a folder you choose), reads its tables straight from the original program without modifying it, and opens with the original title and eight-side setup screen. Choose Human, Knight, Baron, Lord or Warlord for each side with F1–F8 or the mouse, then Start or Load. F11 switches the Windows display between the original 4:3 screen, a modern 4:3 screen and a widescreen map. Full computer AI, sampled `.SJH` sound effects mixed with the PC-speaker sequencer, dialog portraits, heroes, city production, and saves are rebuilt and verified against DOS.

In city production, choose a roster entry twice to see its description. F5 through F8 select the first four entries. The description shows the city's movement and strength for that unit, and the retail edition displays its original portrait when the WLC picture is available. Press Enter or select OK to return to the same production selection.

- [Build and run the tests](BUILD.md)
- [Warlords I source](src/modern/warlords1/README.md) · [Function naming evidence](src/modern/warlords1/name-map.tsv)
- [Original executables, functions and call maps](research/README.md)
- [Reconstruction checklist and remaining work](research/reconstruction-checklist.md)
- [Verified optimizations](research/optimizations.md)

[Warlords II](https://github.com/GeneralAtrox/warlords-2-source) · [Warlords III](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source)
