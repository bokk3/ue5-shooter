# Tours the mission once per graphics switch, for pictures and frame rates -> Saved\Screenshots\Graphics\<name>\ShotNN.png
#   Scripts\Mission\test_graphics.ps1 [-Only plain,fog]      (about 4 minutes each)
param([string[]]$Only)
$root = Split-Path (Split-Path $PSScriptRoot)
$runs = [ordered]@{
    plain   = '-NFGfx=Bloom'
    night   = '-NFGfx=Bloom -NFMissionNight'
    shadows = '-NFGfx=Bloom+Shadows'
    fog     = '-NFGfx=Bloom+VolumetricFog'
    ssgi    = '-NFGfx=Bloom+ScreenSpaceGI'
}
foreach ($name in $runs.Keys) {
    if ($Only -and $Only -notcontains $name) { continue }
    $out = "$root\Saved\Screenshots\Graphics\$name"
    New-Item -ItemType Directory -Force $out | Out-Null
    $start = Get-Date
    $lines = & "$PSScriptRoot\test_mission.ps1" -Mode Tour -Minutes 15 -Extra $runs[$name]
    "== $name"
    $lines | Select-String '\[MissionTour\]|Fatal|\[Graphics\]' | ForEach-Object { $_.Line }
    Get-ChildItem "$root\Saved\Screenshots\Mission\Shot*.png" | Where-Object { $_.LastWriteTime -gt $start } | Copy-Item -Destination $out -Force
}
'exit'
