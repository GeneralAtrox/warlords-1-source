# dos_check

This standalone Windows checker compares the owner's DOS images with C from an existing game checkout.
It reads the checkout's research tables and builds under its ignored `.work/dos_check` directory.
The checkout, its specs and its C sources must be trusted. No game files are distributed here.

## Running a check

Use 64-bit Python 3.12 with the pinned packages in [requirements.txt](requirements.txt) and MSVC x64.
From the kit root in PowerShell, run

```powershell
$w1 = 'D:\warlords-1-source'
$w2 = 'D:\warlords-2-source'
& "$w1\.work\checker\venv\Scripts\python.exe" -I dos_check --repo $w1 w1b_ms_srand
& "$w2\.work\checker\venv\Scripts\python.exe" -I dos_check --repo $w2 --edition 1.02 w2c_mapDistance
& "$w2\.work\checker\venv\Scripts\python.exe" -I dos_check --repo $w2 --edition 2.2.4 w2d_terrainInfo
```

Use one edition per process. W1 defaults to retail-2.10 and also accepts demo-1.02.
W2 defaults to Classic 1.02 and accepts the Classic and Deluxe version strings from editions.tsv.
The optional `--research` directory is the collection's Warlords 1 or Warlords 2 folder, containing
`references` and `decompilation`. The optional `--install` directory supplies game data.

The original spec syntax is documented in the [MSC](dos_check/msc/check_function.py)
and [Borland](dos_check/borland/check_function.py) adapters. Unqualified W1 addresses in the existing
table refer to retail. Demo selection resolves the compiled name against the demo index.
Edition-specific global offsets, setup steps and callee addresses must be supplied for that edition.

Pass names or `--all`. Each row defaults to 200 cases and seed 1. Variants named NAME~suffix run
with NAME at the same entry and ABI. The runner reports actual block hits separately from justified
`waive=SSSS:OOOO reason` entries. The gate allows one miss for at least three blocks, or 90% coverage.
Short runs and manual `--library` or `--c-symbol` overrides are ungated. An external DLL needs
`dos_prime_stack` and the applicable compare exports.

## Planted faults and audit records

The checker reads integration.tsv and verifies the direct call before redirecting an adapter to
a mutated live definition. A missing or ambiguous audited target is an error. The C token mutator
selects one site per applicable fault class, compiles all clones in one scratch translation unit
and links the batch against the remaining cached objects. Compilation errors never count as kills.
Each mutant stops at its first difference. Survivors run the full case set. The worker restarts
after native crashes or hangs. The default `--timeout` is 10 seconds per mutant call and
`--budget` is 840 seconds per worker batch. These limits are in wall-clock seconds.

Use `--json` to feed an integration audit. Each line represents an edition, DOS entry, spec group
and callable. Require `verdict == "matches"` and the expected `live_symbol` before using a result.
The audit still determines game reachability and unresolved calls. Code 0 means all checks matched,
1 indicates a difference, 2 an error, and 3 an unmet gate or another non-match. For mixed batches
the highest status wins. The JSON includes missing blocks and each mutation's offset, change and outcome.
An unexplained survivor yields `weak_spec`. A reviewed equivalent can be recorded in the spec notes as
`equivalent=SYMBOL__mut_0 reason` using the exact exported mutant name.

The checker recalculates the key before using `.work/dos_check/verdicts/<sha256>.json`. It covers
the preprocessed target and wrapper, compare sources and headers, checker code, spec group,
environment and fixture definitions, edition inputs, case count, seed, engine versions and timeout.
Use `--refresh` to bypass verdict reuse. Baseline builds compile the toolkit's native stack primer
with `/W4 /WX`. Existing game units use their compare build's warning level. A checker match alone
does not establish strict compilation of game edits or integration into a playable executable.
