# Снимки города по списку видов и замер времени кадра. Открывает окно игры 1920 x 1080 на несколько минут.
# Виды по умолчанию: Saved\Stage1Views.txt (их пишет Tools\stage1_views.py). Результат: PNG и perf.csv в папке -Out.
param([Parameter(Mandatory = $true)][string]$Out, [string]$Views = '', [switch]$Rain, [string]$Cells = '', [string]$Env = '', [string]$Extra = '', [string]$Exec = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$Out = [IO.Path]::GetFullPath($Out)
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -Filter *.png | Remove-Item
$list = @("`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-nosound',
    '-ObolonShots', "-ShotDir=`"$Out`"", "-ExecCmds=`"DisableAllScreenMessages, r.VSync 0$(if ($Exec) { ', ' + $Exec })`"", '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False', '-LOG=Shots.log')
if ($Views) { $list += "-Views=`"$([IO.Path]::GetFullPath($Views))`"" }
if ($Rain) { $list += '-ShotRain' }
if ($Cells) { $list += "-ObolonCells=`"$([IO.Path]::GetFullPath($Cells))`"" }
# -Env: другая папка слоя окружения; -Env none: город без слоя. -Extra: прочие ключи игры. -Exec: команды консоли, например 'ShowFlag.Wireframe 1'.
if ($Env -eq 'none') { $list += '-ObolonNoEnv' } elseif ($Env) { $list += "-ObolonEnvDir=`"$([IO.Path]::GetFullPath($Env))`"" }
if ($Extra) { $list += $Extra }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList $list
if (-not $p.WaitForExit(1800000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\Shots.log'; exit 1 }
$n = (Get-ChildItem $Out -Filter *.png).Count
if (-not (Test-Path (Join-Path $Out 'perf.csv')) -or $n -eq 0) { Write-Host "FAIL  нет снимков, см. Saved\Logs\Shots.log"; exit 1 }
Write-Host "OK    снимков $n, замеры: $(Join-Path $Out 'perf.csv')"
exit 0
