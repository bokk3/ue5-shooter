@echo off
title Noble Fermi - Mare Escura
REM Starts the mission straight away: night jungle, through the favela, out by boat at dawn. Launch_Menu.bat has it as well (PLAY: MARE ESCURA).
REM The first start after an update takes a few minutes while Unreal prepares the shaders.
REM Extra arguments are passed on, for example:  Play_Mission.bat -NFMissionZone=4   (start at the square with the radio)
set "UE_EDITOR=D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "DOTNET_ROOT=D:\epuc\UE_5.8\Engine\Binaries\ThirdParty\DotNet\10.0\win-x64"
set "PATH=D:\epuc\UE_5.8\Engine\Binaries\Win64;%~dp0Binaries\Win64;%DOTNET_ROOT%;%PATH%"
REM The game does not need the check of the Android/Linux/... SDKs that the editor does at every start (about 17 seconds).
set "UE_SKIP_UBT_SDK_SETUP=1"
set "WAITER=%~dp0Scripts\wait_for_game.ps1"
REM DirectX 12 with Lumen, ray tracing and virtual shadow maps if the graphics card can do it, DirectX 11 if not.
set "GPU_ARGS=-d3d11"
for /f "usebackq delims=" %%A in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Scripts\gpu_args.ps1"`) do set "GPU_ARGS=%%A"
cd /d "D:\epuc\UE_5.8\Engine\Binaries\Win64"
start "" "%UE_EDITOR%" "%~dp0NobleFermi.uproject" /Game/NobleFermi/Maps/L_Mission_MareEscura?game=/Script/NobleFermi.FPSMissionGameMode -game %GPU_ARGS% -windowed -ResX=1280 -ResY=720 -NoTachyon %*
powershell -NoProfile -ExecutionPolicy Bypass -File "%WAITER%"
