# Проверка слоя окружения без окна: проходимость перехода, выгрузка и возврат ячеек, одинаковый состав после перезапуска.
#   Tools\Env\Check.ps1                       всё, около минуты; отчёт Saved\EnvCheck.txt
#   Tools\Env\Check.ps1 -Env папка -Only Walk
#   Tools\Env\Check.ps1 -Only Map            все 243 ячейки, два обхода: дубликаты, запретные места, совпадение с исходными координатами
# Маршруты делятся на несколько процессов: проверок столько же, время меньше.
param([string]$Env = '', [ValidateSet('All', 'Walk', 'State', 'Map')][string]$Only = 'All', [int]$Jobs = 6, [string]$Out = 'Saved\EnvCheck.txt')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$tmp = Join-Path $root $(if ($Only -eq 'Map') { 'Saved\EnvMapCheck' } else { 'Saved\EnvCheck' })   # разные папки: журнал охвата (coverage.py) читает файлы проверки карты
New-Item -ItemType Directory -Force $tmp | Out-Null
Get-ChildItem $tmp -Filter *.txt | Remove-Item
$layer = if ($Env) { "-ObolonEnvDir=`"$([IO.Path]::GetFullPath($Env))`"" } else { '' }
# Каждому движку нужно около 3 ГБ. Сколько их идёт разом, решает свободная память: если её не хватит, упадут все.
$free = (Get-CimInstance Win32_OperatingSystem).FreeVirtualMemory / 1MB
$atOnce = [Math]::Max(2, [Math]::Min(12, [int][Math]::Floor(($free - 4) / 3)))
$going = New-Object Collections.ArrayList
function Start-Pass([string]$name, [string[]]$more) {
    while (@($going | Where-Object { -not $_.HasExited }).Count -ge $atOnce) { Start-Sleep -Milliseconds 300 }
    $list = @("`"$(Join-Path $root 'Obolon.uproject')`"", '/Game/Maps/Obolon_Test', '-game', '-ObolonPass', "-PassOut=`"$(Join-Path $tmp "$name.txt")`"", '-nullrhi', '-nosound', '-unattended', '-benchmark', '-fps=60', "-LOG=EnvPass_$name.log") + $more
    if ($layer) { $list += $layer }
    $p = Start-Process (Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "ObolonPass_$name.out") -ArgumentList $list
    [void]$going.Add($p)
    @{ Name = $name; More = $more; P = $p }
}
# Движок изредка падает ещё до загрузки карты, когда стартует сразу много процессов. Такой запуск повторяется один раз, и это видно в отчёте. Падение в игре остаётся ошибкой.
function Repeat-Lost($run, [int]$ms) {
    for ($i = 0; $i -lt $run.Count; $i++) {
        $r = $run[$i]; if (-not $r.P.WaitForExit($ms)) { continue }
        $log = Join-Path $root "Saved\Logs\EnvPass_$($r.Name).log"
        if ((Test-Path -LiteralPath (Join-Path $tmp "$($r.Name).txt")) -or -not (Test-Path -LiteralPath $log) -or (Select-String -LiteralPath $log -Pattern 'LogLoad: LoadMap' -Quiet)) { continue }
        $run[$i] = Start-Pass $r.Name $r.More; "INFO  $($r.Name): движок упал до загрузки карты, запуск повторён"
    }
}
if ($Only -eq 'Map') {   # вся карта: два независимых обхода в разном порядке, сверку делает audit.py
    $run = @(); $half = [Math]::Max(1, [int]($Jobs / 2))
    foreach ($g in 'a', 'b') { for ($i = 0; $i -lt $half; $i++) { $run += Start-Pass "map_$g$i" (@("-PassMap=`"$(Join-Path $tmp "map_$g$i")`"", "-PassPart=$i/$half", '-ObolonEnvWide') + $(if ($g -eq 'b') { '-PassReverse' } else { @() })) } }
    Repeat-Lost $run 420000
    foreach ($r in $run) { if (-not $r.P.WaitForExit(420000)) { $r.P.Kill(); Write-Host "FAIL  $($r.Name): не закончил за 7 минут" } }
    & (Join-Path $root '.venv\Scripts\python.exe') (Join-Path $PSScriptRoot 'audit.py') $tmp $(if ($Env) { [IO.Path]::GetFullPath($Env) } else { Join-Path $root 'Content\Obolon\Environment' })
    exit $LASTEXITCODE
}
$run = @()
if ($Only -ne 'State') {
    for ($i = 0; $i -lt $Jobs; $i++) { $run += Start-Pass "walk$i" @("-PassPart=$i/$Jobs") }
    $run += Start-Pass 'bare' @('-PassMode=over', '-ObolonNoEnv')   # та же дорога без слоя
}
if ($Only -ne 'Walk') {
    $run += Start-Pass 'cycles' @('-PassCycles', "-PassState=`"$(Join-Path $tmp 'state_a.txt')`"")
    $run += Start-Pass 'again' @("-PassState=`"$(Join-Path $tmp 'state_b.txt')`"")
}
$text = @(); $bad = 0
$text += Repeat-Lost $run 240000
foreach ($r in $run) {
    if (-not $r.P.WaitForExit(240000)) { $r.P.Kill(); $text += "FAIL  $($r.Name): не закончил за 4 минуты"; $bad++; continue }
    $f = Join-Path $tmp "$($r.Name).txt"
    if ($r.Name -eq 'bare') { continue }
    if (Test-Path -LiteralPath $f) { $text += Get-Content -LiteralPath $f -Encoding UTF8 | Where-Object { $_ -notmatch '^ИТОГ' } } else { $text += "FAIL  $($r.Name): нет отчёта, см. Saved\Logs\EnvPass_$($r.Name).log"; $bad++ }
}
if ($Only -ne 'State') {
    $bare = @(Get-Content -LiteralPath (Join-Path $tmp 'bare.txt') -Encoding UTF8 | Where-Object { $_ -match '\[over\]' } | Sort-Object)
    $now = @($text | Where-Object { $_ -match '\[over\]' } | Sort-Object)
    # Проходы, которые удавались и без слоя, обязаны совпасть до сантиметра. Там, где раньше мешали схематичные знаки перехода на газоне, теперь должно быть свободно.
    $kept = @($bare | Where-Object { $_ -match '^OK' }); $freed = @($bare | Where-Object { $_ -match '^FAIL' } | ForEach-Object { ($_ -split ' +')[1] })
    $diff = @($kept | Where-Object { $now -cnotcontains $_ }).Count; $shut = @($freed | Where-Object { $n = $_; -not ($now | Where-Object { $_ -match '^OK' -and ($_ -split ' +')[1] -eq $n }) }).Count
    $same = $bare.Count -gt 0 -and -not $diff -and -not $shut
    $text += $(if ($same) { 'OK    ' } else { 'FAIL  ' }) + "дорога над переходами: $($kept.Count) проходов совпали с исходным городом до сантиметра ($diff расхождений), $($freed.Count) раньше упирались в схематичные знаки ($shut закрыты до сих пор)"
}
if ($Only -ne 'Walk') {
    $a = Join-Path $tmp 'state_a.txt'; $b = Join-Path $tmp 'state_b.txt'
    $same = (Test-Path $a) -and (Test-Path $b) -and ((Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash)
    $text += $(if ($same) { 'OK    ' } else { 'FAIL  ' }) + "два независимых запуска дали $(if ($same) { 'одинаковый' } else { 'разный' }) состав слоя у станции"
}
$bad = @($text -match '^FAIL').Count
$text += "ИТОГ  проверок $($text.Count), ошибок $bad"
$file = if ([IO.Path]::IsPathRooted($Out)) { $Out } else { Join-Path $root $Out }
[IO.File]::WriteAllLines($file, $text, (New-Object Text.UTF8Encoding($false)))
$text
if ($bad) { exit 1 }
exit 0
