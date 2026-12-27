# Записывает движения пешего героя и падения с лошади в окне игры. Результат: Saved\WalkFilm\<сцена>.mjpg, 30 кадров/с
#   Tools\WalkFilm.ps1 -Only fall   только сцены с этим словом в имени: idle, paces, crouch, around, aim, swap, lowaim, camera, turn, stairs, fall,
#   gun (gunMakarov, gunRevolver, gunC96…), melee (meleeArmyKnife, meleeFists…), trick (trickMakarov1 — подброс, 2 — осмотр, 3 — кручение), sweep (взгляд мимо столбов), load (loadMakarov, loadBeretta, loadRevolver, loadC96: перезарядка крупно; _right, _left, _front, _near, _game), hard, pitch. Несколько слов — через плюс: gunMakarov_right+trickMakarov1. Без ключа — все сцены подряд, это долго
#   связки на площадке, каждая с видами _side, _back и _game: flow (вся цепочка), flowAK, climb70, climb115, climb200, stand70…200, climbRound, roll, rollArch, slide, slideBeam, slideAK, climbAK70…200, jog, dash (бег и спринт, ещё _front), tempo, ways, curve, squat, hop, arch, slope, stairs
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
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', "-LOG=WalkFilm$(($Only -replace '[^A-Za-z0-9_]', '')).log", $extra)
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\WalkFilm.log'; exit 1 }
Get-ChildItem (Join-Path $root 'Saved\WalkFilm') | Select-Object Name, Length
