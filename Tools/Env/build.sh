#!/bin/sh
# Сборка модуля для проверок из Git Bash. Код возврата — код сборки, чтобы следующая команда не шла на старой DLL.
cd "$(dirname "$0")/../.." || exit 1
ue=${UE55:-$(powershell.exe -NoProfile -Command "\$a = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).'5.5'; if (-not \$a) { \$a = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.5' -ErrorAction SilentlyContinue).InstalledDirectory }; \$a" | tr -d '\r')}
[ -n "$ue" ] || { echo 'UE 5.5 not found. Set $UE55.'; exit 1; }
# Защита сборщика от Live Coding смотрит на движок, а не на проект: открытый редактор другой копии проекта мешал бы сборке этой.
# Ключи сборщика можно добавить. -ForceUnity склеивает только файлы без правок: изменённые сборщик узнаёт по git и собирает отдельно.
# Как у того, кто только что скачал проект, получится после коммита или в копии Source, Config и Obolon.uproject вне git.
# Если в редакторе открыта именно эта папка, ключ не ставится и сборка честно откажется.
live=
if ! powershell.exe -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name like 'UnrealEditor%'\" | ForEach-Object CommandLine" | tr '\\' / | grep -qiF "$(pwd -W)/"; then live=-NoHotReloadFromIDE; fi
out=$("$(cygpath -u "$ue")/Engine/Build/BatchFiles/Build.bat" ObolonEditor Win64 Development -Project="$(pwd -W)/Obolon.uproject" -WaitMutex $live "$@" 2>&1); code=$?
echo "$out" | grep -E "error|warning C|Total exec|Result|up to date"
exit $code
