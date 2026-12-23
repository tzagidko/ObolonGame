@echo off
rem Obolon: check environment, build the C++ module and open Unreal Editor 5.5.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Start.ps1" %*
if errorlevel 1 (
  echo.
  pause
)
