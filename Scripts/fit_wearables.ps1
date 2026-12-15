# Puts gear on the operator on L_Range and captures it from 10 angles (body and head, front/side/back) to
# Saved/Screenshots/WearFit, then closes the game. Try placements live with -Wear before copying them into
# Scripts/create_wearables.py.
#
#   powershell -File Scripts\fit_wearables.ps1 -Set Helmet_HighCut_Tan,Headset,PlateCarrier
#   powershell -File Scripts\fit_wearables.ps1 -Set Headset -Wear "Headset:2,0,11,0,0,0"
param(
    [Parameter(Mandatory = $true)][string]$Set,
    [string]$Wear = "",
    [string]$Out = "",
    [string]$Extra = "",   # more game arguments, for example -NFMilitia
    [int]$TimeoutMinutes = 20
)

$root = Split-Path -Parent $PSScriptRoot
$uproject = Join-Path $root "NobleFermi.uproject"
$editor = "D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
# One log per run: a killed run can leave the previous log locked, and its "done" line would end the next run.
$log = Join-Path $root ("Saved\Logs\wearfit_" + (Get-Date -Format "yyyyMMdd_HHmmss") + ".log")
$shots = Join-Path $root "Saved\Screenshots\WearFit"
Remove-Item $log -ErrorAction SilentlyContinue
Remove-Item (Join-Path $shots "*.png") -ErrorAction SilentlyContinue

$wearArg = if ($Wear) { "`"-NFWear=$Wear`"" } else { "" }
$argLine = "`"$uproject`" /Game/NobleFermi/Maps/L_Range?Theater=Range?Bots=0 -game -windowed -ResX=960 -ResY=540 -NoTachyon -nosound " +
        "-NFWearSet=$Set $wearArg $Extra -NFWearShots=10 -abslog=`"$log`""
$proc = Start-Process -PassThru $editor -ArgumentList $argLine
$t0 = Get-Date
while (-not $proc.HasExited -and ((Get-Date) - $t0).TotalMinutes -lt $TimeoutMinutes) {
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern "\[WearFit\] done" -Quiet)) { Start-Sleep 2; break }
    Start-Sleep 5
}
if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
if ($Out) {
    $dest = Join-Path $shots $Out
    New-Item -ItemType Directory -Force $dest | Out-Null
    Move-Item (Join-Path $shots "*.png") $dest -Force
}
Write-Output ("finished after {0:N1} min" -f ((Get-Date) - $t0).TotalMinutes)
if (Test-Path $log) {
    Select-String -Path $log -Pattern "\[Wear\]|\[WearFit\]|\[Helmet\]" | ForEach-Object { $_.Line -replace '^\[[^\]]+\]\[[^\]]+\]', '' }
}
