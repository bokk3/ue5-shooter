# The whole round trip: main menu -> the first mission -> the bot plays the mission, dies twice, wins -> back to the menu.
# On Intel graphics each step is a new game process (see FPSMissionTravel.cpp), so this follows the child processes.
#   Scripts\Mission\test_menu_start.ps1 [-Minutes 20]
param([double]$Minutes = 20)
$root = Split-Path (Split-Path $PSScriptRoot)
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'; $env:UE_SKIP_UBT_SDK_SETUP = '1'
$start = Get-Date; $deadline = $start.AddMinutes($Minutes)
$p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList "`"$root\NobleFermi.uproject`"", '/Game/Maps/MenuMap?game=/Script/NobleFermi.FPSMenuGameMode',
    '-game', '-d3d11', '-windowed', '-ResX=960', '-ResY=540', '-nosplash', '-unattended', '-NFMenuMission', '-NFMissionPlay', '-NFMissionDie', '-NFMissionToMenu'
$current = $p.Id

function Wait-Child([int]$ParentId) {
    while ((Get-Date) -lt $deadline) {
        $child = Get-CimInstance Win32_Process -Filter "ParentProcessId=$ParentId AND Name='UnrealEditor.exe'" | Select-Object -First 1
        if ($child) { return [int]$child.ProcessId }
        if (-not (Get-Process -Id $ParentId -ErrorAction SilentlyContinue)) { return 0 }
        Start-Sleep 1
    }
    return 0
}

$mission = Wait-Child $p.Id
"menu process $($p.Id) -> mission process $mission after $([int]((Get-Date) - $start).TotalSeconds)s"
if ($mission) {
    $current = $mission
    $menu = Wait-Child $mission
    "mission process $mission -> menu process $menu after $([int]((Get-Date) - $start).TotalSeconds)s"
    if ($menu) {
        $current = $menu
        Start-Sleep 150
        $alive = Get-Process -Id $menu -ErrorAction SilentlyContinue
        "menu process alive: $([bool]$alive), responding: $($alive.Responding)"
    }
}
foreach ($id in @($p.Id, $mission, $menu, $current) | Where-Object { $_ } | Select-Object -Unique) { Stop-Process -Id $id -Force -ErrorAction SilentlyContinue }
foreach ($log in Get-ChildItem "$root\Saved\Logs\NobleFermi*.log" | Where-Object { $_.LastWriteTime -gt $start } | Sort-Object LastWriteTime) {
    "== $($log.Name)"
    Select-String -Path $log.FullName -Pattern '\[Mission|Fatal|Assertion|Took .* LoadMap|DEVICE_' | Where-Object { $_.Line -notmatch 'guard |down \(|event ' } | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
}
