# Создаёт или обновляет регионы мира в /Game/Data/Regions из файлов города (Tools/UE_Regions.py). Без окна, около минуты.
# Перед запуском закройте редактор с этим проектом. Лог: Saved\Logs\Regions.log
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$log = Join-Path $root 'Saved\Logs\Regions.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonRegions.out') -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $root 'Tools\UE_Regions.py')`"",
    '-unattended', '-nosplash', '-LOG=Regions.log')
if (-not $p.WaitForExit(600000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\Regions.log'; exit 1 }
if (-not (Test-Path -LiteralPath $log)) { Write-Host 'No log: the editor did not start.'; exit 1 }
$lines = Select-String -LiteralPath $log -Pattern 'Obolon regions' -Encoding UTF8 | ForEach-Object { $_.Line.Substring($_.Line.IndexOf('Obolon regions')) }
$lines
if (($lines -match 'FAILED') -or -not ($lines -match ': done$')) { Write-Host 'FAIL  регионы не собраны, см. Saved\Logs\Regions.log'; exit 1 }
Write-Host 'OK    регионы собраны'
exit 0
