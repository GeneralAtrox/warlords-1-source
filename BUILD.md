# Building Warlords I

From the repository root, use CMake 3.22 or newer and a C99 compiler. The default targets build the gameplay library, the Illuria new-game program and the asset-free tests.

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

## Comparing with the original games

The asset-free tests run without an installation of the game. The per-module documentation describes the additional comparisons that execute original instructions from a local research copy. The [edition inventory](research/editions.tsv) identifies the inputs by SHA-256.
