#!/usr/bin/env bash
# Builds the C++ and imports the art. Needs Unreal 5.9 (set UE_ROOT if it is not in the usual place) and Xcode on a Mac.
#   Tools/setup.sh           build the editor target and import content
#   Tools/setup.sh shots [1.5+7+14] [ocean|underworld]   let it play itself and save those moments to Saved/TorchShots
#   Tools/setup.sh film [s] [ocean|underworld] [from]    let it play itself for s seconds and save every frame to Saved/TorchFilm_<road>_<from>, 30 a second
#   Tools/setup.sh play      also open the game in a window
#   Tools/setup.sh app       also package a standalone game into Saved/App
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
ue="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
project="$here/LastTorch.uproject"
case "$(uname)" in Darwin) platform=Mac; editor="$ue/Engine/Binaries/Mac/UnrealEditor-Cmd"; build="$ue/Engine/Build/BatchFiles/Mac/Build.sh";; *) platform=Linux; editor="$ue/Engine/Binaries/Linux/UnrealEditor-Cmd"; build="$ue/Engine/Build/BatchFiles/Linux/Build.sh";; esac
[ -x "$build" ] || { echo "Unreal not found at $ue. Set UE_ROOT to your engine folder." >&2; exit 2; }
mkdir -p "$here/Saved/Logs"
[ "$(uname)" = Darwin ] && { caffeinate -u -t 2; caffeinate -di -w $$ & } 2>/dev/null      # a sleeping screen draws nothing, so keep it awake for as long as this runs

# NO_BUILD=1 or NO_ART=1 skips a step that has not changed.
if [ -z "${NO_BUILD:-}" ]; then
"$build" LastTorchEditor "$platform" Development "$project" -waitmutex -NoHotReload -NoHotReloadFromIDE > "$here/Saved/Logs/build.log" 2>&1 || { grep -E "error|Error" "$here/Saved/Logs/build.log" | head -40; exit 1; }
echo "built"; fi
if [ -z "${NO_ART:-}" ]; then
mkdir -p "$here/ArtSource/Audio" "$here/Intermediate"; c++ -std=c++17 -O2 "$here/Tools/make_audio.cpp" "$here/Source/LastTorch/Sim/TorchSynth.cpp" -o "$here/Intermediate/make_audio"; "$here/Intermediate/make_audio" "$here/ArtSource/Audio" > /dev/null
# recordings take the place of the made-up sounds of the same name; the long ones are kept packed
cp "$here"/ArtSource/Sound/*.wav "$here/ArtSource/Audio/"; for f in "$here"/ArtSource/Sound/*.m4a; do w="$here/ArtSource/Audio/$(basename "$f" .m4a).wav"; if [ "$platform" = Mac ]; then afconvert -f WAVE -d LEI16@44100 "$f" "$w"; else ffmpeg -v error -y -i "$f" -ar 44100 "$w"; fi; done
"$editor" "$project" -run=pythonscript -script="$here/Content/Python/torch_build_content.py" -unattended -nosplash -AllowCommandletRendering -stdout -FullStdOutLogOutput > "$here/Saved/Logs/content.log" 2>&1 || true
grep -E "TorchContent:|LogPython: Error" "$here/Saved/Logs/content.log" || { echo "The content script did not run. See Saved/Logs/content.log" >&2; exit 1; }
grep -q "TorchContent: .* 0 problems" "$here/Saved/Logs/content.log" || { echo "Content import had problems, listed above." >&2; exit 1; }
fi

#   Tools/setup.sh learn [s] [from]  film the menus and the first run, pressing real keys, into Saved/TorchFilm_learn_<from>
#   Tools/setup.sh page <story|lesson|moves|howto|settings|map|scores|pause>   one picture of that page into Saved/TorchPages   (SIZE=1728x1080 for a wide screen)
size="${SIZE:-1080x1920}"; window=(-game -windowed "-ResX=${size%x*}" "-ResY=${size#*x}" -ForceRes -nosplash -NoLiveCoding "-ExecCmds=DisableAllScreenMessages")
case "${1:-}" in
	shots) rm -rf "$here/Saved/TorchShots"; "$editor" "$project" "${window[@]}" "-TorchShots=${2:-1.5+7+14}" "-TorchRoad=${3:-ocean}" "-TorchOut=$here/Saved/TorchShots" -unattended -nosound -stdout > "$here/Saved/Logs/shots.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/shots.log" | tail -20; ls "$here/Saved/TorchShots" ;;
	film) road="${3:-ocean}"; from="${4:-0}"; to="$here/Saved/TorchFilm_${road}_$from"; rm -rf "$to"; "$editor" "$project" "${window[@]}" "-TorchFilm=${2:-20}" "-TorchRoad=$road" "-TorchFrom=$from" "-TorchOut=$to" -unattended -nosound -stdout > "$here/Saved/Logs/film_${road}_$from.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/film_${road}_$from.log" | tail -20; ls "$to" | wc -l ;;
	learn) from="${3:-0}"; to="$here/Saved/TorchFilm_learn_$from"; rm -rf "$to"; "$editor" "$project" "${window[@]}" "-TorchFilm=${2:-60}" -TorchRoad=ocean -TorchLearn "-TorchFrom=$from" "-TorchOut=$to" -unattended -nosound -stdout > "$here/Saved/Logs/film_learn_$from.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/film_learn_$from.log" | tail -20; ls "$to" | wc -l ;;
	page) to="$here/Saved/TorchPages/$2-$size"; rm -rf "$to"; at=0; [ "$2" = pause ] && at=8; "$editor" "$project" "${window[@]}" "-TorchShots=$at" "-TorchPage=$2" "-TorchOut=$to" -unattended -nosound -stdout > "$here/Saved/Logs/page_$2_$size.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/page_$2_$size.log" | tail -5; ls "$to" ;;
	timed) # timed [s] [road] [from]: how fast it runs, in real time
		"$editor" "$project" "${window[@]}" "-ExecCmds=DisableAllScreenMessages, t.MaxFPS 0, r.VSync 0" "-TorchFilm=${2:-15}" "-TorchRoad=${3:-ocean}" "-TorchFrom=${4:-0}" -TorchTimed "-TorchOut=$here/Saved/TorchTimed" -unattended -nosound -stdout > "$here/Saved/Logs/timed.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/timed.log" | tail -4 ;;
	play) want=(-game -windowed -ResX=540 -ResY=960 -nosplash -NoLiveCoding -ExecCmds=DisableAllScreenMessages)
		# on a Mac the -Cmd program is "background only": it shows a window but never gets the keyboard, so playing needs the real app
		if [ "$platform" = Mac ]; then open -n -W -a "$ue/Engine/Binaries/Mac/UnrealEditor.app" --args "$project" "${want[@]}"; else "$editor" "$project" "${want[@]}"; fi ;;
	app) "$ue/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$project" -platform="$platform" -clientconfig=Shipping -build -cook -stage -pak -package -archive -archivedirectory="$here/Saved/App" -nop4 -utf8output -unattended -noxge > "$here/Saved/Logs/package.log" 2>&1 || { grep -E "error|ERROR|Error:" "$here/Saved/Logs/package.log" | tail -30; exit 1; }
		find "$here/Saved/App" -maxdepth 3 -name '*.app' ;;
esac
