# Проверяет район Obolon_District без открытия окна и параллельно играет ботами.
# Проверки: пути ИИ по NavMesh, помещения, маршрут по крышам, укрытия стрельбой, видимость башни, проезд машины, граница.
# Боты: всего -Minutes минут игрового времени, поделённых между -Bots ботами (идут одновременно, у каждого свой порядок).
# Результат: Saved\DistrictProbe.txt и Saved\DistrictPlay.txt
param([int]$Minutes = 20, [int]$Bots = 2)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $root 'Obolon.uproject'

function Start-Probe([string]$Name, [string[]]$Extra) {
    $out = Join-Path $root "Saved\$Name.txt"
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out }
    $args = @("`"$project`"", '/Game/Maps/Obolon_District', '-game', '-ObolonProbe', '-nullrhi', '-nosound', '-unattended', '-benchmark', '-fps=60', "-LOG=$Name.log") + $Extra
    Start-Process $exe -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "$Name.out") -ArgumentList $args
}

$runs = @([pscustomobject]@{ Name = 'DistrictProbe'; Process = (Start-Probe 'DistrictProbe' @()) })
$seconds = [int]($Minutes * 60 / [math]::Max(1, $Bots))
for ($i = 1; $i -le $Bots; $i++) {
    $runs += [pscustomobject]@{ Name = "DistrictPlay_$i"; Process = (Start-Probe "DistrictPlay_$i" @("-DistrictPlay=$seconds", "-Seed=$i")) }
}
$deadline = (Get-Date).AddMinutes(15)
foreach ($r in $runs) {
    $left = [int][math]::Max(1, ($deadline - (Get-Date)).TotalMilliseconds)
    if (-not $r.Process.WaitForExit($left)) { $r.Process.Kill(); Write-Host "Timeout: $($r.Name). See Saved\Logs\$($r.Name).log" }
}

$failed = $false
$play = @()
foreach ($r in $runs) {
    $out = Join-Path $root "Saved\$($r.Name).txt"
    if (-not (Test-Path -LiteralPath $out)) { Write-Host "No result: $($r.Name). See Saved\Logs\$($r.Name).log"; $failed = $true; continue }
    $text = @(Get-Content -LiteralPath $out -Encoding UTF8)
    if ($r.Name -eq 'DistrictProbe') { $text } else { $play += $text; Remove-Item -LiteralPath $out }
    if ($text -match '^FAIL') { $failed = $true }
}
if ($play) {
    $play | Set-Content -LiteralPath (Join-Path $root 'Saved\DistrictPlay.txt') -Encoding UTF8
    ''
    $play
}
if ($failed) { exit 1 }
