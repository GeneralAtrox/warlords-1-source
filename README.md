# Warlords I source reconstruction

Warlords I source reconstruction and DOS research. 442 of 1,666 indexed functions (27%) decompiled to C; 63% have readable names. Retail 2.10 and demo 1.02.

Retail 2.10 and the 1.02 demo. On Windows, double-click `play-warlords.exe`: it finds your own copy of the game (beside it, in the usual GOG folder, or a folder you choose), reads its tables straight from the original program, and opens with the original title and the eight-side setup screen. Choose Human, Knight, Baron, Lord or Warlord for each side with F1–F8 or the mouse, then Start or Load. On Windows and 16-bit DOS you can then move and fight on the board, recruit and equip heroes, manage city production, save and pass control to the next human player. All-human games advance across rounds. Mixed games can pass through a complete computer turn and return to a human in the verified Illuria positions. Other computer strategies are still under reconstruction. Sound is limited to the alert tone.

In city production, choose a roster entry twice to see its description. F5 through F8 select the first four entries. The description shows the city's movement and strength for that unit, and the retail edition displays its original portrait when the WLC picture is available. Press Enter or select OK to return to the same production selection.

- [Build and run the tests](BUILD.md)
- [Warlords I source](src/modern/warlords1/README.md) · [Function naming evidence](src/modern/warlords1/name-map.tsv)
- [Original executables, functions and call maps](research/README.md)
- [Reconstruction checklist and remaining work](research/reconstruction-checklist.md)
- [Verified optimizations](research/optimizations.md)

[Warlords II](https://github.com/GeneralAtrox/warlords-2-source) · [Warlords III](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source)
