# Оружие, модификации и экипировка этапа 5 в /Game/Weapons. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\Weapons\Import.ps1                 всё: материалы, затем модели и звуки одновременно, затем данные
#   Tools\Weapons\Import.ps1 -Step Data -Reset   записать числа из Tools\Weapons\arsenal.py поверх изменённых в редакторе
#   Tools\Weapons\Import.ps1 -Step Data -Reset -Only C96,Makarov   то же только для этого оружия
#   Tools\Weapons\Import.ps1 -Step Mesh -Only TinCan   только модели и звуки, в имени которых есть эти слова (через запятую)
#   Tools\Weapons\Import.ps1 -Step Fx         только вспышки, дым и крошка: листы Tools\Weapons\fx.py, следы Tools\Weapons\hits.py и их материалы
#   Tools\Weapons\Import.ps1 -Step Grips      только хваты: Tools\Weapons\grips.json; строки, поправленные в редакторе, остаются, с -Reset — перезаписываются
#   Tools\Weapons\Import.ps1 -Step Mounts     только места длинного оружия на теле: Tools\Weapons\mounts.json
# Логи: Saved\Logs\Arms*.log
param([ValidateSet('All', 'Base', 'Fx', 'Mesh', 'Sounds', 'Data', 'Mounts', 'Grips')][string]$Step = 'All', [switch]$Reset, [int]$Jobs = 3, [string]$Only = '')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$env:OBOLON_ARMS_RESET = [string][int][bool]$Reset; $env:OBOLON_ARMS_ONLY = $Only
$fail = 0
function Start-Part([string]$part, [string]$log) {
    $env:OBOLON_ARMS_STEP = $part
    $file = Join-Path $root "Saved\Logs\$log.log"
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "Obolon$log.out") -ArgumentList @(
        "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $PSScriptRoot $(if ($part -eq 'Grips') { 'UE_Grips.py' } else { 'UE_Arsenal.py' }))`"", '-unattended', '-nosplash', "-LOG=$log.log")
}
function Read-Part($p, [string]$log) {
    if (-not $p.WaitForExit(1500000)) { $p.Kill(); Write-Host "Timeout $log"; $script:fail++; return }
    $lines = Select-String -LiteralPath (Join-Path $root "Saved\Logs\$log.log") -Pattern 'Obolon arms: |LogPython: Error|error X|Custom.*error|Failed to compile Material' -Encoding UTF8 | Where-Object { $_.Line -notmatch 'LogInit: Display' } | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
    $lines | Select-Object -Unique | Select-Object -Last 24
    if ($lines -cmatch 'FAILED|rror|Failed' -or -not ($lines -match 'Obolon arms: ')) { $script:fail++ }
}
if ($Step -in 'All', 'Base') { Read-Part (Start-Part 'Base' 'ArmsBase') 'ArmsBase' }
if ($fail) { Write-Host 'FAIL  материалы не готовы, модели без них не импортирую: Saved\Logs\ArmsBase.log'; exit 1 }
$run = @()
if ($Step -in 'All', 'Mesh') { for ($i = 0; $i -lt $Jobs; $i++) { $run += , @((Start-Part "Mesh $i/$Jobs" "ArmsMesh$i"), "ArmsMesh$i") } }
if ($Step -in 'All', 'Sounds') { $run += , @((Start-Part 'Sound' 'ArmsSound'), 'ArmsSound') }
foreach ($r in $run) { Read-Part $r[0] $r[1] }
if ($Step -in 'All', 'Data') { Read-Part (Start-Part 'Data' 'ArmsData') 'ArmsData' }
if ($Step -eq 'Fx') { Read-Part (Start-Part 'Fx' 'ArmsFx') 'ArmsFx' }
if ($Step -eq 'Mounts') { Read-Part (Start-Part 'Mounts' 'ArmsMounts') 'ArmsMounts' }
if ($Step -in 'All', 'Grips') { Read-Part (Start-Part 'Grips' 'ArmsGrips') 'ArmsGrips' }
$env:OBOLON_ARMS_STEP = ''; $env:OBOLON_ARMS_RESET = ''
if ($fail) { Write-Host 'FAIL  см. Saved\Logs\Arms*.log'; exit 1 }
Write-Host 'OK    арсенал импортирован'
exit 0
