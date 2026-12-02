# Building Warlords I

From the repository root, use CMake 3.22 or newer and a C99 compiler. The default targets build the gameplay library, the Illuria new-game program and the asset-free tests. Windows and 16-bit DOS also build the graphical board.

```powershell
cmake -S . -B build/native
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
```

## Generate an Illuria save

Use your own DOS retail 2.10 installation or unpacked 1.02 demo distribution. The original executable contains the starting cities, production rules, ruins and items. The map is a separate file. Python 3 and Deark extract the tables from the packed executable. [Deark](https://entropymine.com/deark/)

```powershell
$game = 'C:/Games/GOG Galaxy/Games/Warlords'
python tools/prepare_scenario.py "$game/WARLORDS.EXE" build/SCENARIO.DAT --deark C:/Tools/deark.exe
build/native/src/modern/warlords1/Release/w1new.exe build/SCENARIO.DAT "$game/ILLURIA.MAP" 1990 build/WAR1.SAV
```

For the demo, use its `WARDEMO.EXE` and `ILLURIA.MAP`. With an unpacked research executable, omit `--deark`. The seed is a decimal number from 0 to 65535. Choose a new output filename. The save captures the start of turn one after generating the world, before the first side begins its turn. The retail command uses the original all-human default and the demo uses its fixed human side. The same arguments work with the 16-bit DOS executable using DOS paths.

## 16-bit DOS

Use Open Watcom v2, CMake and Ninja for DOS builds. To run the resulting tests, Python 3 and DOSBox are also required on the host. Set the two installation paths to the locations on your machine. [Open Watcom release used for verification](https://github.com/open-watcom/open-watcom-v2/releases/tag/2026-11-01-Build)

```powershell
$env:WATCOM = 'C:/WATCOM'
$env:PATH = "$env:WATCOM/binnt64;$env:PATH"
$env:DOSBOX = 'C:/DOSBox/DOSBox.exe'
cmake -S . -B build/dos16 -G Ninja --toolchain cmake/dos16.cmake
cmake --build build/dos16
ctest --test-dir build/dos16 --output-on-failure
```

## Recruit a hero and open the board

The first-turn option opens the chosen side's hero offer. Side numbers run from 0 to 7. Use `human` to enter a name or `computer` to use the game's choice. The name at the end of this example is optional. Use a fresh output filename for each run.

```powershell
$bin = 'build/native/src/modern/warlords1/Release'
& "$bin/w1new.exe" build/SCENARIO.DAT "$game/ILLURIA.MAP" 42 build/HERO.SAV --first-turn 0 human Rolf
& "$bin/warlords.exe" build/SCENARIO.DAT "$game/PICTS" build/HERO.SAV
```

For the demo, pass the directory containing `MAIN.LBM`, `STRAT.LBM`, `SCENERY.LBM` and `ARMIES.LBM`. Both programs use the same edition's scenario tables. Regenerate older table files to include the hero names and VGA colors.

The board opens local saves, including first-turn saves from the example. Arrow keys pan, Home centers on the active side's capital, and Escape exits. On Windows, clicking the strategic map also centers the view. The current graphical entry supports map navigation. Army orders and ending a turn are still under reconstruction. The DOS program takes the same arguments using DOS paths.

## Comparing with the original games

The asset-free tests run without an installation of the game. The per-module documentation describes the additional comparisons that execute original instructions from a local research copy. The [edition inventory](research/editions.tsv) identifies the inputs by SHA-256.
