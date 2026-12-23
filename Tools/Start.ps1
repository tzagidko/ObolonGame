# Obolon: проверка окружения, сборка C++ модуля и запуск Unreal Editor 5.5.
# Запускается из Start_Obolon.bat. Параметры: -Clean (удалить Binaries и Intermediate), -NoLaunch.
param([switch]$Clean, [switch]$NoLaunch)
$ErrorActionPreference = 'Stop'

$Root     = Split-Path -Parent $PSScriptRoot
$Project  = Join-Path $Root 'Obolon.uproject'
$VsConfig = Join-Path $Root '.vsconfig'
$LogDir   = Join-Path $Root 'Saved\Logs'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$BuildLog = Join-Path $LogDir 'ObolonBuild.log'

function Step([string]$m) { Write-Host ''; Write-Host $m -ForegroundColor Cyan }
function Ok([string]$m)   { Write-Host "   OK  $m" -ForegroundColor Green }
function Warn([string]$m) { Write-Host "   !   $m" -ForegroundColor Yellow }
function Fail([string]$m) { Write-Host ''; Write-Host "ОШИБКА: $m" -ForegroundColor Red; exit 1 }
function Ask([string]$m)  { $a = Read-Host "$m [Y/N]"; return ($a -match '^(y|д)') }

Write-Host '=== Оболонь • запуск проекта UE 5.5 ===' -ForegroundColor White

# ---------------------------------------------------------------- 1. Папка
Step '1/4  Папка проекта'
if (-not (Test-Path -LiteralPath $Project)) { Fail "Не найден $Project. Распакуйте архив целиком." }
foreach ($f in @('Source\Obolon\Obolon.cpp', 'Content\Obolon\Runtime\Ground.bin', 'Content\Obolon\Cells')) {
    if (-not (Test-Path -LiteralPath (Join-Path $Root $f))) { Fail "Нет $f. Архив распакован не полностью." }
}
if ($Root -match '[^\x00-\x7F]') { Warn "В пути есть кириллица или другие не-латинские символы: $Root"; Warn 'Сборка C++ с таким путём часто падает. Перенесите папку, например в D:\Obolon.' }
if ($Root.Length -gt 60)         { Warn "Длинный путь ($($Root.Length) символов). Лучше короткий, например D:\Obolon." }
if ($Root -match 'OneDrive')     { Warn 'Проект лежит в OneDrive. Синхронизация блокирует файлы во время сборки. Лучше перенести.' }
if (Get-Process -Name 'UnrealEditor' -ErrorAction SilentlyContinue) {
    Warn 'Unreal Editor уже открыт. Закройте его, иначе Live Coding не даст собрать модуль.'
}
Ok $Root

# ---------------------------------------------------------------- 2. Движок
Step '2/4  Unreal Engine 5.5'
$candidates = New-Object System.Collections.Generic.List[string]
if ($env:UE55) { $candidates.Add($env:UE55) }
$dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
if (Test-Path -LiteralPath $dat) {
    try {
        $json = Get-Content -LiteralPath $dat -Raw | ConvertFrom-Json
        foreach ($e in $json.InstallationList) {
            if ($e.AppName -eq 'UE_5.5' -and $e.InstallLocation) { $candidates.Add([string]$e.InstallLocation) }
        }
    } catch { }
}
foreach ($key in @('HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5', 'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\5.5')) {
    $p = Get-ItemProperty -LiteralPath $key -Name InstalledDirectory -ErrorAction SilentlyContinue
    if ($p -and $p.InstalledDirectory) { $candidates.Add([string]$p.InstalledDirectory) }
}
# Движок, установленный в папку пользователя, регистрируется только здесь.
$builds = Get-ItemProperty -LiteralPath 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -Name '5.5' -ErrorAction SilentlyContinue
if ($builds -and $builds.'5.5') { $candidates.Add([string]$builds.'5.5') }
$candidates.Add((Join-Path $env:USERPROFILE 'Epic Games\UE_5.5'))
$candidates.Add((Join-Path $env:ProgramFiles 'Epic Games\UE_5.5'))
foreach ($drive in (Get-PSDrive -PSProvider FileSystem -ErrorAction SilentlyContinue)) {
    $candidates.Add((Join-Path $drive.Root 'Epic Games\UE_5.5'))
    $candidates.Add((Join-Path $drive.Root 'Program Files\Epic Games\UE_5.5'))
}

$Engine = $null
foreach ($c in ($candidates | Select-Object -Unique)) {
    if ((Test-Path -LiteralPath (Join-Path $c 'Engine\Build\BatchFiles\Build.bat')) -and
        (Test-Path -LiteralPath (Join-Path $c 'Engine\Binaries\Win64\UnrealEditor.exe'))) { $Engine = $c; break }
}
if (-not $Engine) {
    Fail ('Unreal Engine 5.5 не найден. Установите его в Epic Games Launcher (Unreal Engine -> Library -> 5.5.4) ' +
          'или укажите папку вручную: в PowerShell выполните  $env:UE55=''D:\Epic\UE_5.5''  и запустите Start_Obolon.bat из того же окна.')
}
$verFile = Join-Path $Engine 'Engine\Build\Build.version'
$verText = '5.5.?'
try {
    $v = Get-Content -LiteralPath $verFile -Raw | ConvertFrom-Json
    $verText = "$($v.MajorVersion).$($v.MinorVersion).$($v.PatchVersion)"
    if ($v.MajorVersion -ne 5 -or $v.MinorVersion -ne 5) { Fail "В $Engine установлен UE $verText, а нужен 5.5." }
    if ($v.PatchVersion -lt 4) { Warn "UE $verText. Проект рассчитан на 5.5.4, обновите движок в лаунчере." }
} catch { Warn 'Не удалось прочитать Build.version, продолжаю.' }
Ok "UE $verText  ($Engine)"

# ---------------------------------------------------------------- 3. Visual Studio
Step '3/4  Visual Studio 2022 с C++'
$installer = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer'
$vswhere   = Join-Path $installer 'vswhere.exe'
$vsAny = $null; $vsCpp = $null
if (Test-Path -LiteralPath $vswhere) {
    $vsAny = & $vswhere -latest -products * -version '[17.0,18.0)' -property installationPath | Select-Object -First 1
    $vsCpp = & $vswhere -latest -products * -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
}

$toolsOk = $false
if ($vsCpp) {
    $msvcRoot = Join-Path $vsCpp 'VC\Tools\MSVC'
    $tools = @(Get-ChildItem -LiteralPath $msvcRoot -Directory -ErrorAction SilentlyContinue | ForEach-Object { $_.Name })
    $good = @($tools | Where-Object {
        $ver = $null
        [version]::TryParse($_, [ref]$ver) -and $ver -ge [version]'14.38' -and -not $_.StartsWith('14.40.')
    })
    if ($good.Count -gt 0) { $toolsOk = $true; Ok "$vsCpp  (MSVC $($good -join ', '))" }
    else { Warn "Найдены только MSVC $($tools -join ', '). UE 5.5 нужен 14.38 или новее (14.40 движок отвергает)." }
}

$sdkInc = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Include'
$sdks = @(Get-ChildItem -LiteralPath $sdkInc -Directory -ErrorAction SilentlyContinue | Where-Object {
    $ver = $null
    [version]::TryParse($_.Name, [ref]$ver) -and $ver -ge [version]'10.0.19041.0' -and
    (Test-Path -LiteralPath (Join-Path $_.FullName 'um\windows.h'))
} | ForEach-Object { $_.Name })
if ($sdks.Count -gt 0) { Ok "Windows SDK $($sdks -join ', ')" } else { Warn 'Не найден Windows SDK 10.0.19041 или новее.' }

if (-not $toolsOk -or $sdks.Count -eq 0) {
    Write-Host ''
    Write-Host 'Для сборки C++ проекта UE 5.5 нужны Visual Studio 2022 (Community или Build Tools) и компоненты:' -ForegroundColor Yellow
    Write-Host '  • Разработка игр на C++ (Game development with C++)'
    Write-Host '  • MSVC v143 - VS 2022 C++ x64/x86 build tools (v14.38-17.8)'
    Write-Host '  • Windows 11 SDK (10.0.22621)'
    Write-Host "Список уже записан в $VsConfig - его можно импортировать в установщике (Ещё -> Импорт конфигурации)."
    $setup = Join-Path $installer 'setup.exe'
    if ($vsAny -and (Test-Path -LiteralPath $setup)) {
        if (Ask 'Открыть Visual Studio Installer и добавить нужные компоненты сейчас?') {
            Start-Process -FilePath $setup -ArgumentList @('modify', '--installPath', "`"$vsAny`"", '--config', "`"$VsConfig`"") -Wait
            Write-Host 'После установки снова запустите Start_Obolon.bat.' -ForegroundColor Cyan
        }
    } else {
        Write-Host 'Visual Studio 2022 не найдена. VS 2026 движок 5.5 не поддерживает - нужна именно 2022.' -ForegroundColor Yellow
        if (Ask 'Открыть страницу загрузки Visual Studio 2022 Community?') {
            Start-Process 'https://visualstudio.microsoft.com/vs/older-downloads/'
        }
    }
    Fail 'Не хватает компонентов для сборки. Установите их и запустите Start_Obolon.bat ещё раз.'
}

# ---------------------------------------------------------------- 4. Сборка
Step '4/4  Сборка модуля Obolon (первый раз 2-10 минут)'
if ($Clean) {
    foreach ($d in @('Binaries', 'Intermediate')) {
        $p = Join-Path $Root $d
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force; Ok "удалено $d" }
    }
}
# Пути передаются через переменные окружения: так cmd.exe не ломает кавычки и кириллицу.
$env:OB_BUILD_BAT = Join-Path $Engine 'Engine\Build\BatchFiles\Build.bat'
$env:OB_PROJECT   = $Project
$ErrorActionPreference = 'Continue'
& cmd.exe /d /c 'call "%OB_BUILD_BAT%" ObolonEditor Win64 Development "-Project=%OB_PROJECT%" -WaitMutex -NoHotReloadFromIDE' 2>&1 |
    ForEach-Object { "$_" } | Tee-Object -FilePath $BuildLog
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'

if ($code -ne 0) {
    Write-Host ''
    Write-Host "Сборка завершилась с кодом $code. Первые строки с ошибками:" -ForegroundColor Red
    Get-Content -LiteralPath $BuildLog | Select-String -Pattern 'error|ошибк' | Select-Object -First 25 |
        ForEach-Object { Write-Host "   $($_.Line)" -ForegroundColor Red }
    $all = Get-Content -LiteralPath $BuildLog -Raw
    Write-Host ''
    if ($all -match 'Live Coding')                      { Warn 'Закройте Unreal Editor и повторите.' }
    if ($all -match 'preferred version|toolchain')      { Warn 'Поставьте компонент MSVC v14.38-17.8 в Visual Studio Installer (Отдельные компоненты).' }
    if ($all -match 'Windows SDK')                      { Warn 'Поставьте Windows 11 SDK 10.0.22621 в Visual Studio Installer.' }
    if ($all -match 'Unable to find|cannot find|not find') { Warn 'Проверьте, что UE 5.5 и Visual Studio 2022 установлены полностью.' }
    Write-Host "Полный лог: $BuildLog"
    Write-Host "Лог UnrealBuildTool: $(Join-Path $env:LOCALAPPDATA 'UnrealBuildTool\Log.txt')"
    Write-Host 'Можно попробовать чистую пересборку: Start_Obolon_Clean.bat'
    exit 1
}
Ok 'Obolon собран'

if ($NoLaunch) { exit 0 }
$editor = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor.exe'
Start-Process -FilePath $editor -ArgumentList @("`"$Project`"", '-log')
Write-Host ''
Write-Host 'Редактор запускается. Первый старт долгий: компиляция шейдеров 10-30 минут.' -ForegroundColor Green
Write-Host 'Материалы и карта /Game/Maps/Obolon_Test создадутся сами. Когда карта откроется - Play (Alt+P) и клик в окно игры.'
exit 0
