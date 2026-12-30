#!/bin/bash
# Tools/build.sh models|code|level|yard|test|shots|yardshots|all      (Git Bash). UE can point to another place of the engine.
set -o pipefail
UE="${UE:-/f/Epic Games/UE_5.9}"
cd "$(dirname "$0")/.." || exit 1
ROOT="$(pwd -W)"; P="$ROOT/MercatorUnreal.uproject"; mkdir -p Saved/Logs Saved/Shots
CMD="$UE/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
FAST="-DisablePlugins=AllToolsets,ModelContextProtocol -unattended -nosplash"   # starts in seconds instead of minutes
BLENDER="${BLENDER:-/c/Program Files/Blender Foundation/Blender 4.5/blender.exe}"
make()  { for part in "${@:2}"; do "$BLENDER" --background --factory-startup --python-exit-code 1 --python "Tools/$1.py" -- $part 2>&1 | grep -E '^(MODEL|PICTURE)|Error'; done; }
# the station only; the other scripts in Tools/ are needed only if the hauler or the sky changes
models() { make make_station ring_a ring_b spoke & make make_station ring_c tower & make make_station dock top & wait; }
code()  { "$UE/Engine/Build/BatchFiles/Build.bat" MercatorUnrealEditor Win64 Development -Project="$P" -WaitMutex | tail -25; }
level() { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_level.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/level.txt" > /dev/null 2>&1
          grep -E 'LogPython: (MESH|LEVEL|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/level.txt | grep -v LogInit | cut -c1-260 | head -40; grep -q 'LEVEL built' Saved/Logs/level.txt; }
yard()  { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_yard.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/yard.txt" > /dev/null 2>&1
          grep -E 'LogPython: (YARD|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/yard.txt | cut -c1-260 | head -40; grep -q 'YARD built' Saved/Logs/yard.txt; }
tests() { "$CMD" "$P" -ExecCmds="Automation RunTests Mercator; Quit" -nullrhi $FAST -nosound -abslog="$ROOT/Saved/Logs/test.txt" > /dev/null 2>&1
          grep -E 'Test Completed|Error: ' Saved/Logs/test.txt | cut -c1-260 | head -20; grep -q 'Result={Success}' Saved/Logs/test.txt && ! grep -q 'Result={Fail' Saved/Logs/test.txt; }
# a material that does not compile is drawn grey and everything else goes on, so it has to be an error here
whole() { ! grep -E 'Failed to compile Material' "Saved/Logs/$1.txt" | cut -c1-260; }
shots() { rm -f Saved/Shots/*.png
          "$CMD" "$P" -game -windowed -ResX=1920 -ResY=1080 -Shots="$ROOT/Saved/Shots" $FAST -nosound -abslog="$ROOT/Saved/Logs/shots.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' Saved/Logs/shots.txt | cut -c1-260 | head -20; ls Saved/Shots; whole shots; }
yardshots() { mkdir -p Saved/YardShots; rm -f Saved/YardShots/*.png
          MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Yard -game -windowed -ResX=1920 -ResY=1080 -Shots="$ROOT/Saved/YardShots" $FAST -nosound -abslog="$ROOT/Saved/Logs/yardshots.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' Saved/Logs/yardshots.txt | cut -c1-260 | head -20; ls Saved/YardShots; whole yardshots; }
case "$1" in
  models) models;; code) code;; level) level;; yard) yard;; test) tests;; shots) shots;; yardshots) yardshots;; all) models; code && level && yard && tests && shots && yardshots;;
  *) sed -n 2p "$0"; exit 2;;
esac
