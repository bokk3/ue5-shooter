# Runs the mission in -game mode with a test flag, waits for its "done" line and prints the tagged log lines.
#   Scripts\Mission\test_mission.ps1 -Mode Tour|Play [-Zone 3] [-Minutes 15] [-Map L_Mission_SetPieces]
param([ValidateSet('Tour','Play')][string]$Mode = 'Tour', [int]$Zone = 0, [int]$Minutes = 20, [string]$Extra = '', [string]$Map = 'L_Mission_MareEscura')
$root = Split-Path (Split-Path $PSScriptRoot)
$log = Join-Path $root ("Saved\Logs\mission_{0}_{1:yyyyMMdd_HHmmss}.log" -f $Mode, (Get-Date))
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'; $env:UE_SKIP_UBT_SDK_SETUP = '1'
$argList = @("`"$root\NobleFermi.uproject`"", "/Game/NobleFermi/Maps/${Map}?game=/Script/NobleFermi.FPSMissionGameMode", '-game', '-d3d11', '-windowed',
    '-ResX=960', '-ResY=540', '-nosplash', '-unattended', "-NFMission$Mode", "-NFMissionZone=$Zone", "-abslog=`"$log`"")
if ($Extra) { $argList += $Extra }
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList $argList
$deadline = (Get-Date).AddMinutes($Minutes)
while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep 3
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern "\[Mission$Mode\] done" -Quiet)) { Start-Sleep 5; break }
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Select-String -Path $log -Pattern '\[Mission|\[Graphics\]|Failed to compile|Error: .*Material|Fatal|Assertion|\[Outfit\]|error X|Ensure condition' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' } | Select-Object -First 160
"log: $log"
