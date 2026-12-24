# Снимает всадника на самокате и лошади в окне игры. Результат: Saved\RiderShots
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe') -PassThru -ArgumentList @(
    "`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-ObolonRiderShots', '-windowed', '-ResX=1280', '-ResY=720',
    '-nosound', '-unattended', '-benchmark', '-fps=60', '-ObolonSlot=Probe', '-LOG=RiderShots.log')
if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host 'Timeout. See Saved\Logs\RiderShots.log'; exit 1 }
Get-ChildItem (Join-Path $root 'Saved\RiderShots') -Filter *.png | Select-Object Name, Length
