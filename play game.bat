@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BUILD_DIR=%ROOT%\build\native"
set "EXE_DIR=%BUILD_DIR%\src\modern\warlords1\Release"
set "EXE=%EXE_DIR%\play-warlords.exe"

rem Locate cmake on PATH or inside a local Visual Studio installation.
set "CMAKE_EXE="
for /f "delims=" %%I in ('where cmake 2^>nul') do (
    if not defined CMAKE_EXE set "CMAKE_EXE=%%I"
)
if not defined CMAKE_EXE (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "%VSWHERE%" (
        for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -property installationPath`) do (
            if exist "%%V\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
                set "CMAKE_EXE=%%V\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            )
        )
    )
)
if not defined CMAKE_EXE (
    echo Error: CMake was not found. Install Visual Studio C++ tools or CMake 3.22+ and try again.
    if not defined W1_NO_PAUSE pause
    exit /b 1
)

rem Configure once (or reconfigure if the CMake cache is missing).
if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo Configuring Warlords I ^(modern C99 build^)...
    "%CMAKE_EXE%" -S "%ROOT%" -B "%BUILD_DIR%"
    if errorlevel 1 (
        echo Error: CMake configuration failed. Make sure Visual Studio C++ desktop tools are installed.
        if not defined W1_NO_PAUSE pause
        exit /b 1
    )
)

rem Build only the playable modern target (fast incremental build if already built).
echo Building play-warlords.exe...
"%CMAKE_EXE%" --build "%BUILD_DIR%" --config Release --target warlords
if errorlevel 1 (
    echo Error: Build failed.
    if not defined W1_NO_PAUSE pause
    exit /b 1
)

if not exist "%EXE%" (
    echo Error: Expected executable not found at "%EXE%".
    if not defined W1_NO_PAUSE pause
    exit /b 1
)

if defined W1_BUILD_ONLY (
    echo Build succeeded: "%EXE%"
    exit /b 0
)

rem Launch from the build output folder so saves, warlords.ini and SCENARIO.DAT stay
rem inside build\native\... and never touch the user's original Warlords game folder.
start "" /D "%EXE_DIR%" "%EXE%" %*
exit /b 0
