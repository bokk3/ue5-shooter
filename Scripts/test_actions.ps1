# The picture test of the basic actions: runs L_Range with -NFActionTest, waits for its "done" line and makes the sheets.
#   Scripts\test_actions.ps1 [-Label before] [-Only dive+slide] [-Compare before] [-Minutes 10]
# Pictures: Saved\Screenshots\ActionTest\<Label>\; sheets: Saved\Screenshots\ActionTest\sheets\.
param([string]$Label = 'latest', [string]$Only = '', [string]$Compare = '', [int]$Minutes = 10, [string]$Extra = '')
$root = Split-Path $PSScriptRoot
$log = Join-Path $root ("Saved\Logs\actions_{0}_{1:yyyyMMdd_HHmmss}.log" -f $Label, (Get-Date))
$shots = Join-Path $root "Saved\Screenshots\ActionTest\$Label"
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'; $env:UE_SKIP_UBT_SDK_SETUP = '1'
if (Test-Path $shots) {  # no pictures left over from an older run of the same actions
    $names = if ($Only) { $Only -split '\+' | ForEach-Object { "${_}_*.png" } } else { @('*.png') }
    foreach ($n in $names) { Get-ChildItem $shots -Filter $n | Remove-Item }
}

# A fixed step: the same moments on a slow PC, and time for the aim to settle after the side camera had the view.
$argList = @("`"$root\NobleFermi.uproject`"", '/Game/NobleFermi/Maps/L_Range?game=/Script/NobleFermi.FPSMultiplayerGameMode', '-game', '-d3d11', '-windowed',
    '-ResX=960', '-ResY=540', '-nosplash', '-unattended', '-UseFixedTimeStep', '-FPS=30', '-NFActionTest', "-NFActionLabel=$Label", "-abslog=`"$log`"")
if ($Only) { $argList += "-NFActionOnly=$Only" }
if ($Extra) { $argList += $Extra }
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList $argList
$deadline = (Get-Date).AddMinutes($Minutes)
while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep 3
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern '\[ActionTest\] done' -Quiet)) { Start-Sleep 4; break }
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }  # Unreal often hangs on the way out

Select-String -Path $log -Pattern '\[ActionTest\]|Fatal|Assertion|Ensure condition' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
$sheetArgs = @("$root\Scripts\make_action_sheet.py", $Label)
if ($Compare) { $sheetArgs += @('--before', $Compare) }
& python @sheetArgs
"log: $log"
