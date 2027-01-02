#!/bin/bash
# Tools/build.sh models|components|shapes|rocks|code|level|yard|studio|test|shots|yardshots|studioshots|closeups|book|best|film|release|sounds|listen|noises|voices|speed|all      (Git Bash). UE can point to another place of the engine.
set -o pipefail
UE="${UE:-/f/Epic Games/UE_5.9}"
cd "$(dirname "$0")/.." || exit 1
ROOT="$(pwd -W)"; P="$ROOT/MercatorUnreal.uproject"; mkdir -p Saved/Logs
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
# the game for computers without Unreal, to Saved/Release; CONFIG=Development keeps the log and the console
release() { local config="${CONFIG:-Shipping}" into="$ROOT/Saved/Release"; mkdir -p "$into"
  "$UE/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun -project="$P" -noP4 -utf8output -platform=Win64 -clientconfig=$config -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo -archive -archivedirectory="$into/$config" \
    -AdditionalCookerOptions="-DisablePlugins=AllToolsets,ModelContextProtocol" > Saved/Logs/release.txt 2>&1; local result=$?
  grep -E 'error|Error:|BUILD (SUCCESSFUL|FAILED)' Saved/Logs/release.txt | sort -u | cut -c1-260 | head -40; [ $result = 0 ] && cp Tools/release.txt "$into/$config/Windows/README.txt" && du -sh "$into/$config"/*; return $result; }
code()  { "$UE/Engine/Build/BatchFiles/Build.bat" MercatorUnrealEditor Win64 Development -Project="$P" -WaitMutex | tail -25; }
level() { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_level.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/level.txt" > /dev/null 2>&1
          grep -E 'LogPython: (MESH|LEVEL|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/level.txt | grep -v LogInit | cut -c1-260 | head -40; grep -q 'LEVEL built' Saved/Logs/level.txt; }
yard()  { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_yard.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/yard.txt" > /dev/null 2>&1
          grep -E 'LogPython: (YARD|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/yard.txt | cut -c1-260 | head -40; grep -q 'YARD built' Saved/Logs/yard.txt || { echo 'YARD NOT FINISHED, some things have no paint now: run it again, it needs 3 minutes'; return 1; }; }
studio() { "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_studio.py" -AllowCommandletRendering $FAST -abslog="$ROOT/Saved/Logs/studio.txt" > /dev/null 2>&1
          grep -E 'LogPython: (MESH|STUDIO|Error)|Failed to compile|LogMaterial: Error' Saved/Logs/studio.txt | cut -c1-260 | head -40; grep -q 'STUDIO built' Saved/Logs/studio.txt; }
# the MetaSound of the ships; the engine cannot build one that exists already
sounds() { rm -f Content/Sounds/MS_Ship.uasset; "$CMD" "$P" -run=pythonscript -script="$ROOT/Tools/build_sounds.py" $FAST -nullrhi -abslog="$ROOT/Saved/Logs/sounds.txt" > /dev/null 2>&1
          grep -E 'LogPython: (SOUND|Error)|LogMetaSound: Error' Saved/Logs/sounds.txt | cut -c1-260 | head -20; grep -q 'SOUND built' Saved/Logs/sounds.txt; }
# records what one hears in some moments of a voyage to Saved/Sounds, no loudspeaker plays it, and tells how loud and how high it is
listen() { local into="${INTO:-$ROOT/Saved/Sounds}"; mkdir -p "$into"; rm -f "$into"/[0-9]*-*.wav
          MSYS2_ARG_CONV_EXCL="/Game" timeout 300 "$CMD" "$P" /Game/Maps/Yard -game -nullrhi -DeterministicAudio -Sounds="$into" ${1:+-Moments=$(IFS=+; echo "$*")} $FAST -abslog="$ROOT/Saved/Logs/listen.txt" > /dev/null 2>&1
          grep -E 'SOUNDS|HEARD|RADIO|Error: ' Saved/Logs/listen.txt | cut -c1-260 | head -80; python Tools/sound_levels.py "$into" "$into/levels.png"; }
# records every noise alone to Saved/Sounds/Alone: valve, thruster, main drive, groaning, thud and so on
noises() { local into="${INTO:-$ROOT/Saved/Sounds}/Alone"; mkdir -p "$into"; rm -f "$into"/[0-9]*-*.wav
          MSYS2_ARG_CONV_EXCL="/Game" timeout 300 "$CMD" "$P" /Game/Maps/Yard -game -nullrhi -DeterministicAudio -Noises="$into" $FAST -abslog="$ROOT/Saved/Logs/noises.txt" > /dev/null 2>&1
          grep -E 'SOUNDS|Error: ' Saved/Logs/noises.txt | cut -c1-260 | head; python Tools/sound_levels.py "$into" "$into/levels.png"; }
# the voices of the radio, with VoxCPM2 in its own Python, see Tools/make_voices.py: voices install once, voices people, voices record "Hauler Heron"
voices() { local home="$ROOT/Raw/voices" py="Raw/voices/vox/env/Scripts/python.exe"
          if [ "${1:-}" = install ]; then
            mkdir -p Raw/voices/vox/model; [ -e "$py" ] || uv venv --python 3.11 Raw/voices/vox/env || return 1
            uv pip install --python "$py" torch==2.6.0 torchaudio==2.6.0 --index-url https://download.pytorch.org/whl/cu124 && uv pip install --python "$py" voxcpm==2.0.3 faster-whisper || return 1
            local f; for f in audiovae.pth config.json special_tokens_map.json tokenization_voxcpm2.py tokenizer.json tokenizer_config.json model.safetensors; do
              curl -sfL -C - --retry 5 -o Raw/voices/vox/model/$f https://huggingface.co/openbmb/VoxCPM2/resolve/main/$f || [ $? = 22 ] || { echo "cannot load $f, run it again"; return 1; }; done; return; fi
          HF_HOME="$home/models" PYTHONUTF8=1 "$py" Tools/make_voices.py "$@" 2>&1 | grep --line-buffered -E '^VOICE|Error|error'; }
# all tests, or only some: test Flight Traffic. Several runs side by side need their own logs: LOG=test2
tests() { local which=Mercator log="${LOG:-test}"; [ $# = 0 ] || which=$(printf "+Mercator.%s" "$@"); "$CMD" "$P" -ExecCmds="Automation RunTests ${which#+}; Quit" -nullrhi $FAST -nosound -abslog="$ROOT/Saved/Logs/$log.txt" > /dev/null 2>&1
          grep -E 'Test Completed|Error: ' Saved/Logs/$log.txt | cut -c1-260 | head -20; grep -q 'Result={Success}' Saved/Logs/$log.txt && ! grep -q 'Result={Fail' Saved/Logs/$log.txt; }
# a material that does not compile is drawn grey and everything else goes on, so it has to be an error here
whole() { ! grep -E 'Failed to compile Material|Material /Game/.* missing usage flag' "Saved/Logs/$1.txt" | cut -c1-260; }
# Pictures go to Screenshots/LEVEL/TOPIC. take LOG LEVEL [options]: no window opens, so they may be larger than the screen. SIZE=3840x2160 for others.
# One run at a time: several games together need more video memory than there is.
# MORE=-dpcvars=mercator.Dust=3,r.ShadowQuality=0 changes values of the engine; no spaces
SIZE="${SIZE:-2560x1440}"
take()  { local log=$1 level=$2; shift 2
          MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" "/Game/Maps/$level" -game -RenderOffScreen -ForceRes -ResX=${SIZE%x*} -ResY=${SIZE#*x} -Shots="${INTO:-$ROOT/Screenshots/$level}" "$@" ${MORE:+"$MORE"} $FAST -nosound -abslog="$ROOT/Saved/Logs/$log.txt" > /dev/null 2>&1
          grep -E 'LogMercator|Error: ' "Saved/Logs/$log.txt" | cut -c1-260 | head -20; whole "$log"; }
# all pictures of a level, or only some names and topics: yardshots y3 y8c Docking
some()  { local log=$1 level=$2; shift 2
          if [ $# = 0 ]; then rm -rf "Screenshots/$level"; take "$log" "$level"; else take "$log" "$level" "-Only=$(IFS=+; echo "$*")"; fi; }
shots() { some shots Station "$@"; }
yardshots() { some yardshots Yard "$@"; }
studioshots() { rm -rf Screenshots/Studio/Rows; take studioshots Studio; }
# a close picture of every component, two runs side by side; they say nothing about the frames per second
# or only some: closeups air_tank fuel_tank
closeups() { local only=""; if [ $# = 0 ]; then rm -rf Screenshots/Studio/Components; else only="-Only=$(printf "+c-%s" "$@")"; only="${only/=+/=}"; fi
          take closeups0 Studio -Close=0 $only & local one=$!; take closeups1 Studio -Close=1 $only; local two=$?; wait $one && [ $two = 0 ]; }
# every page of the encyclopedia (key C), and all its things on one sheet: Screenshots/Yard/Book/sheet.jpg. Or only some: book reactor beam
book()  { local only=""; if [ $# = 0 ]; then rm -rf Screenshots/Yard/Book; else only="-Only=$(printf "+e-%s" "$@")"; only="${only/=+/=}"; fi
          take book0 Yard -Book=0 $only & local one=$!; take book1 Yard -Book=1 $only; local two=$?; wait $one && [ $two = 0 ] && python Tools/book_sheet.py; }
# the dust is calculated for pieces of 8 pixels, in 4K they are 16, or the beams of searchlights get grainy
# the most beautiful ones in 4K without texts: Screenshots/Best, and small ones for the README in docs/. The list is in Tools/best_pictures.py
best()  { local level ok=0; rm -rf Saved/Best
          for level in $(python Tools/best_pictures.py levels | tr -d '\r'); do
            SIZE=3840x2160 INTO="$ROOT/Saved/Best/$level" MORE="${MORE:--dpcvars=r.VolumetricFog.GridPixelSize=16}" take "best$level" "$level" "-Only=$(python Tools/best_pictures.py names "$level" | tr -d '\r')" -Clean -Settle=2 || ok=1
          done; python Tools/best_pictures.py save && return $ok; }
# where the time of a frame goes in some pictures of the yard: speed y3 t3; DO="mercator.Still 3" first runs a console command
speed() { local name before="${MORE:-}"; mkdir -p Saved/Speed
          for name in "$@"; do
            MSYS2_ARG_CONV_EXCL="/Game" "$CMD" "$P" /Game/Maps/Yard -game -RenderOffScreen -ForceRes -ResX=${SIZE%x*} -ResY=${SIZE#*x} -Shots="$ROOT/Saved/Speed" -Only=$name -Settle=2 ${before:+"$before"} \
              -ExecCmds="csvprofile start, r.GPUCsvStatsEnabled 1, t.MaxFPS 0, r.VSync 0${DO:+, $DO}" $FAST -nosound -abslog="$ROOT/Saved/Logs/speed.txt" > /dev/null 2>&1; python Tools/speed.py "$name"
          done; }
# the film of Data/film.json with ffmpeg: Videos/yard.mp4. Or only some scenes, then all are joined again: film dock map. SIZE and RATE (pictures in a second) make it smaller for a try
film() { local only="" into="${INTO:-$ROOT/Saved/Film}"; [ "${SIZE%x*}" -lt 3840 ] || MORE="${MORE:--dpcvars=r.VolumetricFog.GridPixelSize=16}"; [ $# = 0 ] || only="-Scenes=$(IFS=+; echo "$*")"
         MSYS2_ARG_CONV_EXCL="/Game" timeout "${LIMIT:-7200}" "$CMD" "$P" /Game/Maps/Yard -game -RenderOffScreen -ForceRes -ResX=${SIZE%x*} -ResY=${SIZE#*x} -Film="$into" -Ffmpeg="$(cygpath -m "$(command -v ffmpeg)")" -Rate="${RATE:-60}" $only ${MORE:+"$MORE"} $FAST -nosound -abslog="$ROOT/Saved/Logs/film.txt" > /dev/null 2>&1
         grep -E 'FILM|Error: ' Saved/Logs/film.txt | cut -c1-260; whole film && grep -q 'FILM finished' Saved/Logs/film.txt && { [ -n "${INTO:-}" ] || python Tools/film.py join "$into" Videos/yard.mp4; }; }
case "$1" in
  models) models;; code) code;; components) components "${@:2}";; shapes) shapes "${@:2}";; rocks) rocks;; studio) studio;; studioshots) studioshots;; closeups) closeups "${@:2}";; book) book "${@:2}";; best) best;; film) film "${@:2}";; release) release;; speed) speed "${@:2}";; level) level;; yard) yard;; sounds) sounds;; listen) listen "${@:2}";; noises) noises;; voices) voices "${@:2}";; test) tests "${@:2}";; shots) shots "${@:2}";; yardshots) yardshots "${@:2}";; all) models; code && level && yard && tests && shots && yardshots;;
  *) sed -n 2p "$0"; exit 2;;
esac
