# Полная пересборка города: рельеф, дороги, дома, слой окружения, стоянки, ориентиры и все проверки. Около десяти минут.
#   Tools\Rebuild.ps1             всё с самого начала
#   Tools\Rebuild.ps1 -Reuse      рельеф прежний, заново только ячейки
#   Tools\Rebuild.ps1 -Layers     ячейки прежние, заново только слои и проверки
#   Tools\Rebuild.ps1 -Finish    слои уже записаны: только разводка плоскостей, карта и проверки
# Перед запуском закройте игру и редактор. Журналы: Saved\Rebuild.
param([switch]$Reuse, [switch]$Layers, [switch]$Finish)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8; $env:PYTHONIOENCODING = 'utf8'
$root = Split-Path -Parent $PSScriptRoot; $py = Join-Path $root '.venv\Scripts\python.exe'; $log = Join-Path $root 'Saved\Rebuild'
New-Item -ItemType Directory -Force $log | Out-Null
$script:bad = 0
function Start-Step([string]$name, [string]$line) {
    $p = Start-Process $py -PassThru -WindowStyle Hidden -WorkingDirectory $root -ArgumentList $line -RedirectStandardOutput (Join-Path $log "$name.txt") -RedirectStandardError (Join-Path $log "$name.err.txt")
    $null = $p.Handle   # без этого код возврата после выхода не прочитать
    @{ Name = $name; T = Get-Date; P = $p }
}
function Wait-Step($s, [switch]$Needed) {
    $s.P.WaitForExit(); $ok = $s.P.ExitCode -eq 0
    Write-Host ('{0} {1}, {2:n0} с' -f $(if ($ok) { 'OK   ' } else { 'FAIL ' }), $s.Name, ($s.P.ExitTime - $s.T).TotalSeconds)
    if (-not $ok) { $script:bad++; Get-Content -LiteralPath (Join-Path $log "$($s.Name).txt") -Encoding UTF8 -Tail 6; if ($Needed) { exit 1 } }
}
# Земля этапа 3: по ней старые сохранения узнают, насколько поднялся город.
$old = Join-Path $log 'Ground_stage3.bin'
if (-not (Test-Path -LiteralPath $old)) {
    $git = Start-Process git -PassThru -Wait -WindowStyle Hidden -WorkingDirectory $root -ArgumentList 'show 56e2bb1:Content/Obolon/Runtime/Ground.bin' -RedirectStandardOutput $old
    if ($git.ExitCode) { Remove-Item -LiteralPath $old; Write-Host 'FAIL  в репозитории нет коммита 56e2bb1, землю этапа 3 взять неоткуда'; exit 1 }
}
if (-not $Layers -and -not $Finish) {
    if (-not $Reuse) { Wait-Step (Start-Step 'height' 'Tools\height.py') -Needed }
    Wait-Step (Start-Step 'build' "Tools\build.py$(if ($Reuse) { ' --reuse' })") -Needed
}
$plans = Join-Path $root 'Tools\Interiors\outlines.json'; if (-not $Finish -and (Test-Path -LiteralPath $plans)) { Remove-Item -LiteralPath $plans }
$checks = @(Start-Step 'roads' 'Tools\stage3_validate_roads.py --cells Content\Obolon\Cells --out Saved\Rebuild\Roads --jobs 5')
if (-not $Finish) {
Wait-Step (Start-Step 'env' 'Tools\Env\bake.py') -Needed
Wait-Step (Start-Step 'landmarks' 'Tools\Landmarks\bake.py') -Needed
# Слой пишется заново без застав: их ставит поверх отдельный шаг, от новых нетронутых ячеек (SourceArt\Outposts\Base).
$base = Join-Path $root 'SourceArt\Outposts\Base'; if (Test-Path -LiteralPath $base) { Remove-Item -LiteralPath $base -Recurse }
Wait-Step (Start-Step 'outposts' 'Tools\Outposts\outposts.py') -Needed
}
# Вещи, лежащие в одной плоскости, расходятся на 5 мм; затем места карты и сеть для маршрутов — по готовому городу.
Wait-Step (Start-Step 'parting' 'Tools\parting.py') -Needed
# Комнаты — вместе с готовым фасадом: подоконник лежал в одной плоскости с низом проёма и мерцал.
Wait-Step (Start-Step 'rooms' 'Tools\parting.py --rooms') -Needed
Wait-Step (Start-Step 'places' 'Tools\Env\map_places.py') -Needed
Wait-Step (Start-Step 'ways' 'Tools\Env\ways.py') -Needed
# Рельеф и кромки после слоёв: проверка смотрит, какие старые дома игра скрывает, а эти списки пишут слои.
$checks += (Start-Step 'terrain' "Tools\validate_terrain.py --before `"$old`" --jobs 5"), (Start-Step 'stairs' 'Tools\validate_stairs.py'), (Start-Step 'parking' 'Tools\validate_parking.py'), (Start-Step 'buildings' 'Tools\validate_building_elevation.py'), (Start-Step 'saves' "Tools\Terrain\relief_shift.py `"$old`" --check")
$checks += (Start-Step 'layers' 'Tools\validate_models.py --only streets --jobs 5')
foreach ($c in $checks) { Wait-Step $c }
# Комнаты и модели — после остальных: по отдельности им хватает памяти, вместе нет.
Wait-Step (Start-Step 'inside' 'Tools\validate_models.py --only rooms --jobs 5 --out Saved\Terrain\rooms'); Wait-Step (Start-Step 'models' 'Tools\validate_models.py --only models --jobs 5 --out Saved\Terrain\models'); Wait-Step (Start-Step 'sills' 'Tools\Interiors\pierced.py')
if ($script:bad) { Write-Host "ИТОГ  не прошло шагов: $script:bad, журналы в Saved\Rebuild"; exit 1 }
Write-Host 'ИТОГ  город пересобран, все проверки пройдены'
