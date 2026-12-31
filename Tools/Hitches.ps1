# Рывки в собранной игре: герой сам идёт от дома через рынок и заставу до набережной, а игра пишет каждый долгий кадр — где, сколько, что грузилось.
#   Tools\Hitches.ps1                          весь маршрут, около десяти минут, часы идут; отчёт Saved\Hitches\route.csv
#   Tools\Hitches.ps1 -Legs Home,Market        только часть: Home, Yard, Market, OP1, River
#   Tools\Hitches.ps1 -Name nosky -Cut sky,capture -Exec 'r.LocalExposure 0'   сравнение: без купола, съёмки света неба, луны (moon), туши (ink)
#   Tools\Hitches.ps1 -Editor                  в редакторе, без сборки: только чтобы проверить сам маршрут, числа там хуже
# Перед замером нужна сборка: Tools\Package.ps1 -Only Build. Описание: Docs\Tests\CombatTests.md.
param([string[]]$Legs = @(), [string]$Name = 'route', [string[]]$Cut = @(), [string]$Exec = '', [switch]$Still, [switch]$Editor, [double]$Over = 16.7, [string[]]$Extra = @())
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent $PSScriptRoot; $dir = Join-Path $root 'Saved\Hitches'; New-Item -ItemType Directory -Force $dir | Out-Null
$file = Join-Path $dir "$Name.csv"; if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
$do = 'DisableAllScreenMessages, r.VSync 0'; if ($Exec) { $do += ", $Exec" }
$list = @('/Game/Maps/Obolon_Test', '-windowed', '-ResX=1920', '-ResY=1080', '-unattended', '-ObolonSlot=Perf', '-ObolonRoute', "-ObolonHitches=`"$file`"", "-HitchOver=$($Over.ToString([Globalization.CultureInfo]::InvariantCulture))",
    "-abslog=`"$(Join-Path $dir "$Name.log")`"", "-ExecCmds=`"$do`"", '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False')
if (-not $Still) { $list += '-ObolonClock' }
if ($Legs) { $list += "-RouteLegs=$($Legs -join ',')" }
if ($Cut) { $list += "-RouteCut=$($Cut -join ',')" }
$list += $Extra
if ($Editor) {
    $engine = $env:UE55
    if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
    if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
    $exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'; $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", '-game') + $list
} else { $exe = Join-Path $root 'Saved\StagedBuilds\Windows\Obolon\Binaries\Win64\Obolon.exe' }
if (-not (Test-Path -LiteralPath $exe)) { Write-Host 'FAIL  сборки нет, сначала Tools\Package.ps1 -Only Build'; exit 1 }
$p = Start-Process $exe -PassThru -ArgumentList $list
if (-not $p.WaitForExit(1500000)) { $p.Kill(); Write-Host 'FAIL  не закончил за 25 минут'; exit 1 }
if (-not (Test-Path -LiteralPath $file)) { Write-Host "FAIL  отчёта нет, см. Saved\Hitches\$Name.log"; exit 1 }
Get-Content -LiteralPath $file -Encoding UTF8 | ForEach-Object { if ($_.Length -gt 260) { $_.Substring(0, 260) } else { $_ } }
