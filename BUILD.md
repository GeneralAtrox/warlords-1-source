# Building Warlords I

From the repository root, use CMake 3.22 or newer and a C99 compiler. The default targets build the gameplay library, the Illuria new-game program and the asset-free tests. Windows and 16-bit DOS also build the graphical board.

```powershell
cmake -S . -B build/native
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
```

## Play

Double-click `build/native/src/modern/warlords1/Release/play-warlords.exe`, or copy it into your Warlords folder first (it is deliberately not called `warlords.exe`, so it cannot replace the original). With no arguments it looks for `WARLORDS.EXE` or `WARDEMO.EXE` beside itself, then in the folder remembered in `warlords.ini`, then in the usual GOG folders, and otherwise asks you to choose the folder. It writes `SCENARIO.DAT`, `warlords.ini`, `warlords.log` and the saved games (`war1.sav`…`war8.sav`) beside itself. The retail edition opens on the original title and setup screens; the demo goes from its title straight into its fixed sides, as the original does.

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
cmake -S . -B build/dos16 -G Ninja --toolchain cmake/dos16.cmake -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build/dos16
ctest --test-dir build/dos16 --output-on-failure
```

For a DOS Debug build use `-DCMAKE_BUILD_TYPE=Debug`. The board has full debug symbols. The core library uses source line numbers and size optimization so gameplay and its artwork fit in conventional memory.

## Recruit a hero and open the board

The first-turn option opens the chosen side's hero offer. Side numbers run from 0 to 7. Use `human` to enter a name or `computer` to use the game's choice. The name at the end of this example is optional. Use a fresh output filename for each run.

```powershell
$bin = 'build/native/src/modern/warlords1/Release'
& "$bin/w1new.exe" build/SCENARIO.DAT "$game/ILLURIA.MAP" 42 build/HERO.SAV --first-turn 0 human Rolf
& "$bin/play-warlords.exe" build/SCENARIO.DAT "$game/PICTS" build/HERO.SAV build/MOVED.SAV
```

For the demo, pass the directory containing `MAIN.LBM`, `STRAT.LBM`, `SCENERY.LBM`, `ARMIES.LBM`, `CURS.LBM` `FONTS.LBM` and `FANT.LBM`. The retail edition uses the corresponding PCK files. Both programs use the same edition's scenario tables. Regenerate the tables with `prepare_scenario.py` to include the army movement costs and cursor data.

To use a menu with the mouse, press and hold at the top edge above the tactical map, drag across a heading, and release over a command. Releasing outside the commands cancels. Use Alt+A, Alt+G, Alt+C, Alt+R, Alt+H or Alt+T to open the About, Game, Commands, Reports, Hero or End Turn menu. Retail adds Settings on Alt+V. Left and Right change headings, Up and Down select a command, Enter accepts and Escape closes the menu.

Press C or Home to center on the active side's capital. Press Space or click Cent to return to the selected army. Click a friendly army to select it, then click a destination to move or attack. Attacks show both formations and the losses in battle order. Alt-click selects the stack. Press minus or underscore to clear the selection. On the tactical map, use the secondary button in the demo or press both mouse buttons together in retail to deselect an army while pointing at a pick or march tile. Q opens Disband for the selected army or stack. Confirming removes ordinary troops and keeps any heroes. Shift-click a tactical tile to inspect its city, special site or terrain. Clicking the strategic map centers the view. With the keyboard, use Enter to select at the current focus or Shift+Enter to select the stack. The arrows and numeric keypad pan until an army is selected, then move it one step.

Select an army and press **B** to build a tower on a plain or improve an owned city's defences. The panel quotes the cost. Retail also supports **R** to raze the city or tower under the selected army. Press **Y** to confirm or **N** to cancel.

Select a hero or a stack containing one. **I** lists the hero's items, **G** lists items on the ground, and **D** lists items you can drop. Click an item or use **[** and **]** followed by **Enter**. You can switch between lists while the panel is open. **X** or **Escape** closes it.

In retail, press **L** to review production across your cities. **F5â€“F8** select one of the displayed units. **Prod** orders it locally. **Loc** lets you choose a destination on the overview map or with the arrows and star. **Next** and **Prev** browse cities, and the route buttons open linked cities. **Stop** cancels the current order. Use **Tab**, **Shift+Tab**, or the arrow keys to move between buttons, then **Enter** to activate the focused button. Disabled buttons can receive focus. The rebuilt board also accepts **P**, **L**, **S**, **[**, **]**, and **Enter** for these controls.

Press **U** or click **City orders** or the sword-and-shield command-bar button to choose one of your cities on the map. Opening City orders deselects the current army. Click the overview to center the tactical map, then click the city on the tactical map to select it. You can also use **[** and **]** to cycle through your cities and **Enter** to confirm. Move the tactical focus with the numeric keypad or page with **Home**, **End**, **Page Up**, and **Page Down**. Press **F9** or numeric **+** to open the focused city or confirm a vector destination. An invalid tactical click cancels the initial city pick. An invalid keyboard selection leaves the pick active. Click a unit in the list or press its number. Use **Tab** or **Right** to focus the next City Orders action and **Shift+Tab** or **Left** to focus the previous one. Press **Enter** to activate the focused action. **B** starts production locally. **V** lets you choose another friendly city to receive the unit. Press **F5–F8** during destination selection to return to the roster and select a unit. Build and Stop remain available while choosing a destination. **S** stops the current order. **X** or **Escape** closes the menu. The panel shows the price and build time for each available unit. Regenerate the local scenario tables to enable the city controls and use your edition's unit and message text.

Select an army and press **S** or click **Search**. A ground search shows any loose items and costs up to four movement points. Searching at a temple blesses the selected army or group. Each army can receive one blessing from each of the four temples. A hero can search a ruin for an artifact, gold or allies. A guardian can kill the hero. At an altar or a throne, click the action or press **Y** to accept, or **N** to leave. A hero can visit the Golden Library or Great Library for a saying, an artifact clue or information about a guardian. Press **Enter** or click **Close** after reading the clue. Reimport the scenario tables to use the original library text. At the Seer or the Oracle, choose to ask about an artifact or a site. You can leave after the initial gift. Only receiving an answer costs movement.

Click **End turn** or press **Alt+E** to hand control to the next side. The panel shows the turn, side and treasury. Press **Y** or **N** to answer a paid hero offer or a surrender offer. Type a hero name and press **Enter**, or press **Enter** alone to accept the suggested name. When a city produces a unit, press **Y** to repeat the order, **N** to stop and cancel its vector, or **A** to repeat the remaining orders you can afford. Press **Enter** to dismiss a production warning. Regenerate older scenario tables with the importer above to enable these choices. The panel buttons accept the same choices. All-human games advance across rounds. With current scenario tables a computer side can recruit, move, organize its garrisons, order reinforcements and return the board to a human. Illuria handoffs have been verified at all four difficulties in both retail and demo. For retail, reimport the scenario tables to enable the first-turn orders for heroes and special armies. In both editions the computer can choose an enemy across a contested border, assemble an army, and launch an attack.

Press **W** or click **Winning** to see all eight sides on the original score chart. Click or press a key to return to the map. Each end-of-war message appears in the panel and waits for input. After victory you can inspect Illuria. After defeat the demo transfers control to the player. Retail continues the computer turns automatically. Press **Escape** to interrupt after the current computer finishes. Press **Escape** again to take control, or click to keep watching. Regenerate the scenario tables and provide the local FANT picture for the original messages and proportional title lettering.

Press **?** or **/** for About. Regenerate the scenario tables from your local executable to use its eleven credit lines and edition text with the original FANT lettering. Select **Cancel** or press **Enter** to return to the board.

Escape exits. Supply an unused output filename to save the current human turn on exit, or omit it to play without saving. Finish any pending decision before saving. To resume, use the new file as input. The DOS program takes the same arguments using DOS paths. For a reproducible session append `--seed 71`. The default uses the clock when opening the board, as the original game does.

## Comparing with the original games

The asset-free tests run without an installation of the game. The per-module documentation describes the additional comparisons that execute original instructions from a local research copy. The [edition inventory](research/editions.tsv) identifies the inputs by SHA-256.
