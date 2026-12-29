# Люди аванпостов: собирает модели (Tools\NPC\npc_build.py) и импортирует их в /Game/Obolon/NPC. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\NPC\Import.ps1                  всё
#   Tools\NPC\Import.ps1 -Step Data -Reset   записать описания DA_NPC_* и цвета одежды из UE_NPC.py поверх изменённых в редакторе
#   Tools\NPC\Import.ps1 -Step Faces   таблица мимики DT_Faces из faces.json; с -Reset — поверх изменённой в редакторе
#   Tools\NPC\Import.ps1 -Step Voices   голоса из SourceArt\NPC\Voices (см. voices.py) и сигналы игроку; описания DA_NPC_* получают только голоса
param([ValidateSet('All', 'Materials', 'Meshes', 'Data', 'Voices', 'Faces')][string]$Step = 'All', [switch]$Reset, [switch]$NoBuild)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
if ($Step -in 'All', 'Voices' -and -not $NoBuild) { & python (Join-Path $PSScriptRoot 'voices.py'); if ($LASTEXITCODE) { exit 1 } }
if ($Step -notin 'Data', 'Voices', 'Faces' -and -not $NoBuild) { & python -I (Join-Path $PSScriptRoot 'npc_build.py'); if ($LASTEXITCODE) { exit 1 } }
$env:OBOLON_NPC_STEP = $Step; $env:OBOLON_NPC_RESET = [string][int][bool]$Reset
$log = Join-Path $root 'Saved\Logs\Npc.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonNpc.out') -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $PSScriptRoot 'UE_NPC.py')`"", '-unattended', '-nosplash', '-LOG=Npc.log')
if (-not $p.WaitForExit(1500000)) { $p.Kill(); Write-Host 'Timeout'; exit 1 }
$lines = Select-String -LiteralPath $log -Pattern 'Obolon npc: |LogPython: Error|error X|Failed to compile Material' -Encoding UTF8 | ForEach-Object { $_.Line -replace '^\[[^]]*\]\[[^]]*\]', '' }
$lines | Select-Object -Unique
$env:OBOLON_NPC_STEP = ''; $env:OBOLON_NPC_RESET = ''
if ($lines -cmatch 'FAILED|rror|Failed' -or -not ($lines -match 'npc: ready')) { Write-Host 'FAIL  см. Saved\Logs\Npc.log'; exit 1 }
Write-Host 'OK    люди импортированы'
exit 0
