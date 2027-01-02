@echo off
rem Double click: records the parts of sentences that ships and stations still miss on the radio. Takes hours. Close the game first.
rem It saves every few minutes. Started again, it goes on where it was.
rem Night.bat sheet     one sentence of everybody in Saved\Voices\people.wav
setlocal
cd /d "%~dp0"
set "HF_HOME=%~dp0Raw\voices\models"
set PYTHONUTF8=1
set "WHAT=%~1"
if "%WHAT%"=="" set "WHAT=parts"
if not exist Saved\Voices mkdir Saved\Voices
echo Recording the voices. This window must stay open; to stop, close it.
echo Warnings and errors are in Saved\Voices\night.txt
Raw\voices\vox\env\Scripts\python.exe Tools\make_voices.py %WHAT% 2> Saved\Voices\night.txt
if errorlevel 1 echo It did not work, see Saved\Voices\night.txt
pause
