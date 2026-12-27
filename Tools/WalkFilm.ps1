# Записывает движения пешего героя и падения с лошади в окне игры. Результат: Saved\WalkFilm\<сцена>.mjpg, 30 кадров/с
#   Tools\WalkFilm.ps1 -Only fall   только сцены с этим словом в имени: idle, paces, crouch, around, aim, swap, lowaim, camera, turn, stairs, fall,
#   gun (gunMakarov, gunRevolver, gunC96…), melee (meleeArmyKnife, meleeFists…), trick (trickMakarov1 — подброс, 2 — осмотр, 3 — кручение), sweep (взгляд мимо столбов), load (loadMakarov, loadBeretta, loadRevolver, loadC96: перезарядка крупно; _right, _left, _front, _near, _game), hard, pitch. Несколько слов — через плюс: gunMakarov_right+trickMakarov1. Без ключа — все сцены подряд, это долго
#   связки на площадке, каждая с видами _side, _back и _game: flow (вся цепочка), flowAK, climb70…240, stand70…240 (выше 205 — прыжок к краю и вис), climbRound, roll, rollArch, slide, slideBeam, slideAK, climbAK70…200, jog, dash (бег и спринт, ещё _front), tempo, ways, curve, squat, hop, arch, slope, stairs;
#   дёрганые места, только _game: starts (короткие нажатия), flips (развороты), lows (частый присед), hops (прыжки подряд), aims (прицел на ходу), change (смена оружия), bare (кулаки и оружие), drop (dropRun300 — спрыгнуть с 3 м: Run, Stop, Dash, Step, Hop и высота 60…700)
#   Tools\WalkFilm.ps1 -Trace -Only _game   вместо картинки — числа каждого кадра в Saved\WalkFilm\<сцена>.trace, без окна и быстро. Рывки в них ищет Tools\Motion\Smooth.py
#   Tools\WalkFilm.ps1 -Trace -City -Only fall_   то же на карте города: лошадь и самокат есть только там
param([string]$Only = '', [switch]$Trace, [switch]$City)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$extra = if ($Only) { "-FilmOnly=$Only" } else { '-FilmOnly=_' }   # подчёркивание есть в каждом имени
$map = if ($Trace -and -not $City) { '/Engine/Maps/Entry?game=/Script/Obolon.ObolonMoveMode' } else { '/Game/Maps/Obolon_Test' }
$show = if ($Trace) { '-FilmTrace', '-nullrhi' } else { '-windowed', '-ResX=960', '-ResY=540' }
$p = Start-Process (Join-Path $engine "Engine\Binaries\Win64\UnrealEditor$(if ($Trace) { '-Cmd' }).exe") -PassThru -WindowStyle $(if ($Trace) { 'Hidden' } else { 'Normal' }) -ArgumentList (@(
    "`"$(Join-Path $root 'Obolon.uproject')`"", $map, '-game', '-ObolonWalkFilm',
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', "-LOG=WalkFilm$(($Only -replace '[^A-Za-z0-9_]', '')).log", $extra) + $show)
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\WalkFilm.log'; exit 1 }
Get-ChildItem (Join-Path $root 'Saved\WalkFilm') | Select-Object Name, Length
