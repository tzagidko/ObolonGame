# Снимает «Буханку» в окне игры: снаружи, посадку по фазам, езду, вид из салона. Результат: Saved\VanShots
#   Tools\VanShots.ps1 -Only Look,Board,BoardNight,BoardRight,Drive,Cab,CabNight,CabRain,Worn,Pour,Mend,Trunk
param([string[]]$Only = @())
$Only = @($Only -split ',' | Where-Object { $_ })
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-ObolonVanShots', "-VanOnly=$($Only -join ',')", '-windowed', '-ResX=1280', '-ResY=720',
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', '-LOG=VanShots.log')
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\VanShots.log'; exit 1 }
Get-ChildItem (Join-Path $root 'Saved\VanShots') -Filter *.png | Select-Object Name, Length
