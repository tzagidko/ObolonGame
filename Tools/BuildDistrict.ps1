# Пересобирает карту района /Game/Maps/Obolon_District из Tools/district_layout.py: земля, дороги, здания, свет, NavMesh.
# Перед запуском закройте редактор с этим проектом. Около полутора минут. Лог: Saved\Logs\District.log
# После сборки проверьте район: Tools\CheckDistrict.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$log = Join-Path $root 'Saved\Logs\District.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", "-ExecutePythonScript=`"$(Join-Path $root 'Tools\UE_District.py')`"",
    '-DistrictQuit', '-unattended', '-nosplash', '-LOG=District.log')
if (-not $p.WaitForExit(600000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\District.log'; exit 1 }
if (-not (Test-Path -LiteralPath $log)) { Write-Host 'No log: the editor did not start.'; exit 1 }
$lines = Select-String -LiteralPath $log -Pattern 'Obolon district' -Encoding UTF8 | ForEach-Object { $_.Line.Substring($_.Line.IndexOf('Obolon district')) }
$lines
if (($lines -match 'FAILED') -or -not ($lines -match ': done$')) { Write-Host 'FAIL  карта района не собрана, см. Saved\Logs\District.log'; exit 1 }
Write-Host 'OK    карта района собрана'
exit 0
