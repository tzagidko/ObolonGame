# Текстуры, материалы, модели и PCG-графы слоя окружения в /Game/Obolon. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\Env\Import.ps1                    всё
#   Tools\Env\Import.ps1 -Step Meshes -Only Bench,Lamp
#   Tools\Env\Import.ps1 -Step Sky         небо
# Модели идут в четыре процесса: каждый сохраняет свои файлы. Логи: Saved\Logs\Env*.log
param([ValidateSet('All', 'Materials', 'Meshes', 'Graphs', 'Sky')][string]$Step = 'All', [string[]]$Only = @(), [int]$Jobs = 4)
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
if ($Step -in 'All', 'Materials') { Read-Result (Start-Script 'UE_EnvMaterials.py' 'EnvMaterials') 'EnvMaterials' }
if ($Step -in 'All', 'Meshes') {
    $env:OBOLON_ENV_ONLY = ($Only -join ' ') -replace ',', ' '
    $run = @()
    for ($i = 0; $i -lt $Jobs; $i++) { $env:OBOLON_ENV_PART = "$i/$Jobs"; $run += , @((Start-Script 'UE_EnvMeshes.py' "EnvMeshes$i"), "EnvMeshes$i") }
    foreach ($r in $run) { Read-Result $r[0] $r[1] }
    $env:OBOLON_ENV_ONLY = ''; $env:OBOLON_ENV_PART = ''
}
# Sky — рисованное небо /Game/Obolon/Sky: облака, звёзды и материал купола (текстуры делает sky.py)
if ($Step -in 'All', 'Sky') { Read-Result (Start-Script 'UE_Sky.py' 'EnvSky') 'EnvSky' }
if ($Step -in 'All', 'Graphs') { Read-Result (Start-Script 'UE_Graphs.py' 'EnvGraphs') 'EnvGraphs' }
if ($fail) { Write-Host 'FAIL  см. Saved\Logs\Env*.log'; exit 1 }
Write-Host 'OK    слой окружения импортирован'
exit 0
