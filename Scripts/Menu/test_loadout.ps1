# Pictures of the single-player and loadout screens, and the in-game test of the loadout and the blade.
#   Scripts\Menu\test_loadout.ps1 -Mode Menu [-Mission 2]     -> Docs\Screenshots\menu_campaign.png and menu_loadout.png
#   Scripts\Menu\test_loadout.ps1 -Mode Game [-Loadout 'W02_VK74,W03_Falcon50,W07_Kestrel357,W10_Machete,W08_GrenadeM67,W09_Stun9']
#                                                             -> Saved\Screenshots\Loadout and the [LoadoutTest] lines
param([ValidateSet('Menu','Game')][string]$Mode = 'Game', [int]$Mission = 1, [string]$Loadout = '', [double]$Minutes = 12, [int]$Delay = 40)
$root = Split-Path (Split-Path $PSScriptRoot)
$env:TEMP = 'D:\epuc\Temp'; $env:TMP = 'D:\epuc\Temp'; $env:UE_SKIP_UBT_SDK_SETUP = '1'

function Invoke-Game([string[]]$GameArgs, [string]$Done, [string]$Show) {
    $log = Join-Path $root ("Saved\Logs\loadout_{0:yyyyMMdd_HHmmss}.log" -f (Get-Date))
    $all = @("`"$root\NobleFermi.uproject`"") + $GameArgs + @('-game', '-d3d11', '-windowed', '-nosplash', '-unattended', "-abslog=`"$log`"")
    if ($Loadout) { $all += "-NFLoadout=$Loadout" }
    $p = Start-Process 'D:\epuc\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -PassThru -ArgumentList $all
    $deadline = (Get-Date).AddMinutes($Minutes)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline) {
        Start-Sleep 2
        # Unreal often hangs when it closes: stop it once it says that it is finished.
        if ((Test-Path $log) -and (Select-String -Path $log -Pattern $Done -Quiet)) { Start-Sleep 5; break }
    }
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
    Select-String -Path $log -Pattern "$Show|Fatal|Assertion|Ensure condition" | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' } | Select-Object -First 80
    "log: $log"
}

if ($Mode -eq 'Menu') {
    foreach ($section in 'Campaign', 'Loadout') {
        Invoke-Game @('/Game/Maps/MenuMap?game=/Script/NobleFermi.FPSMenuGameMode', '-ResX=1600', '-ResY=900', '-TakeMenuShot', "-MenuShotDelay=$Delay",
            "-MenuSection=$section", "-MenuMission=$Mission", "-ShotName=menu_$($section.ToLower()).png") 'successfully written to disk|Safety timeout' '\[Menu\]|\[Campaign\]|creenshot'
    }
} else {
    Invoke-Game @('/Game/NobleFermi/Maps/L_Mission_MareEscura?game=/Script/NobleFermi.FPSMissionGameMode', '-ResX=960', '-ResY=540', '-NFLoadoutTest') '\[LoadoutTest\] done' '\[LoadoutTest\]|\[Loadout\]|\[Melee\]'
}
