# Замер скорости боя: улица, стрельба, дробовик, взрывы, круговое меню, оружейная, двор с охраной, уход и возврат, осмотр оружия, дробь в стену, за рулём «Буханки». Около трёх минут.
#   Tools\PerfArms.ps1            в редакторе; отчёт Saved\PerfArms.csv
#   Tools\PerfArms.ps1 -Game      в собранной игре (сначала Tools\Package.ps1)
#   Tools\PerfArms.ps1 -Game -Stage D:\Before   в другой собранной игре, для сравнения
param([switch]$Game, [string]$Out = 'Saved\PerfArms.csv', [string]$Stage = '')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent $PSScriptRoot
$Out = [IO.Path]::GetFullPath((Join-Path $root $Out)); if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out }
$list = @('/Game/Maps/Obolon_Test', '-windowed', '-ResX=1920', '-ResY=1080', '-nosound', '-unattended', '-ObolonSlot=Perf', "-ObolonPerfArms=`"$Out`"",
    '-ExecCmds="DisableAllScreenMessages, r.VSync 0"', '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False')
if ($Game) { $exe = Join-Path $(if ($Stage) { $Stage } else { Join-Path $root 'Saved\StagedBuilds\Windows' }) 'Obolon\Binaries\Win64\Obolon.exe' }
else {
    $engine = $env:UE55
    if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
    if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
    if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
    $exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'; $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", '-game', '-LOG=PerfArms.log') + $list
}
$p = Start-Process $exe -PassThru -ArgumentList $list
if (-not $p.WaitForExit(300000)) { $p.Kill(); Write-Host 'FAIL  не закончил за 5 минут'; exit 1 }
if (-not (Test-Path -LiteralPath $Out)) { Write-Host 'FAIL  отчёта нет'; exit 1 }
Get-Content -LiteralPath $Out -Encoding UTF8
