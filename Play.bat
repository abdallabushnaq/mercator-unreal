@echo off
rem Starts the game without the editor, on the full screen or in the window that was chosen with key O. Esc shows how to exit.
rem Play.bat            the level Yard
rem Play.bat Studio     another level
rem UE can point to another place of the engine.
setlocal
if "%UE%"=="" set "UE=F:\Epic Games\UE_5.9"
set "LEVEL=%~1"
if "%LEVEL%"=="" set "LEVEL=Yard"
rem everything after the level goes to the engine as it is
set "MORE="
for /f "tokens=1,* delims= " %%A in ("%*") do set "MORE=%%B"
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0MercatorUnreal.uproject" /Game/Maps/%LEVEL% -game -DisablePlugins=AllToolsets,ModelContextProtocol -nosplash %MORE%
