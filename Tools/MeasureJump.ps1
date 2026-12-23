# Проверяет управление и измеряет прыжки без открытия окна. Результат: Saved\MovementProbe.txt
# С ключом -City проверяет персонажа и транспорт в городе. Результат: Saved\CityProbe.txt
param([switch]$City)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$name = if ($City) { 'CityProbe' } else { 'MovementProbe' }
$map = if ($City) { '/Game/Maps/Obolon_Test' } else { '/Engine/Maps/Entry?game=/Script/Obolon.ObolonMoveMode' }
$out = Join-Path $root "Saved\$name.txt"
if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "$name.out") -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", $map,
    '-game', '-ObolonProbe', '-nullrhi', '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', "-LOG=$name.log")
if (-not $p.WaitForExit(1200000)) { $p.Kill(); Write-Host "Timeout. See Saved\Logs\$name.log"; exit 1 }
if (-not (Test-Path -LiteralPath $out)) { Write-Host "No result. See Saved\Logs\$name.log"; exit 1 }
$text = Get-Content -LiteralPath $out -Encoding UTF8
$text
if ($text -match '^FAIL') { exit 1 }
