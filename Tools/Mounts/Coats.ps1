# Масти лошадей: маски и материал M_Horse. Цвета — +Coats в Config/DefaultGame.ini, кто какой — +Spots там же.
#   Tools\Mounts\Coats.ps1            маски по модели, затем импорт
#   Tools\Mounts\Coats.ps1 -Picture   только рисунок шести мастей: Saved\HorseCoats.png
param([switch]$Picture)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location $root
$env:PYTHONIOENCODING = 'utf8'
& .venv\Scripts\python.exe Tools\Mounts\horse_coats.py Saved\HorseCoats.png
if ($LASTEXITCODE) { exit 1 }
if ($Picture) { exit 0 }
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonHorseCoat.out') -ArgumentList @(
    "`"$root\Obolon.uproject`"", '-run=pythonscript', "-script=`"$PSScriptRoot\UE_HorseCoat.py`"", '-unattended', '-nosplash', '-LOG=HorseCoat.log')
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout'; exit 1 }
$lines = Select-String -LiteralPath "$root\Saved\Logs\HorseCoat.log" -Pattern 'Obolon env: |LogPython: Error|Shader.*error|Custom.*error' -Encoding UTF8 | Where-Object { $_.Line -notmatch 'LogInit: Display' } | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
$lines | Select-Object -Unique | Select-Object -Last 10
if ($lines -cmatch 'FAILED|rror' -or -not ($lines -match 'coats done')) { Write-Host 'FAIL  см. Saved\Logs\HorseCoat.log'; exit 1 }
Write-Host 'OK'
