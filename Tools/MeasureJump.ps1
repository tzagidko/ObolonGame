# Проверяет управление и измеряет прыжки без открытия окна. Результат: Saved\MovementProbe.txt
# С ключом -City проверяет персонажа, машину, самокат, лошадь, коновязи, парковки, рельеф, оружейную, бой, смерть и охрану в городе: части идут одновременно. Результат: Saved\CityProbe.txt
#   Tools\MeasureJump.ps1 -City -Only Horse   только одна часть: City, Scooter, Horse, Hitching, Parking, Terrain, Climb, Armory, Combat, Death, Stealth, Raid, Fists, Pass, Bag, Trade, Smoke, Outpost, OutpostNight, OutpostDay, Outposts, Map, Walk, Face, Sound, Card, Facing, Wind, Kiosk, Drunk или Car
#   Tools\MeasureJump.ps1 -City -Only Horse,Hitching -Extra "-ProbeSize=1.08" -Tag Big   то же с рослой лошадью; 0.92 — с малой
#   Tools\MeasureJump.ps1 -View -Fps 30      только камера и ноги пешего героя при 30, 60 или 120 кадрах в секунду
#   Tools\MeasureJump.ps1 -Hands -Fps 30     руки с каждым оружием: суставы, хват, скорость кистей, отдача, редкие движения. Результат: Saved\HandsProbe_30.txt
#                                            -Scene "смена": только сцены с этим словом; -Trace: каждый кадр в Saved\Logs\HandsProbe_30.log
#   Tools\MeasureJump.ps1 -Mantle -Fps 30    подъёмы, кувырок, ранний прыжок и полная связка. Результат: Saved\MantleProbe_30.txt
#   Tools\MeasureJump.ps1 -Slide -Fps 30     подкат, двуручное оружие на подъёме, герой в середине кадра, повороты тела. Результат: Saved\SlideProbe_30.txt
#   Tools\MeasureJump.ps1 -Carry             оружие за спиной: зазор до тела, брони и рюкзака стоя и в движении. Результат: Saved\CarryProbe_60.txt
#   Tools\MeasureJump.ps1 -Wind -Fps 30      ветер в волосах и плаще, грива и хвост: пределы, рывки, затухание. Результат: Saved\WindProbe_30.txt; лошадь в городе — -City -Only Wind
#   Tools\MeasureJump.ps1 -Idle -Fps 30      девять действий в покое: ладонь на коже лица, суставы, прерывание, когда начинаются. Результат: Saved\IdleProbe_30.txt
#   Tools\MeasureJump.ps1 -Inspect -Fps 60   осмотр оружия на I: путь камеры, руки, патроны, прерывание, стены. Результат: Saved\InspectProbe_60.txt
#   Tools\MeasureJump.ps1 -Marks            следы попаданий: картинка и размер от каждого удара, рикошет, дробь в упор, пределы, охрана. Результат: Saved\MarksProbe_60.txt
#   Tools\MeasureJump.ps1 -City -Only Outposts -Scene OP3   один аванпост из четырёх
#   Tools\MeasureJump.ps1 -City -Only Walk -Fps 30 -Scene Market   герой идёт по линии карты от дома до рынка; OP1–OP5 — до заставы, без -Scene — всюду
#   Tools\MeasureJump.ps1 -City -Only Raid -Extra "-ObolonThrift"   люди дальше шести метров считаются невидимыми: поза и шаг реже, как у тех, кто вне кадра
#   Tools\MeasureJump.ps1 -City -Only Fists -Tag A   та же часть под своим именем: повторы с разными метками идут одновременно
#   Tools\MeasureJump.ps1 -City -Only Car -Scene Track -Fps 30 -Tag 30   машина на площадке; ещё Yard, Gates, Lap, Motor, Tank, Hits, Mend, Trunk, Save
#   Tools\MeasureJump.ps1 -City -Only Card -Sound   со звуковым устройством: части, которые слушают, проверяют, что звук начался и кончился. Окна нет, поэтому колонки молчат
param([switch]$City, [string[]]$Only = @(), [switch]$View, [switch]$Hands, [switch]$Mantle, [switch]$Slide, [switch]$Carry, [switch]$Wind, [switch]$Idle, [switch]$Inspect, [switch]$Marks, [int]$Fps = 60, [string]$Scene, [string]$Extra, [switch]$Trace, [string]$Tag, [switch]$Sound)
$parts = 'City', 'Scooter', 'Horse', 'Hitching', 'Parking', 'Terrain', 'Climb', 'Armory', 'Combat', 'Death', 'Stealth', 'Raid', 'Fists', 'Pass', 'Bag', 'Trade', 'Smoke', 'Outpost', 'OutpostNight', 'OutpostDay', 'Outposts', 'Map', 'Walk', 'Face', 'Sound', 'Card', 'Facing', 'Wind', 'Kiosk', 'Drunk', 'Car'
$Only = @($Only -split ',' | Where-Object { $_ })   # -File передаёт список одной строкой
if (-not $Only.Count) { $Only = $parts }
$parts += 'OldSave'   # сама не запускается: нужна копия записи игрока, Saved\SaveGames\ProbeOldSave_Checkpoint.sav
foreach ($o in $Only) { if ($o -notin $parts) { Write-Host "Нет такой части: $o. Есть: $($parts -join ', ')"; exit 1 } }
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$map = if ($City) { '/Game/Maps/Obolon_Test' } else { '/Engine/Maps/Entry?game=/Script/Obolon.ObolonMoveMode' }
$text = @(); $run = @()
foreach ($part in $(if ($City) { $Only } else { '' })) {
    $name = if ($part) { "CityProbe_$part$Tag" } elseif ($Hands) { "HandsProbe_$Fps" } elseif ($Mantle) { "MantleProbe_$Fps" } elseif ($Slide) { "SlideProbe_$Fps" } elseif ($Carry) { "CarryProbe_$Fps" } elseif ($Wind) { "WindProbe_$Fps" } elseif ($Idle) { "IdleProbe_$Fps" } elseif ($Inspect) { "InspectProbe_$Fps" } elseif ($Marks) { "MarksProbe_$Fps" } else { 'MovementProbe' }
    $out = Join-Path $root "Saved\$name.txt"
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out }
    $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", $map,
        '-game', '-ObolonProbe', '-nullrhi', '-unattended', $(if ($Sound) { '-UseFixedTimeStep' } else { '-benchmark' }), "-fps=$Fps", "-ObolonSlot=Probe$part$Tag$(if ($Hands) { "Hands$Fps" } elseif ($Mantle) { "Mantle$Fps" } elseif ($Slide) { "Slide$Fps" } elseif ($Carry) { "Carry$Fps" } elseif ($Wind) { "Wind$Fps" } elseif ($Idle) { "Idle$Fps" } elseif ($Inspect) { "Inspect$Fps" } elseif ($Marks) { "Marks$Fps" })", "-LOG=$name.log")
    if ($part) { $list += "-ProbePart=$part"; if ($Tag) { $list += "-ProbeTag=$Tag" }; if ($Scene) { $list += "-ProbePlace=$Scene" }; if ($Trace) { $list += '-LogCmds="LogTemp Verbose"'; if ($part -eq 'Outposts') { $list += '-DumpGrid' } } }
    if ($View) { $list += '-ProbeView' }
    if ($Mantle) { $list += '-ProbeMantle'; if ($Trace) { $list += '-HandsTrace' } }
    if ($Slide) { $list += '-ProbeSlide' }
    if ($Wind) { $list += '-ProbeWind' }
    if ($Idle) { $list += '-ProbeIdle' }
    if ($Inspect) { $list += '-ProbeInspect' }
    if ($Marks) { $list += '-ProbeMarks' }
    if ($Carry) { $list += '-ProbeCarry'; if ($Trace) { $list += '-HandsTrace'; if (-not $Scene -or $Scene -like 'Стоя*') { $list += '-DumpBack' }; if ($Scene -like '*лошадь*') { $list += '-DumpSeat' } }; if ($Scene) { $list += "-HandsOnly=`"$Scene`"" } }
    if ($Hands) { $list += '-ProbeHands'; if ($Scene) { $list += "-HandsOnly=`"$Scene`"" }; if ($Trace) { $list += '-HandsTrace' } }
    if (-not $Sound) { $list += '-nosound' }
    if ($Extra) { $list += $Extra }
    $run += @{ Name = $name; Out = $out; P = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "$name.out") -ArgumentList $list }
}
foreach ($r in $run) {
    if (-not $r.P.WaitForExit(1200000)) { $r.P.Kill(); $text += "FAIL  $($r.Name): не закончил за 20 минут, см. Saved\Logs\$($r.Name).log"; continue }
    if (Test-Path -LiteralPath $r.Out) { $text += "-- $($r.Name)"; $text += Get-Content -LiteralPath $r.Out -Encoding UTF8 } else { $text += "FAIL  $($r.Name): нет отчёта, см. Saved\Logs\$($r.Name).log" }
}
if ($City -and -not $Tag) { [IO.File]::WriteAllLines((Join-Path $root 'Saved\CityProbe.txt'), $text, (New-Object Text.UTF8Encoding($false))) }
$text
if ($text -match '^FAIL') { exit 1 }
