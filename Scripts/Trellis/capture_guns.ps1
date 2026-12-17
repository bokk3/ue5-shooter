# Pictures of every gun in the operator's hands (capture_guns.py). Opens the editor for a few minutes and closes it again.
#   .\Scripts\Trellis\capture_guns.ps1 [-Only VK74_Rifle,Apex9_SMG]
param([string[]]$Only = @(), [int]$TimeoutMinutes = 25)
$root = Split-Path (Split-Path $PSScriptRoot)
# A script that just finished can need a moment to close.
for ($i = 0; $i -lt 30 -and (Get-Process UnrealEditor-Cmd -ErrorAction SilentlyContinue); $i++) { Start-Sleep 2 }
if (Get-Process UnrealEditor, UnrealEditor-Cmd, NobleFermi -ErrorAction SilentlyContinue) { throw 'Unreal or the game is open. Close it first.' }
$log = Join-Path $root 'Saved\Logs\capture_guns.log'
if (Test-Path $log) { Remove-Item $log }
$env:NF_GUNS_ONLY = $Only -join ','
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList `
    "`"$root\NobleFermi.uproject`"", '/Engine/Maps/Entry', "-ExecutePythonScript=`"$PSScriptRoot\capture_guns.py`"", '-nosplash', "-abslog=`"$log`""
$deadline = (Get-Date).AddMinutes($TimeoutMinutes)
$done = $false
while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep 3
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern '\[GunShot\] done|Error: Traceback' -Quiet)) { $done = $true; Start-Sleep 5; break }
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Select-String -Path $log -Pattern '\[GunShot\]|LogPython: Error|Fatal error' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
"finished: $done"
