@echo off
rem Obolon: city check without a window. Report: Saved\CityProbe.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0MeasureJump.ps1" -City %*
pause
