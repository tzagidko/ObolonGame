# Обход помещений обычным персонажем без окна: Tools\Interiors\Check.ps1 [-Only T5,Route] [-Render]
# Сценарии Saved\Stage2\Routes\*.txt пишет Tools\Interiors\route.py. Каждый идёт в своём процессе со своим файлом сохранения.
# Файл с окончанием _2 запускается после первого и продолжает его сохранение: это перезапуск игры.
# -Game: в собранной игре (сначала Tools\Package.ps1), а не в редакторе.
# -Render: то же в окне 1920 x 1080 в настоящем времени, строки shot дают снимки в Saved\Stage2\Route.
# -Extra: ещё ключи игры. Другая кнопка действия: -Extra '-RoomsKey=J "-ini:Game:[/Script/Obolon.ObolonInteractionSettings]:+InteractKeys=J"'
param([string[]]$Only = @(), [int]$Jobs = 4, [switch]$Render, [switch]$Game, [int]$Minutes = 6, [string]$Extra = '')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$engine = $env:UE55
if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5' }
if (-not $engine) { $engine = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }
if (-not $engine) { Write-Host 'UE 5.5 not found. Set $env:UE55.'; exit 1 }
$dir = Join-Path $root 'Saved\Stage2\Routes'; $shots = Join-Path $root 'Saved\Stage2\Route'; New-Item -ItemType Directory -Force $shots | Out-Null
$Only = @($Only -split ',' | Where-Object { $_ })
$exe = Join-Path $engine "Engine\Binaries\Win64\UnrealEditor$(if (-not $Render) { '-Cmd' }).exe"; $saves = Join-Path $root 'Saved\SaveGames'
if ($Game) { $exe = Join-Path $root 'Saved\StagedBuilds\Windows\Obolon\Binaries\Win64\Obolon.exe'; $saves = Join-Path $root 'Saved\StagedBuilds\Windows\Obolon\Saved\SaveGames' }
function Start-Walk([string]$name) {
    $slot = 'ObolonTest_' + ($name -replace '_2$', '')
    if ($name -notmatch '_2$') { Get-ChildItem $saves -Filter "$slot.sav" -ErrorAction SilentlyContinue | Remove-Item }
    $out = Join-Path $dir "$name.out"; if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out }
    $list = @(if (-not $Game) { "`"$(Join-Path $root 'Obolon.uproject')`"" }) + @('/Game/Maps/Obolon_Test', '-game', "-ObolonRooms=`"$(Join-Path $dir "$name.txt")`"", "-RoomsOut=`"$out`"", "-ObolonSlot=$slot", '-nosound', '-unattended', '-ObolonNoGuards', "-abslog=`"$(Join-Path $root "Saved\Logs\Rooms_$name.log")`"")
    if ($Render) { $list += @('-windowed', '-ResX=1920', '-ResY=1080', "-RoomsShots=`"$shots`"", '-ExecCmds="DisableAllScreenMessages, r.VSync 0"') } else { $list += @('-nullrhi', '-benchmark', '-fps=60') }
    if ($Extra) { $list += $Extra }
    Start-Process $exe -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $env:TEMP "ObolonRooms_$name.out") -ArgumentList $list
}
$fail = 0
function Read-Walk([string]$name, $p) {
    if (-not $p.WaitForExit($Minutes * 60000)) { $p.Kill(); "FAIL  ${name}: не закончил за $Minutes мин"; $script:fail++; return }
    $f = Join-Path $dir "$name.out"
    if (-not (Test-Path -LiteralPath $f)) { "FAIL  ${name}: нет отчёта, см. Saved\Logs\Rooms_$name.log"; $script:fail++; return }
    $t = Get-Content -LiteralPath $f -Encoding UTF8; "== $name"; $t; if ($t -match '^FAIL' -or -not ($t -match '^ИТОГ')) { $script:fail++ }
}
$all = @(Get-ChildItem $dir -Filter *.txt | ForEach-Object BaseName | Where-Object { $n = $_; -not $Only.Count -or ($Only | Where-Object { $n -like "$_*" }) })
if ($Render) { $Jobs = 1 }
foreach ($round in @($all | Where-Object { $_ -notmatch '_2$' }), @($all | Where-Object { $_ -match '_2$' })) {
    for ($i = 0; $i -lt $round.Count; $i += $Jobs) {
        $run = @($round[$i..([Math]::Min($i + $Jobs, $round.Count) - 1)] | ForEach-Object { , @($_, (Start-Walk $_)); Start-Sleep -Milliseconds 1500 })   # пауза: при одновременном старте движок изредка падает в своём модуле USD
        foreach ($r in $run) { Read-Walk $r[0] $r[1] }
    }
}
if ($fail) { Write-Host "FAIL  сценариев с ошибками: $fail"; exit 1 }
Write-Host 'OK    все сценарии пройдены'
exit 0
