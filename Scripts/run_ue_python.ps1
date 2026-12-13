# Runs a Python script in a headless editor commandlet and prints its tagged log lines.
#   Scripts\run_ue_python.ps1 -Script Scripts\create_mission_map.py -Tag Mission
param([Parameter(Mandatory)][string]$Script, [Parameter(Mandatory)][string]$Tag, [int]$TimeoutMinutes = 40)
$root = Split-Path $PSScriptRoot
$path = (Resolve-Path $Script).Path
$log = Join-Path $root ("Saved\Logs\py_{0}_{1:yyyyMMdd_HHmmss}.log" -f $Tag, (Get-Date))
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' -PassThru -WindowStyle Hidden -ArgumentList `
    "`"$root\NobleFermi.uproject`"", '-run=pythonscript', "-script=`"$path`"", '-unattended', '-nullrhi', '-nosplash', "-abslog=`"$log`""
$deadline = (Get-Date).AddMinutes($TimeoutMinutes)
$done = $false
while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep 3
    # The engine hangs on exit, so stop it once the script reports that it finished.
    if ((Test-Path $log) -and (Select-String -Path $log -Pattern "\[$Tag\] done|LogPython: Error: Traceback|LogExit: Editor shut down" -Quiet)) { $done = $true; Start-Sleep 6; break }
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Select-String -Path $log -Pattern "\[$Tag\]|LogPython: Error|Traceback|LogPython: Warning|Fatal error" | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
"log: $log  finished: $done"
