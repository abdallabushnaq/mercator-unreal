#!/bin/bash
# Tools/build.sh models|components|shapes|rocks|code|level|yard|studio|test|shots|yardshots|studioshots|closeups|all      (Git Bash). UE can point to another place of the engine.
set -o pipefail
UE="${UE:-/f/Epic Games/UE_5.9}"
cd "$(dirname "$0")/.." || exit 1
ROOT="$(pwd -W)"; P="$ROOT/MercatorUnreal.uproject"; mkdir -p Saved/Logs Saved/Shots
CMD="$UE/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
FAST="-DisablePlugins=AllToolsets,ModelContextProtocol -unattended -nosplash"   # starts in seconds instead of minutes
BLENDER="${BLENDER:-/c/Program Files/Blender Foundation/Blender 4.5/blender.exe}"
make()  { for part in "${@:2}"; do "$BLENDER" --background --factory-startup --python-exit-code 1 --python "Tools/$1.py" -- $part 2>&1 | grep -E '^(MODEL|PICTURE|END|BOX)|Error'; done; }
# the station only; the other scripts in Tools/ are needed only if the hauler or the sky changes
models() { make make_station ring_a ring_b spoke & make make_station ring_c tower & make make_station dock top & wait; }
# the single components for the level Studio: every variant of them, or only the ones that are named
components() { local all=("$@"); [ ${#all[@]} = 0 ] && all=(beam_detail_water beam_detail_gas beam_detail_power); make make_components "${all[@]}"; }
# the base shapes of all components, or only the ones that are named
shapes() { "$BLENDER" --background --factory-startup --python-exit-code 1 --python Tools/make_shapes.py -- "$@" 2>&1 | grep -E '^MODEL|Error'; }
# the asteroid and the stones; the first time it downloads 395 MB
rocks() { python Tools/get_rocks.py && python Tools/make_rocks.py; }
code()  { "$UE/Engine/Build/BatchFiles/Build.bat" MercatorUnrealEditor Win64 Development -Project="$P" -WaitMutex | tail -25; }
level() { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_level.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/level.txt" > /dev/null 2>&1
          grep -E 'LogPython: (MESH|LEVEL|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/level.txt | grep -v LogInit | cut -c1-260 | head -40; grep -q 'LEVEL built' Saved/Logs/level.txt; }
yard()  { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_yard.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/yard.txt" > /dev/null 2>&1
          grep -E 'LogPython: (YARD|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/yard.txt | cut -c1-260 | head -40; grep -q 'YARD built' Saved/Logs/yard.txt; }
studio() { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_studio.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/studio.txt" > /dev/null 2>&1
          grep -E 'LogPython: (MESH|STUDIO|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/studio.txt | cut -c1-260 | head -40; grep -q 'STUDIO built' Saved/Logs/studio.txt; }
# all tests, or only some: test Flight Traffic
tests() { local which=Mercator; [ $# = 0 ] || which=$(printf "+Mercator.%s" "$@"); "$CMD" "$P" -ExecCmds="Automation RunTests ${which#+}; Quit" -nullrhi $FAST -nosound -abslog="$ROOT/Saved/Logs/test.txt" > /dev/null 2>&1
          grep -E 'Test Completed|Error: ' Saved/Logs/test.txt | cut -c1-260 | head -20; grep -q 'Result={Success}' Saved/Logs/test.txt && ! grep -q 'Result={Fail' Saved/Logs/test.txt; }
# a material that does not compile is drawn grey and everything else goes on, so it has to be an error here
whole() { ! grep -E 'Failed to compile Material' "Saved/Logs/$1.txt" | cut -c1-260; }
shots() { rm -f Saved/Shots/*.png
          MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Station -game -windowed -ResX=1920 -ResY=1080 -Shots="$ROOT/Saved/Shots" $FAST -nosound -abslog="$ROOT/Saved/Logs/shots.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' Saved/Logs/shots.txt | cut -c1-260 | head -20; ls Saved/Shots; whole shots; }
# all pictures, or only some: yardshots y3 y8c. MORE=-dpcvars=mercator.Dust=3,r.ShadowQuality=0 changes values of the engine; no spaces
yardshots() { mkdir -p Saved/YardShots; local only=(); if [ $# = 0 ]; then rm -f Saved/YardShots/*.png; else only=("-Only=$(IFS=+; echo "$*")"); fi
          MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Yard -game -windowed -ResX=1920 -ResY=1080 -Shots="$ROOT/Saved/YardShots" "${only[@]}" ${MORE:+"$MORE"} $FAST -nosound -abslog="$ROOT/Saved/Logs/yardshots.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' Saved/Logs/yardshots.txt | cut -c1-260 | head -20; ls Saved/YardShots; whole yardshots; }
studioshots() { mkdir -p Saved/StudioShots; rm -f Saved/StudioShots/s*.png
          MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Studio -game -windowed -ResX=1920 -ResY=1080 -Shots="$ROOT/Saved/StudioShots" $FAST -nosound -abslog="$ROOT/Saved/Logs/studioshots.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' Saved/Logs/studioshots.txt | cut -c1-260 | head -20; ls Saved/StudioShots; whole studioshots; }
# a close picture of every component, two runs side by side; they say nothing about the frames per second
closeups() { mkdir -p Saved/StudioShots; rm -f Saved/StudioShots/c-*.png
          for half in 0 1; do
            MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Studio -game -windowed -ResX=1920 -ResY=1080 -Close=$half -Shots="$ROOT/Saved/StudioShots" $FAST -nosound -abslog="$ROOT/Saved/Logs/closeups$half.txt" > /dev/null 2>&1 &
          done; wait
          grep -hE 'SHOTS|Error: ' Saved/Logs/closeups?.txt | cut -c1-260 | head -20; whole closeups0; whole closeups1; }
case "$1" in
  models) models;; code) code;; components) components "${@:2}";; shapes) shapes "${@:2}";; rocks) rocks;; studio) studio;; studioshots) studioshots;; closeups) closeups;; level) level;; yard) yard;; test) tests "${@:2}";; shots) shots;; yardshots) yardshots "${@:2}";; all) models; code && level && yard && tests && shots && yardshots;;
  *) sed -n 2p "$0"; exit 2;;
esac
