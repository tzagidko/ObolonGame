# Материалы, модели, звуки и таблицы помещений в /Game/Obolon/Interiors. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\Interiors\Import.ps1                    всё
#   Tools\Interiors\Import.ps1 -Step Meshes -Only Sofa,Door
#   Tools\Interiors\Import.ps1 -Step Tables      только предметы и таблицы лута, звуки не трогает
# Модели идут в четыре процесса: каждый сохраняет свои файлы. Логи: Saved\Logs\Int*.log
param([ValidateSet('All', 'Materials', 'Meshes', 'Assets', 'Tables', 'House', 'Vendor', 'Smoking')][string]$Step = 'All', [string[]]$Only = @(), [int]$Jobs = 4)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$fail = 0
# Поле расстояний модели движок считал заново после каждой правки, до 20 с за раз. При импорте оно не нужно: игра посчитает его один раз при первой загрузке.
$extra = if ($Step -eq 'Meshes') { @('-ini:Engine:[/Script/Engine.RendererSettings]:r.GenerateMeshDistanceFields=False') } else { @() }
function Start-Script([string]$script, [string]$log) {
    $file = Join-Path $root "Saved\Logs\$log.log"
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "Obolon$log.out") -ArgumentList (@(
        "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $PSScriptRoot $script)`"", '-unattended', '-nosplash', "-LOG=$log.log") + $extra)
}
function Read-Result($p, [string]$log) {
    if (-not $p.WaitForExit(1500000)) { $p.Kill(); Write-Host "Timeout $log"; $script:fail++; return }
    $lines = Select-String -LiteralPath (Join-Path $root "Saved\Logs\$log.log") -Pattern 'Obolon env: |LogPython: Error|Shader.*error|Custom.*error' -Encoding UTF8 | Where-Object { $_.Line -notmatch 'LogInit: Display' } | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
    $lines | Select-Object -Unique | Select-Object -Last 14
    if ($lines -cmatch 'FAILED|rror' -or -not ($lines -match 'Obolon env: ')) { $script:fail++ }
}
if ($Step -in 'All', 'Materials') { Read-Result (Start-Script 'UE_IntMaterials.py' 'IntMaterials') 'IntMaterials' }
if ($Step -in 'All', 'Meshes') {
    $env:OBOLON_ENV_ONLY = ($Only -join ' ') -replace ',', ' '
    $run = @()
    for ($i = 0; $i -lt $Jobs; $i++) { $env:OBOLON_ENV_PART = "$i/$Jobs"; $run += , @((Start-Script 'UE_IntMeshes.py' "IntMeshes$i"), "IntMeshes$i") }
    foreach ($r in $run) { Read-Result $r[0] $r[1] }
    $env:OBOLON_ENV_ONLY = ''; $env:OBOLON_ENV_PART = ''
}
# Tables — только таблицы вещей и добычи, без пересохранения звуков
if ($Step -in 'All', 'Assets', 'Tables') { $env:OBOLON_TABLES = $(if ($Step -eq 'Tables') { '1' } else { '' }); Read-Result (Start-Script 'UE_IntAssets.py' 'IntAssets') 'IntAssets' }
# House — BP_Pryrichna19_Building: дом героя одним предметом для редактора
if ($Step -in 'All', 'House') { & (Join-Path $root '.venv\Scripts\python.exe') (Join-Path $PSScriptRoot 'house_bp.py'); Read-Result (Start-Script 'UE_IntHouse.py' 'IntHouse') 'IntHouse' }
# Vendor — модели торговца SK_Vendor (её файлы делают vendor_body.py и vendor_skin.py) и бабки SK_Granny (granny.py), BP_Vendor_* и их данные: DA_Vendor, DA_Stock, DA_Prices (из vendor.py и kiosk.py)
if ($Step -in 'All', 'Vendor') { Read-Result (Start-Script 'UE_IntVendorBody.py' 'IntVendorBody') 'IntVendorBody'; & (Join-Path $root '.venv\Scripts\python.exe') (Join-Path $PSScriptRoot 'vendor.py'); & (Join-Path $root '.venv\Scripts\python.exe') -X utf8 (Join-Path $PSScriptRoot 'kiosk.py'); Read-Result (Start-Script 'UE_IntVendor.py' 'IntVendor') 'IntVendor' }
# Smoking — DA_CigaretteThrowSettings, BP_CigaretteProjectile и NS_CigaretteSmoke
if ($Step -in 'All', 'Smoking') { Read-Result (Start-Script 'UE_Smoking.py' 'IntSmoking') 'IntSmoking' }
if ($fail) { Write-Host 'FAIL  см. Saved\Logs\Int*.log'; exit 1 }
Write-Host 'OK    помещения импортированы'
exit 0
