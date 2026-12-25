# Записывает движения пешего героя и падения с лошади в окне игры. Результат: Saved\WalkFilm\<сцена>.mjpg, 30 кадров/с
#   Tools\WalkFilm.ps1 -Only fall   только сцены с этим словом в имени: idle, paces, crouch, around, aim, swap, lowaim, camera, turn, stairs, fall
param([string]$Only = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$extra = if ($Only) { "-FilmOnly=$Only" } else { '-FilmOnly=_' }   # подчёркивание есть в каждом имени
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-ObolonWalkFilm', '-windowed', '-ResX=960', '-ResY=540',
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', '-LOG=WalkFilm.log', $extra)
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\WalkFilm.log'; exit 1 }
Get-ChildItem (Join-Path $root 'Saved\WalkFilm') | Select-Object Name, Length
