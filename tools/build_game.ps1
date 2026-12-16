param(
    [switch]$BuildOnly,
    [switch]$ChooseAssets,
    [string]$GameFolder,
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$GameArgs
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build\native'
$exeDir = Join-Path $build 'src\modern\warlords1\Release'
$exe = Join-Path $exeDir 'play-warlords.exe'
$iniPath = Join-Path $exeDir 'warlords.ini'

function Refresh-ProcessPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = (@($machine, $user) | Where-Object { $_ }) -join ';'
}

function Install-WingetPackage($id, $label, $extraArgs = @()) {
    $winget = Get-Command winget.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $winget) {
        throw "$label is missing and winget is not available. Install $label manually and re-run play game.bat."
    }
    Write-Host "Installing missing dependency: $label ($id)..." -ForegroundColor Cyan
    & $winget.Source install --id $id -e --accept-package-agreements --accept-source-agreements @extraArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to install $label via winget (exit code $LASTEXITCODE)."
    }
    Refresh-ProcessPath
}

function Ensure-VsCppAndCmake {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vsPath = $null
    if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
        $vsPath = & $vswhere -latest -products '*' -version '[17.0,)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
    }
    if (-not $vsPath) {
        Install-WingetPackage 'Microsoft.VisualStudio.2022.BuildTools' 'Visual Studio 2022 C++ Build Tools' @(
            '--override', '--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended'
        )
        if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
            $vsPath = & $vswhere -latest -products '*' -version '[17.0,)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
        }
        if (-not $vsPath) {
            throw 'Visual Studio C++ Build Tools installation did not finish. Re-run play game.bat after installation completes.'
        }
    }
    $vsCmake = Join-Path $vsPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    $cmd = Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    if (Test-Path -LiteralPath $vsCmake -PathType Leaf) { return $vsCmake }
    Install-WingetPackage 'Kitware.CMake' 'CMake'
    $cmd = Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    $defaultCmake = Join-Path $env:ProgramFiles 'CMake\bin\cmake.exe'
    if (Test-Path -LiteralPath $defaultCmake -PathType Leaf) { return $defaultCmake }
    throw 'Cannot find cmake.exe after installation. Restart your terminal and re-run play game.bat.'
}

function Test-DosExecutable($path) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return $false }
    $fs = [System.IO.File]::OpenRead($path)
    try {
        $hdr = New-Object byte[] 64
        $n = $fs.Read($hdr, 0, 64)
        if ($n -lt 2 -or $hdr[0] -ne 0x4D -or $hdr[1] -ne 0x5A) { return $false }
        if ($n -ge 64) {
            $peOff = [BitConverter]::ToUInt32($hdr, 60)
            if ($peOff -ge 64 -and ($peOff + 4) -le $fs.Length) {
                $null = $fs.Seek($peOff, [System.IO.SeekOrigin]::Begin)
                $sig = New-Object byte[] 4
                if ($fs.Read($sig, 0, 4) -eq 4 -and $sig[0] -eq 0x50 -and $sig[1] -eq 0x45 -and $sig[2] -eq 0 -and $sig[3] -eq 0) {
                    return $false
                }
            }
        }
        return $true
    } finally {
        $fs.Dispose()
    }
}

function Test-WarlordsFolder($folder) {
    if (-not $folder -or -not (Test-Path -LiteralPath $folder -PathType Container)) { return $false }
    $resolved = (Resolve-Path -LiteralPath $folder).Path.TrimEnd('\')
    $buildResolved = if (Test-Path -LiteralPath $build) { (Resolve-Path -LiteralPath $build).Path.TrimEnd('\') } else { $build.TrimEnd('\') }
    if ($resolved.StartsWith($buildResolved, [StringComparison]::OrdinalIgnoreCase)) { return $false }
    return (Test-DosExecutable (Join-Path $resolved 'WARLORDS.EXE')) -or
           (Test-DosExecutable (Join-Path $resolved 'WARDEMO.EXE'))
}

function Read-SavedGameFolder {
    if (-not (Test-Path -LiteralPath $iniPath -PathType Leaf)) { return $null }
    foreach ($line in Get-Content -LiteralPath $iniPath -ErrorAction SilentlyContinue) {
        if ($line -match '^\s*GameFolder\s*=\s*(.+?)\s*$') {
            $val = $Matches[1].Trim()
            if (Test-WarlordsFolder $val) { return (Resolve-Path -LiteralPath $val).Path }
        }
    }
    return $null
}

function Save-GameFolder($folder) {
    $resolved = (Resolve-Path -LiteralPath $folder).Path
    "[Warlords]`r`nGameFolder=$resolved`r`n" | Set-Content -LiteralPath $iniPath -Encoding ASCII
}

function Select-FolderDialog {
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = 'Select your original Warlords folder (Steam, GOG, or DOS folder containing WARLORDS.EXE or WARDEMO.EXE)'
    $dlg.ShowNewFolderButton = $false
    if ($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
        return $dlg.SelectedPath
    }
    return $null
}

function Find-InstalledWarlords {
    $candidates = New-Object System.Collections.Generic.List[string]
    # Check Steam libraries (default + any libraryfolders.vdf paths)
    foreach ($steamRoot in @(
        "${env:ProgramFiles(x86)}\Steam",
        "$env:ProgramFiles\Steam"
    )) {
        if (-not $steamRoot) { continue }
        $candidates.Add((Join-Path $steamRoot 'steamapps\common\Warlords'))
        $vdf = Join-Path $steamRoot 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf -PathType Leaf) {
            foreach ($line in Get-Content -LiteralPath $vdf -ErrorAction SilentlyContinue) {
                if ($line -match '"path"\s+"([^"]+)"') {
                    $lib = $Matches[1] -replace '\\\\', '\'
                    $candidates.Add((Join-Path $lib 'steamapps\common\Warlords'))
                }
            }
        }
    }
    # Check usual GOG Games locations
    foreach ($gog in @(
        'C:\Games\GOG Galaxy\Games\Warlords',
        'C:\GOG Games\Warlords',
        "${env:ProgramFiles(x86)}\GOG Galaxy\Games\Warlords",
        'D:\Games\GOG Galaxy\Games\Warlords',
        'D:\GOG Games\Warlords'
    )) {
        if ($gog) { $candidates.Add($gog) }
    }
    foreach ($cand in $candidates) {
        if (Test-WarlordsFolder $cand) {
            return (Resolve-Path -LiteralPath $cand).Path
        }
    }
    return $null
}

function Resolve-OriginalGameFolder {
    if ($GameFolder) {
        $clean = $GameFolder.Trim().Trim('"', "'")
        if (-not (Test-WarlordsFolder $clean)) {
            throw "Invalid Warlords folder '$clean': must be separate from build\ and contain DOS WARLORDS.EXE or WARDEMO.EXE."
        }
        return (Resolve-Path -LiteralPath $clean).Path
    }
    if (-not $ChooseAssets) {
        $saved = Read-SavedGameFolder
        if ($saved) { return $saved }
        $detected = Find-InstalledWarlords
        if ($detected) {
            Write-Host "Found original Warlords files at: $detected"
            return $detected
        }
    }
    Write-Host ''
    Write-Host 'Could not auto-detect Warlords in Steam or GOG Games.'
    Write-Host '(Original files are read read-only; saves and settings stay in build\native.)'
    while ($true) {
        $reply = Read-Host 'Paste your Warlords folder (Steam/GOG/DOS), or press Enter to browse'
        if ([string]::IsNullOrWhiteSpace($reply)) { $reply = 'browse' }
        $trimmed = $reply.Trim().Trim('"', "'")
        if ($trimmed -ieq 'browse') {
            $picked = Select-FolderDialog
            if (-not $picked) { return $null }
            $trimmed = $picked
        }
        if (Test-WarlordsFolder $trimmed) {
            return (Resolve-Path -LiteralPath $trimmed).Path
        }
        Write-Host "Missing DOS WARLORDS.EXE or WARDEMO.EXE in '$trimmed' (or folder is inside build\). Try again." -ForegroundColor Yellow
    }
}

Push-Location -LiteralPath $root
try {
    $cmake = Ensure-VsCppAndCmake

    $cache = Join-Path $build 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cache -PathType Leaf)) {
        Write-Host 'Configuring Warlords I (modern C99 build)...'
        & $cmake -S $root -B $build
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    Write-Host 'Building Warlords I Release (play-warlords.exe)...'
    & $cmake --build $build --config Release --target warlords
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    # Remove any stale pre-rename Windows warlords.exe left beside play-warlords.exe.
    $staleExe = Join-Path $exeDir 'warlords.exe'
    if (Test-Path -LiteralPath $staleExe -PathType Leaf) {
        Remove-Item -LiteralPath $staleExe -Force
    }

    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
        throw "Expected executable not found at $exe"
    }
    Write-Host "Built $exe"

    if ($BuildOnly -or $env:W1_BUILD_ONLY) {
        exit 0
    }

    $assets = Resolve-OriginalGameFolder
    if (-not $assets) {
        Write-Host 'Launch cancelled (no Warlords game folder selected).'
        exit 0
    }
    Save-GameFolder $assets

    # Start from the build output folder so SCENARIO.DAT, warlords.ini, warlords.log
    # and saves stay inside build\native\... and never touch original game files.
    if ($GameArgs -and $GameArgs.Count -gt 0) {
        Start-Process -FilePath $exe -WorkingDirectory $exeDir -ArgumentList $GameArgs
    } else {
        Start-Process -FilePath $exe -WorkingDirectory $exeDir
    }
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    if (-not $env:W1_NO_PAUSE) {
        Read-Host 'Press Enter to close'
    }
    exit 1
} finally {
    Pop-Location
}
