# Keeps the launcher window open while the game loads, so that a slow start does not look like a failed one.
# The game writes "Load map complete" in its log when the first level is there.
param([string]$LogDir = (Join-Path $PSScriptRoot '..\Saved\Logs'), [int]$TimeoutMinutes = 15, [string]$ProcessName = 'UnrealEditor')
$start = (Get-Date).AddSeconds(-5)
Write-Host ''
Write-Host '  Loading. This takes 2 to 4 minutes, and the game window stays black ("not responding") meanwhile.'
Write-Host '  That is normal: please do not close it or start it twice. This window closes when the game is ready.'
Write-Host ''
while (((Get-Date) - $start).TotalMinutes -lt $TimeoutMinutes) {
    Start-Sleep -Seconds 2
    $seconds = [int]((Get-Date) - $start).TotalSeconds - 5
    Write-Host -NoNewline ("`r  {0}:{1:00}  " -f [int][math]::Floor($seconds / 60), ($seconds % 60))
    # A second game writes NobleFermi_2.log, so look at every log of this start.
    $logs = Get-ChildItem (Join-Path $LogDir 'NobleFermi*.log') -ErrorAction SilentlyContinue | Where-Object { $_.CreationTime -gt $start -or $_.LastWriteTime -gt $start } | Where-Object { $_.Name -notlike '*backup*' }
    foreach ($log in $logs) {
        $first = Get-Content $log.FullName -TotalCount 1 -ErrorAction SilentlyContinue
        $opened = [datetime]::MinValue
        if ($first -match 'Log file open, (.+)$') { [void][datetime]::TryParse($Matches[1], [Globalization.CultureInfo]::InvariantCulture, 'None', [ref]$opened) }
        if ($opened -lt $start) { continue }  # the log of a game that was already running
        if (Select-String -Path $log.FullName -Pattern 'Load map complete /Game/' -Quiet) {
            Write-Host "`r  Ready after $seconds seconds."
            Start-Sleep -Seconds 3
            exit 0
        }
    }
    if ($seconds -gt 10 -and -not (Get-Process $ProcessName -ErrorAction SilentlyContinue)) {
        Write-Host "`r  The game stopped while it was loading. The log is in $((Resolve-Path $LogDir).Path)"
        Write-Host '  Press a key to close this window.'
        cmd /c pause > $null
        exit 1
    }
}
Write-Host "`r  Still not ready after $TimeoutMinutes minutes. The log is in $((Resolve-Path $LogDir).Path)"
cmd /c pause > $null
exit 1
