# Demo truce reads for item orders 204–213

The demo strategy dispatcher calls the truce routine at `1fb6:2761 → 1fb6:4ca4`. Its two army loops compare the relevant opponent's faction with the byte at `DS:(0x3aa9 + order * 100)`. The compare instructions are at `1fb6:50bc` and `1fb6:515d`. Item orders reach the same read as city orders. When the byte matches, the original clears a hero's order or withdraws a regular army.

| Item order | DGROUP address | Normal EGA | Packed display 4 or 8 | Provenance |
|---:|---:|---:|---:|---|
| 204 | `8a59` | 255 | 255 | Initialized MZ byte at file offset `49b49` |
| 205 | `8abd` | 0 | 0 | Zeroed gap after the 16-byte save label |
| 206 | `8b21` | 0 | 0 | Packed font expansion table |
| 207 | `8b85` | 0 | 0 | Packed font expansion table |
| 208 | `8be9` | 0 | 0 | Packed font expansion table |
| 209 | `8c4d` | 0 | 0 | Packed font expansion table |
| 210 | `8cb1` | 0 | 0 | Packed font expansion table |
| 211 | `8d15` | 0 | 65 | Packed font expansion table |
| 212 | `8d79` | 0 | 69 | Packed font expansion table |
| 213 | `8ddd` | 0 | 81 | Packed font expansion table |

The CRT clear at `2fac:51b4` starts at `8a5c` and ends at `c3af`. The save scanner reads the label into `8aac–8abb`, and the editable slot label uses that same buffer. The save dialog mode word starts at `8ac0`. The executable padding byte at `8a59` and the gap byte at `8abd` retained their startup values through display setup, a scan of an occupied slot, board loads and the tested truces.

Startup at `1000:20c6` selects display 1 for the default, `-e` and `-v`. The display switch at `2fac:1771` reaches `2fac:17dc → 1000:05aa` only for modes 4 and 8. That call replaces the entire 2 KiB table at `8ac2–92c1`. The packed glyph drawer at `1000:0636` reads one of its four 512-byte color blocks. EGA setup leaves the table as it found it. On normal startup the CRT's zeroes persist, and on an explicit packed-to-EGA switch the packed values persist.

The [original demo truce replay](../src/modern/warlords1/tests/compare_demo_truce_aliases.py) first checks startup, the slot scanner, both packed display setups and a return to EGA. It then loads each supplied Illuria save through the original save reader, seeds both sides' hero orders and diplomacy, and executes the strategy dispatcher through its truce call. Three saved positions were checked across five truces each, including either side as faction zero and a truce between nonzero factions. The replay checked 300 individual order outcomes and the aliased bytes before and after the truce.
