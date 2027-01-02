@echo off
rem Starts the game full screen. Close it from the pause card: press Esc, then Backspace.
set "ENGINE=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%ENGINE%" (
  echo Unreal Engine 5.9 was not found at "%ENGINE%".
  echo Edit the ENGINE line in this file to point at your UnrealEditor.exe.
  pause
  exit /b 1
)
start "" "%ENGINE%" "%~dp0SPACEWAR.uproject" /Game/Kestrel/Maps/L_Site -game -fullscreen -ResX=1920 -ResY=1080 -d3d12 -PreferNvidia -nosplash
