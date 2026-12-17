# Warlords I source reconstruction

> **Original game required for assets:** [Buy Warlords I + II on GOG](https://www.gog.com/en/game/warlords_i_ii) · [Buy Warlords I + II on Steam](https://store.steampowered.com/app/2916210/Warlords_I_II/)

Retail 2.10 (695/695) and Demo 1.02 (657/657) are 100% compiled and verified against the [function maps](research/coverage.tsv). All 1,352 of 1,352 non-runtime functions have C implementations, with 0 open across all 1,666 indexed entries. The [Retail audit](research/integration.tsv) and [Demo audit](research/demo-audit.md) report DOS comparison and Windows integration results separately.

Retail 2.10 and the 1.02 demo. On Windows, run `play game.bat` (or double-click `play-warlords.exe`): it builds the native binary, finds your own copy of the game (Steam, GOG Games, beside the executable, or a folder you choose), reads its tables straight from the original program without modifying it, and opens with the original title and eight-side setup screen. Choose Human, Knight, Baron, Lord or Warlord for each side with F1–F8 or the mouse, then Start or Load. F11 switches the Windows display between the original 4:3 screen, a modern 4:3 screen and a widescreen map. Full computer AI, sampled `.SJH` sound effects mixed with the PC-speaker sequencer, dialog portraits, heroes, city production, and saves are rebuilt and verified against DOS.

In city production, choose a roster entry twice to see its description. F5 through F8 select the first four entries. The description shows the city's movement and strength for that unit, and the retail edition displays its original portrait when the WLC picture is available. Press Enter or select OK to return to the same production selection.

## Screenshots

| Main Menu & Setup | Game Start (Illuria) |
| :---: | :---: |
| ![Main Menu & Setup](docs/screenshots/main-menu.png) | ![Game Start](docs/screenshots/start.png) |

| Castle Siege Battle | Hero Blessing & Temple Search |
| :---: | :---: |
| ![Battle](docs/screenshots/battle.png) | ![Ability Use](docs/screenshots/ability.png) |

| Victory (Offer of Peace) |
| :---: |
| ![Victory](docs/screenshots/win.png) |

- [Build and run the tests](BUILD.md)
- [Warlords I source](src/modern/warlords1/README.md) · [Function naming evidence](src/modern/warlords1/name-map.tsv)
- [Original executables, functions and call maps](research/README.md)
- [Reconstruction checklist and remaining work](research/reconstruction-checklist.md)
- [Verified optimizations](research/optimizations.md)

[Warlords II](https://github.com/GeneralAtrox/warlords-2-source) · [Warlords III](https://github.com/GeneralAtrox/warlords-3-darklords-rising-source)
