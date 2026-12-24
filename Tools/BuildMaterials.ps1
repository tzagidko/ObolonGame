# Материалы этапа 1: износ фасадов, стен, крыш и асфальта, состояния окон, декали, общая влажность (Tools/UE_Stage1Materials.py).
# Без окна, несколько минут из-за шейдеров. Перед запуском закройте редактор с этим проектом. Лог: Saved\Logs\Materials.log
# -Script UE_RoadMaterials.py собирает только асфальт этапа 3.
param([string]$Script = 'UE_Stage1Materials.py')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$log = Join-Path $root 'Saved\Logs\Materials.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonMaterials.out') -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $root "Tools\$Script")`"",
    '-unattended', '-nosplash', '-LOG=Materials.log')
if (-not $p.WaitForExit(1800000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\Materials.log'; exit 1 }
if (-not (Test-Path -LiteralPath $log)) { Write-Host 'No log: the editor did not start.'; exit 1 }
$lines = Select-String -LiteralPath $log -Pattern 'Obolon materials' -Encoding UTF8 | ForEach-Object { $_.Line.Substring($_.Line.IndexOf('Obolon materials')) }
$lines
$errors = Select-String -LiteralPath $log -Pattern 'error' -Encoding UTF8 | Where-Object { $_.Line -match 'Material|Shader|hlsl|Custom' } | Select-Object -First 20
if ($errors) { $errors | ForEach-Object { $_.Line } }
if (($lines -match 'FAILED') -or -not ($lines -match ': done$') -or $errors) { Write-Host 'FAIL  материалы не собраны, см. Saved\Logs\Materials.log'; exit 1 }
Write-Host 'OK    материалы собраны'
exit 0
