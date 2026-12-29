# Замер «до / после» на одном маршруте: город без слоя окружения и со слоем, 1920 x 1080, без VSync. Прогрев и три прохода, по 1-2 минуты на вариант.
#   Tools\Env\Perf.ps1 -Routes Tools\Env\routes_drive.txt [-Env папка] [-Only before|after] [-Skip trees,plants] [-Out Saved\Env\perf]
# -Layers: какой слой сколько стоит — один запуск, группы скрываются по очереди.
# Варианты идут строго по одному: два окна сразу испортили бы замер.
param([Parameter(Mandatory = $true)][string]$Routes, [string]$Env = '', [ValidateSet('both', 'before', 'after')][string]$Only = 'both', [string]$Skip = '', [switch]$Layers, [string]$Out = 'Saved\Env\perf', [string]$Name = '', [string[]]$Extra = @())
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$Out = [IO.Path]::GetFullPath((Join-Path $root $Out)); New-Item -ItemType Directory -Force $Out | Out-Null
$Routes = [IO.Path]::GetFullPath((Join-Path $root $Routes)); $fail = 0
foreach ($side in 'before', 'after') {
    if ($Only -ne 'both' -and $Only -ne $side) { continue }
    $file = Join-Path $Out "$Name$side.csv"
    # Перехода без слоя нет, поэтому строки underpass в замере «до» пропускаются.
    $use = $Routes; if ($side -eq 'before') { $use = Join-Path $Out 'routes_before.txt'; [IO.File]::WriteAllLines($use, @(Get-Content -LiteralPath $Routes | Where-Object { $_ -notmatch '^underpass' })) }
    if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-nosound', '-ObolonPerf', "-PerfOut=`"$file`"", "-PerfRoutes=`"$use`"",
        '-ExecCmds="DisableAllScreenMessages, r.VSync 0"', '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False', "-LOG=Perf_$side.log")
    if ($side -eq 'before') { $list += '-ObolonNoEnv' } elseif ($Env) { $list += "-ObolonEnvDir=`"$([IO.Path]::GetFullPath((Join-Path $root $Env)))`"" }
    if ($Layers) { $list += '-PerfLayers' }
    if ($Extra) { $list += $Extra }   # например -trace=cpu,frame для Unreal Insights
    if ($Skip -and $side -eq 'after') { $list += "-ObolonEnvSkip=$Skip" }
    $p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList $list
    if (-not $p.WaitForExit(420000)) { $p.Kill(); Write-Host "FAIL  $side timeout"; $fail++; continue }
    if (Test-Path -LiteralPath $file) { Write-Host "== $side"; Get-Content -LiteralPath $file } else { Write-Host "FAIL  $side, см. Saved\Logs\Perf_$side.log"; $fail++ }
}
exit $fail
