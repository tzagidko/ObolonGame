# Сборка игры (Win64, Development) в Saved\StagedBuilds\Windows и её проверка. Перед запуском закройте редактор с этим проектом.
#   Tools\Package.ps1               собрать и проверить
#   Tools\Package.ps1 -Only Check   проверить готовую сборку; отчёт Saved\PackageCheck.txt, кадры Saved\PackageShots
# Проверка идёт в самой сборке, без редактора: все маршруты перехода, уход и возврат, полный обход карты, дальняя поездка, снимки.
param([ValidateSet('All', 'Build', 'Check')][string]$Only = 'All', [string]$Views = '', [string]$Drive = '', [int]$Jobs = 4)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent $PSScriptRoot
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$stage = Join-Path $root 'Saved\StagedBuilds\Windows'; $exe = Join-Path $stage 'Obolon\Binaries\Win64\Obolon.exe'
if ($Only -ne 'Check') {
    $log = Join-Path $root 'Saved\Logs\Package.txt'
    & (Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat') BuildCookRun "-project=$(Join-Path $root 'Obolon.uproject')" -noP4 -utf8output -unattended -platform=Win64 -clientconfig=Development -nocompileeditor -skipbuildeditor -build -cook -stage -pak -map=/Game/Maps/Obolon_Test | Out-File -LiteralPath $log -Encoding utf8
    if ($LASTEXITCODE -or -not (Test-Path -LiteralPath $exe)) { Write-Host "FAIL  сборка не получилась, см. $log"; Get-Content -LiteralPath $log -Tail 12; exit 1 }
    $size = (Get-ChildItem -LiteralPath $stage -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
    Write-Host ("OK    сборка готова, {0:n0} МБ: {1}" -f $size, $stage)
}
if ($Only -eq 'Build') { exit 0 }
if (-not (Test-Path -LiteralPath $exe)) { Write-Host 'FAIL  сборки нет, сначала Tools\Package.ps1 -Only Build'; exit 1 }
$tmp = Join-Path $root 'Saved\PackageCheck'; New-Item -ItemType Directory -Force $tmp | Out-Null; Get-ChildItem $tmp -File | Remove-Item
$text = @("Сборка: $exe, $((Get-Item -LiteralPath $exe).LastWriteTime.ToString('yyyy-MM-dd HH:mm'))")
function Start-Game([string]$name, [string[]]$more) {
    $list = @('/Game/Maps/Obolon_Test', '-nosound', '-unattended', "-abslog=`"$(Join-Path $tmp "$name.log")`"") + $more
    @{ Name = $name; P = Start-Process $exe -PassThru -ArgumentList $list }
}
# Без окна: персонаж проходит маршруты, уходит и возвращается, обходит все 243 ячейки.
$quiet = @('-ObolonPass', '-nullrhi', '-benchmark', '-fps=60'); $run = @()
function Wait-Slot { while (@($run | Where-Object { -not $_.P.HasExited }).Count -ge $Jobs) { Start-Sleep 1 } }   # каждой игре нужно около 3,5 ГБ памяти
for ($i = 0; $i -lt 4; $i++) { Wait-Slot; $run += Start-Game "walk$i" ($quiet + "-PassPart=$i/4" + "-PassOut=`"$(Join-Path $tmp "walk$i.txt")`"") }
Wait-Slot; $run += Start-Game 'cycles' ($quiet + '-PassCycles' + "-PassState=`"$(Join-Path $tmp 'state.txt')`"" + "-PassOut=`"$(Join-Path $tmp 'cycles.txt')`"")
Wait-Slot; $run += Start-Game 'map' ($quiet + '-ObolonEnvWide' + "-PassMap=`"$(Join-Path $tmp 'map')`"" + "-PassOut=`"$(Join-Path $tmp 'map.txt')`"")
foreach ($r in $run) {
    if (-not $r.P.WaitForExit(420000)) { $r.P.Kill(); $text += "FAIL  $($r.Name): не закончил за 7 минут"; continue }
    $f = Join-Path $tmp "$($r.Name).txt"
    if (Test-Path -LiteralPath $f) { $text += Get-Content -LiteralPath $f -Encoding UTF8 | Where-Object { $_ -notmatch '^ИТОГ' } } else { $text += "FAIL  $($r.Name): нет отчёта, см. Saved\PackageCheck\$($r.Name).log" }
}
# С окном: снимки и поездка, по одному.
$window = @('-windowed', '-ResX=1920', '-ResY=1080', '-ExecCmds="DisableAllScreenMessages, r.VSync 0"', '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False')
if ($Views) {
    $shots = Join-Path $root 'Saved\PackageShots'; New-Item -ItemType Directory -Force $shots | Out-Null; Get-ChildItem $shots -File | Remove-Item
    $r = Start-Game 'shots' ($window + '-ObolonShots' + "-ShotDir=`"$shots`"" + "-Views=`"$([IO.Path]::GetFullPath((Join-Path $root $Views)))`"")
    if (-not $r.P.WaitForExit(600000)) { $r.P.Kill() }
    $want = @(Get-Content -LiteralPath (Join-Path $root $Views) | Where-Object { $_.Trim() }).Count; $n = @(Get-ChildItem $shots -Filter *.png).Count
    $text += $(if ($n -eq $want) { 'OK    ' } else { 'FAIL  ' }) + "снимков из сборки $n из $want"
}
if ($Drive) {
    $csv = Join-Path $tmp 'drive.csv'
    $r = Start-Game 'drive' ($window + '-ObolonPerf' + "-PerfOut=`"$csv`"" + "-PerfRoutes=`"$([IO.Path]::GetFullPath((Join-Path $root $Drive)))`"")
    if (-not $r.P.WaitForExit(420000)) { $r.P.Kill() }
    if (Test-Path -LiteralPath $csv) { $text += 'OK    дальний маршрут пройден'; $text += Get-Content -LiteralPath $csv | ForEach-Object { "INFO  $_" } } else { $text += 'FAIL  дальний маршрут: нет замера' }
}
$bad = 0; foreach ($log in Get-ChildItem $tmp -Filter *.log) { $lost = @(Select-String -LiteralPath $log.FullName -Pattern "Failed to load '?/|Failed to find object|Fatal error|LogStreaming: Error" | Select-Object -First 5); $bad += $lost.Count; foreach ($l in $lost) { $text += "INFO  $($log.BaseName): $($l.Line)" } }
$text += $(if ($bad) { 'FAIL  ' } else { 'OK    ' }) + "в журналах сборки сообщений о потерянных ассетах и сбоях: $bad"
$fails = @($text -match '^FAIL').Count; $text += "ИТОГ  проверок $(@($text -match '^(OK|FAIL)').Count), ошибок $fails"
[IO.File]::WriteAllLines((Join-Path $root 'Saved\PackageCheck.txt'), $text, (New-Object Text.UTF8Encoding($false)))
$text
if ($fails) { exit 1 }
exit 0
