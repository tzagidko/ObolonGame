# Снимает героя с оружием, экипировкой и меню в окне игры. Результат: Saved\ArmsShots, сводные листы — sheet_<часть>.jpg
#   Tools\ArmsShots.ps1 -Only Hold,Aim,Reload,Body,Rear,Blow,Wear,Screen,Room,Guard,People,Face,Fx,Map,Bag,Smoke,Pinch,Ring,Seat,Card,Back,Drink,Kiosk,Wind,Idle,Close,Inspect,Marks
#   Tools\ArmsShots.ps1 -Only Fx -Hour 23     то же ночью
param([string[]]$Only = @(), [double]$Hour = -1)
$ErrorActionPreference = 'Stop'
$Only = @($Only -split ',' | Where-Object { $_ })   # -File передаёт список одной строкой
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$tag = $Only -join '+'
$time = if ($Hour -ge 0) { '-ObolonHour=' + $Hour.ToString([Globalization.CultureInfo]::InvariantCulture) } else { '-Unattended' }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-ObolonArmsShots', "-ArmsOnly=$tag", '-windowed', '-ResX=1280', '-ResY=720',
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', $time, "-LOG=ArmsShots$($Only -join '').log")
if (-not $p.WaitForExit(420000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\ArmsShots*.log'; exit 1 }
$python = Join-Path $root '.venv\Scripts\python.exe'
if (-not (Test-Path $python)) { $python = 'python' }
& $python (Join-Path $PSScriptRoot 'arms_sheets.py') $Only
