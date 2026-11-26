# Two-player network test on this machine: a listen server (host) on L_Range and a client that joins it over
# 127.0.0.1. Both run the scripted duel in UFPSNetTestSubsystem and write [NetTest] lines to their logs and
# screenshots to Saved/Screenshots/NetTest. Both processes are killed once they log "done" (the engine can hang on
# exit), or after the timeout.
#
#   powershell -File Scripts\run_net_test.ps1 [-Map /Game/NobleFermi/Maps/L_Range] [-TimeoutMinutes 25] [-Extra "-NFWearSet=..."]
param(
    [string]$Map = "/Game/NobleFermi/Maps/L_Range",
    [int]$TimeoutMinutes = 25,
    [string]$Extra = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$uproject = Join-Path $root "NobleFermi.uproject"
$editor = "D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$logs = Join-Path $root "Saved\Logs"
$hostLog = Join-Path $logs "nettest_host.log"
$clientLog = Join-Path $logs "nettest_client.log"
Remove-Item $hostLog, $clientLog -ErrorAction SilentlyContinue
Remove-Item (Join-Path $root "Saved\Screenshots\NetTest\*.png") -ErrorAction SilentlyContinue

# Long net timeouts: on this machine either process can stall for 20+ s while it compiles shaders or loads.
$netIni = "-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:ConnectionTimeout=600,[/Script/OnlineSubsystemUtils.IpNetDriver]:InitialConnectTimeout=600"
$common = "-game -windowed -ResX=960 -ResY=540 -NoTachyon -nosound $netIni $Extra"
$hostProc = Start-Process -PassThru $editor -ArgumentList "`"$uproject`" $Map`?listen`?Theater=Range`?Bots=0 $common -WinX=0 -WinY=40 -NFNetTest=Host -abslog=`"$hostLog`""

# Start the client once the host is listening, so it doesn't time out connecting while the host loads.
$t0 = Get-Date
while (-not ((Test-Path $hostLog) -and (Select-String -Path $hostLog -Pattern "Match in progress" -Quiet))) {
    if ($hostProc.HasExited -or ((Get-Date) - $t0).TotalMinutes -gt $TimeoutMinutes) { Write-Output "host never got to the match"; break }
    Start-Sleep 5
}
Write-Output ("host ready after {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
$clientProc = Start-Process -PassThru $editor -ArgumentList "`"$uproject`" 127.0.0.1 $common -WinX=980 -WinY=40 -NFNetTest=Client -abslog=`"$clientLog`""

while (((Get-Date) - $t0).TotalMinutes -lt $TimeoutMinutes) {
    $hostDone = (Test-Path $hostLog) -and (Select-String -Path $hostLog -Pattern "\[NetTest\] Host: done|\[NetTest\] Host FAIL" -Quiet)
    $clientDone = (Test-Path $clientLog) -and (Select-String -Path $clientLog -Pattern "\[NetTest\] Client: done|\[NetTest\] Client FAIL" -Quiet)
    if (($hostDone -or $hostProc.HasExited) -and ($clientDone -or $clientProc.HasExited)) { break }
    Start-Sleep 5
}
Start-Sleep 3
foreach ($p in $hostProc, $clientProc) { if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force } }
Write-Output ("finished after {0:N1} min" -f ((Get-Date) - $t0).TotalMinutes)

foreach ($log in $hostLog, $clientLog) {
    Write-Output "===== $(Split-Path -Leaf $log)"
    if (Test-Path $log) {
        Select-String -Path $log -Pattern "\[NetTest\]|\[Wear\]|Error:|Fatal|failed to connect|NetworkFailure|TravelFailure" |
            ForEach-Object { $_.Line -replace '^\[[^\]]+\]\[[^\]]+\]', '' } | Select-Object -First 120
    }
}
