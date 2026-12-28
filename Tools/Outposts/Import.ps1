# Модели, знаки и материалы аванпостов: собирает FBX (Tools\Outposts\meshes.py) и импортирует их в /Game/Obolon/Outposts. Без окна. Перед запуском закройте редактор с этим проектом.
#   Tools\Outposts\Import.ps1                          всё
#   Tools\Outposts\Import.ps1 -Step Meshes -Only Tower   только модели, в имени которых есть слово
param([ValidateSet('All', 'Materials', 'Meshes')][string]$Step = 'All', [string[]]$Only, [switch]$NoBuild)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
if (-not $NoBuild) {
    if ($Step -ne 'Meshes') { & python (Join-Path $PSScriptRoot 'signs.py'); if ($LASTEXITCODE) { exit 1 } }
    if ($Step -ne 'Materials') { & python (Join-Path $PSScriptRoot 'meshes.py') @Only; if ($LASTEXITCODE) { exit 1 } }
}
$env:OBOLON_OUT_STEP = $Step; $env:OBOLON_OUT_ONLY = $Only -join ' '
$log = Join-Path $root 'Saved\Logs\Outposts.log'
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP 'ObolonOutposts.out') -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '-run=pythonscript', "-script=`"$(Join-Path $PSScriptRoot 'UE_Outposts.py')`"", '-unattended', '-nosplash', '-LOG=Outposts.log')
if (-not $p.WaitForExit(1500000)) { $p.Kill(); Write-Host 'Timeout'; exit 1 }
$lines = Select-String -LiteralPath $log -Pattern 'Obolon outposts: |LogPython: Error|error X|Failed to compile Material' -Encoding UTF8 | ForEach-Object { $_.Line -replace '^\[[^]]*\]\[[^]]*\]', '' }
$lines | Select-Object -Unique
$env:OBOLON_OUT_STEP = ''; $env:OBOLON_OUT_ONLY = ''
if ($lines -cmatch 'FAILED|rror|Failed' -or -not ($lines -match 'outposts: ready')) { Write-Host 'FAIL  см. Saved\Logs\Outposts.log'; exit 1 }
Write-Host 'OK    аванпосты импортированы'
exit 0
