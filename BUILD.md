# Building Warlords I

From the repository root, use CMake 3.22 or newer and a C99 compiler. The default targets build the reconstructed libraries and asset-free test programs.

```powershell
cmake -S . -B build/native
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
```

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
