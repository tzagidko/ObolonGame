# Звуки города, ларька, чехла и лошади: SourceArt\City\Sounds -> /Game/Obolon/Sound/City. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\Sound\Import.ps1
#   Tools\Sound\Import.ps1 -Only Crow,Fridge
# Исходные записи не лежат в репозитории (SOURCES.md), сами звуки игры лежат. Лог: Saved\Logs\CitySounds.log
param([string[]]$Only = @())
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$env:OBOLON_SOUND_ONLY = $Only -join ' '
$log = Join-Path $root 'Saved\Logs\CitySounds.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -Wait -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonCitySounds.out') -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $PSScriptRoot 'UE_City.py')`"", '-unattended', '-nosplash', '-LOG=CitySounds.log')
$lines = Select-String -LiteralPath $log -Pattern 'Obolon env: |LogPython: Error' -Encoding UTF8 | ForEach-Object { $_.Line } | Select-Object -Unique
$lines
if (-not ($lines -match 'Obolon env: sounds') -or ($lines -match 'FAILED')) { Write-Host 'FAIL  см. Saved\Logs\CitySounds.log'; exit 1 }
Write-Host 'OK    звуки города'
exit 0
