@echo off
setlocal
set "EDITOR=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo UE 5.9 not found. See README.md for a custom installation path.
  pause
  exit /b 1
)
start "" "%EDITOR%" "%~dp0FractureUkraine.uproject" -game -windowed -ResX=1440 -ResY=900
