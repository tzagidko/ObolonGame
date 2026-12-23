param([string]$UE55="C:\Program Files\Epic Games\UE_5.5",[string]$Map="/Engine/Maps/Entry",[switch]$HLOD)
$project=(Resolve-Path "$PSScriptRoot/../Obolon.uproject").Path
$exe=Join-Path $UE55 'Engine/Binaries/Win64/UnrealEditor.exe'
if ($HLOD) {
  if ($Map -eq "/Engine/Maps/Entry") {throw "Pass -Map /Game/Maps/Obolon_WP for a prepared map with static meshes and HLOD layers."}
  & $exe $project $Map -run=WorldPartitionBuilderCommandlet -Builder=WorldPartitionHLODsBuilder -AllowCommandletRendering -unattended -log
} else {
  & $exe $project $Map -game -windowed -ResX=1920 -ResY=1080 -NoVSync -trace=cpu,gpu,frame,bookmark,loadtime -statnamedevents '-ExecCmds=stat fps,stat unit,stat streaming,r.ScreenPercentage 100,t.MaxFPS 0' -log
}
