# Проверяет управление и измеряет прыжки без открытия окна. Результат: Saved\MovementProbe.txt
# С ключом -City проверяет персонажа, машину, самокат, лошадь, коновязи, парковки и рельеф в городе: части идут одновременно. Результат: Saved\CityProbe.txt
#   Tools\MeasureJump.ps1 -City -Only Horse   только одна часть: City, Scooter, Horse, Hitching, Parking или Terrain
param([switch]$City, [string[]]$Only = @())
$parts = 'City', 'Scooter', 'Horse', 'Hitching', 'Parking', 'Terrain'
$Only = @($Only -split ',' | Where-Object { $_ })   # -File передаёт список одной строкой
if (-not $Only.Count) { $Only = $parts }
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
    $name = if ($part) { "CityProbe_$part" } else { 'MovementProbe' }
    $out = Join-Path $root "Saved\$name.txt"
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out }
    $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", $map,
        '-game', '-ObolonProbe', '-nullrhi', '-nosound', '-unattended', '-benchmark', '-fps=60', "-ObolonSlot=Probe$part", "-LOG=$name.log")
    if ($part) { $list += "-ProbePart=$part" }
    $run += @{ Name = $name; Out = $out; P = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "$name.out") -ArgumentList $list }
}
foreach ($r in $run) {
    if (-not $r.P.WaitForExit(1200000)) { $r.P.Kill(); $text += "FAIL  $($r.Name): не закончил за 20 минут, см. Saved\Logs\$($r.Name).log"; continue }
    if (Test-Path -LiteralPath $r.Out) { $text += "-- $($r.Name)"; $text += Get-Content -LiteralPath $r.Out -Encoding UTF8 } else { $text += "FAIL  $($r.Name): нет отчёта, см. Saved\Logs\$($r.Name).log" }
}
if ($City) { [IO.File]::WriteAllLines((Join-Path $root 'Saved\CityProbe.txt'), $text, (New-Object Text.UTF8Encoding($false))) }
$text
if ($text -match '^FAIL') { exit 1 }
