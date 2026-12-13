# Prints how to start the game on this PC: full DirectX 12 on a card that can do Lumen and virtual shadow maps, the light
# DirectX 11 renderer on anything else. Used by Launch_Menu.bat, Launch_Menu-Debug.bat and Play_Mission.bat.
#   Scripts\gpu_args.ps1 [-Cards "NVIDIA GeForce RTX 3060"]     -Cards: pretend to have these, to test the rule
param([string[]]$Cards)
if (-not $Cards) { $Cards = (Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue).Name }
# Cards of their own from about 2016 on. If one turns out too old after all, Unreal itself falls back and the settings say so.
$modern = 'GeForce (RTX|GTX (9|1[06])\d)|NVIDIA (RTX|TITAN|Quadro (P|RTX))|Radeon (RX|Pro W|VII)|Intel\(R\) Arc|Intel Arc'
if ($Cards | Where-Object { ($_ -replace '\((TM|R)\)','') -match ($modern -replace '\\\(R\\\)','') }) { '-d3d12 -CustomConfig=HighEnd' } else { '-d3d11' }
