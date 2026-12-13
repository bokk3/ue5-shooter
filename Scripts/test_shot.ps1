# Frame-by-frame pictures of a shot on the polished range (UFPSShotEffects::TickShotTest) -> Saved\Screenshots\ShotTest
#   Scripts\test_shot.ps1 [-Map L_Range_Polish] [-Minutes 9] [-Grenades] [-Extra "..."]     -Grenades: a frag and a flashbang instead (G_*.png)
param([string]$Map = 'L_Range_Polish', [double]$Minutes = 9, [string]$Extra = '', [switch]$Grenades)
$root = Split-Path $PSScriptRoot
$log = Join-Path $root ("Saved\Logs\shottest_{0:yyyyMMdd_HHmmss}.log" -f (Get-Date))
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'; $env:UE_SKIP_UBT_SDK_SETUP = '1'
# -benchmark -fps=60: every frame is 1/60 s of game time, however long it takes to draw
$argList = "`"$root\NobleFermi.uproject`" /Game/NobleFermi/Maps/${Map}?Theater=Range?Bots=0 -game -d3d11 -windowed -ResX=960 -ResY=540 -nosplash -NoTachyon -unattended -benchmark -fps=60 $(if ($Grenades) { '-NFGrenadeTest' } else { '-NFShotTest' }) $Extra -abslog=`"$log`""
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList $argList
$deadline = (Get-Date).AddMinutes($Minutes)
while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep 3
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern '\[ShotTest\] done|Fatal error' -Quiet)) { Start-Sleep 5; break }
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Select-String -Path $log -Pattern '\[ShotTest\]|Failed to compile.*FX|Fatal|Assertion|Ensure condition|M_FX' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
"log: $log"
