@echo off
title Noble Fermi - AAA Tactical FPS Launcher
echo ==============================================================
echo   NOBLE FERMI // MODERN MILITARY TACTICAL WARFARE
echo   Launching Start Menu...
echo ==============================================================

REM By default this runs the latest build: the editor binary in -game mode, which always has the current code and
REM content. The packaged build and the cinematic launcher only change when you repackage, so they can be weeks old.
REM To run them anyway:  Launch_Menu-Debug.bat -packaged

set "PKG_BIN=%~dp0Packaged\Windows\NobleFermi\Binaries\Win64\NobleFermi.exe"
set "PKG_ROOT=%~dp0Packaged\Windows\NobleFermi.exe"
set "UE_EDITOR=D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "UPROJECT=%~dp0NobleFermi.uproject"

if /i "%~1"=="-packaged" goto packaged

REM The game does not need the check of the Android/Linux/... SDKs that the editor does at every start (about 17 seconds).
set "UE_SKIP_UBT_SDK_SETUP=1"
set "WAITER=%~dp0Scripts\wait_for_game.ps1"
REM DirectX 12 with Lumen, ray tracing and virtual shadow maps if the graphics card can do it, DirectX 11 if not.
set "GPU_ARGS=-d3d11"
for /f "usebackq delims=" %%A in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Scripts\gpu_args.ps1"`) do set "GPU_ARGS=%%A"
REM Set outside the if block: %VAR% inside ( ... ) expands before the block runs.
set "DOTNET_ROOT=D:\epuc\UE_5.8\Engine\Binaries\ThirdParty\DotNet\10.0\win-x64"
set "EDITOR_PATH=D:\epuc\UE_5.8\Engine\Binaries\Win64;%~dp0Binaries\Win64;%DOTNET_ROOT%;%PATH%"

if exist "%UE_EDITOR%" if exist "%UPROJECT%" (
    echo [LAUNCHER] Running the latest build via the Unreal Editor in game mode (Debug Log Enabled)...
    set "PATH=%EDITOR_PATH%"
    cd /d "D:\epuc\UE_5.8\Engine\Binaries\Win64"
    start "" "%UE_EDITOR%" "%UPROJECT%" /Game/Maps/MenuMap?game=/Script/NobleFermi.FPSMenuGameMode -game %GPU_ARGS% -windowed -ResX=1280 -ResY=720 -log %*
    powershell -NoProfile -ExecutionPolicy Bypass -File "%WAITER%"
    exit /b 0
)
echo [LAUNCHER] Unreal Editor not found, falling back to the packaged build.

:packaged
REM Cinematic intro and bootloader (Tachyon splash, loading bar, then the packaged game)
if exist "%~dp0NobleFermiLauncher.exe" (
    echo [LAUNCHER] Launching Noble Fermi cinematic intro and bootloader (Debug Log Enabled)...
    cd /d "%~dp0"
    start "" "NobleFermiLauncher.exe" -log %*
    exit /b 0
)
if exist "%~dp0Packaged\Windows\NobleFermiLauncher.exe" (
    echo [LAUNCHER] Launching Noble Fermi cinematic intro and bootloader (Debug Log Enabled)...
    cd /d "%~dp0Packaged\Windows"
    start "" "NobleFermiLauncher.exe" -log %*
    exit /b 0
)
if exist "%PKG_BIN%" (
    echo [LAUNCHER] Launching Noble Fermi packaged release (Debug Log Enabled)...
    cd /d "%~dp0Packaged\Windows\NobleFermi\Binaries\Win64"
    start "" "NobleFermi.exe" -d3d11 -windowed -ResX=1280 -ResY=720 -log %*
    exit /b 0
)
if exist "%PKG_ROOT%" (
    echo [LAUNCHER] Launching Noble Fermi packaged build (Debug Log Enabled)...
    cd /d "%~dp0Packaged\Windows"
    start "" "NobleFermi.exe" -d3d11 -windowed -ResX=1280 -ResY=720 -log %*
    exit /b 0
)

echo [ERROR] No runnable game binary found!
pause
