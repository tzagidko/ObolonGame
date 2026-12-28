# Рябь на дальних домах: пять точек, камера стоит, потом медленно едет. Считает долю пикселей, которые скачут по яркости туда и обратно между кадрами.
#   Tools\Flicker.ps1 -Out Saved\Flicker\now                  как в игре
#   Tools\Flicker.ps1 -Out Saved\Flicker\noink -NoInk         без туши: что остаётся, дают тени и материалы
#   Tools\Flicker.ps1 -Out ... -Exec 'r.AntiAliasingMethod 2' другие настройки движка
# Окно не открывается. Результат: flicker.csv, снимки и карты <вид>_flicker.png (красным — где рябит).
param([Parameter(Mandatory = $true)][string]$Out, [switch]$NoInk, [string]$Exec = '', [string]$Extra = '', [string]$Views = '')
if (-not $Views) { $Views = Join-Path $PSScriptRoot 'flicker_views.txt' }
$more = '-ShotFlicker -ShotFast -RenderOffscreen -benchmark -fps=60 -ForceRes'
if ($NoInk) { $more += ' -NoInk' }
if ($Extra) { $more += " $Extra" }
& (Join-Path $PSScriptRoot 'Shots.ps1') -Out $Out -Views $Views -Extra $more -Exec $Exec
$code = $LASTEXITCODE
$csv = Join-Path $Out 'flicker.csv'
if ((Test-Path -LiteralPath $csv) -and -not (Select-String -LiteralPath $csv -Pattern 'none' -Quiet)) { Import-Csv $csv | Format-Table -AutoSize | Out-String -Width 160 } else { Write-Host 'FAIL  кадры не сняты, см. Saved\Logs\Shots.log'; exit 1 }
exit $code
