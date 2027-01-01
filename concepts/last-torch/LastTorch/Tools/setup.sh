#!/usr/bin/env bash
# Builds the C++ and imports the art. Needs Unreal 5.9 (set UE_ROOT if it is not in the usual place) and Xcode on a Mac.
#   Tools/setup.sh           build the editor target and import content
#   Tools/setup.sh tour      also play the scripted run and save its pictures to Saved/TorchTour
#   Tools/setup.sh film [s]  also let it play itself for s seconds (20) and save every frame to Saved/InkFilm, 30 a second
#   Tools/setup.sh play      also open the game in a window
#   Tools/setup.sh app       also package a standalone game into Saved/App
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
ue="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
project="$here/LastTorch.uproject"
case "$(uname)" in Darwin) platform=Mac; editor="$ue/Engine/Binaries/Mac/UnrealEditor-Cmd"; build="$ue/Engine/Build/BatchFiles/Mac/Build.sh";; *) platform=Linux; editor="$ue/Engine/Binaries/Linux/UnrealEditor-Cmd"; build="$ue/Engine/Build/BatchFiles/Linux/Build.sh";; esac
[ -x "$build" ] || { echo "Unreal not found at $ue. Set UE_ROOT to your engine folder." >&2; exit 2; }
mkdir -p "$here/Saved/Logs"

# NO_BUILD=1 or NO_ART=1 skips a step that has not changed.
[ -n "${NO_BUILD:-}" ] || "$build" LastTorchEditor "$platform" Development "$project" -waitmutex -NoHotReload -NoHotReloadFromIDE
if [ -z "${NO_ART:-}" ]; then
"$editor" "$project" -run=pythonscript -script="$here/Content/Python/ink_build_content.py" -unattended -nosplash -AllowCommandletRendering -stdout -FullStdOutLogOutput > "$here/Saved/Logs/ink_content.log" 2>&1 || true
grep -E "InkContent:|LogPython: Error" "$here/Saved/Logs/ink_content.log" || { echo "The content script did not run. See Saved/Logs/ink_content.log" >&2; exit 1; }
grep -q "InkContent: .* 0 problems" "$here/Saved/Logs/ink_content.log" || { echo "Content import had problems, listed above." >&2; exit 1; }
fi

window=(-game -windowed -ResX=1080 -ResY=1920 -ForceRes -nosplash -NoLiveCoding)
case "${1:-}" in
	tour) rm -rf "$here/Saved/TorchTour"; "$editor" "$project" "${window[@]}" -TorchTour -unattended -nosound -stdout > "$here/Saved/Logs/ink_tour.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/ink_tour.log" | tail -40; ls "$here/Saved/TorchTour" ;;
	film) rm -rf "$here/Saved/InkFilm"; "$editor" "$project" "${window[@]}" "-InkFilm=${2:-20}" "-InkSeed=${3:-21}" -unattended -nosound -stdout > "$here/Saved/Logs/ink_film.log" 2>&1 || true
		grep -E "LogLastTorch|Fatal|Ensure" "$here/Saved/Logs/ink_film.log" | grep -v Analytics | tail -20; ls "$here/Saved/InkFilm" | wc -l ;;
	play) "$editor" "$project" -game -windowed -ResX=720 -ResY=1280 -nosplash ;;
	app) "$ue/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$project" -platform="$platform" -clientconfig=Shipping -build -cook -stage -pak -package -archive -archivedirectory="$here/Saved/App" -nop4 -utf8output -unattended -noxge > "$here/Saved/Logs/ink_package.log" 2>&1 || { grep -E "error|ERROR|Error:" "$here/Saved/Logs/ink_package.log" | tail -30; exit 1; }
		find "$here/Saved/App" -maxdepth 3 -name '*.app' ;;
esac
