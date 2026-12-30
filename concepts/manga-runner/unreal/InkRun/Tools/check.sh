#!/usr/bin/env bash
# Everything that can be checked without Unreal: strict compile of the game core, the tests, and the soak runs.
#   Tools/check.sh            about twenty seconds on four cores
#   Tools/check.sh preview    also renders the picture tour with Blender (pip install bpy pillow fonttools) into Saved/Preview
set -euo pipefail
cd "$(dirname "$0")/.."
cxx="${CXX:-c++}"; out="$(mktemp -d)"; trap 'rm -rf "${out:?}"' EXIT
warn="-std=c++17 -Wall -Wextra -Wno-misleading-indentation"
pids=(); for f in Source/InkRun/Sim/*.cpp; do "$cxx" $warn -Wshadow -Wundef -Werror -fno-exceptions -fno-rtti -c "$f" -o "$out/$(basename "$f").o" & pids+=($!); done
for f in Tests/SimTests.cpp Source/InkRun/Sim/*.cpp; do "$cxx" $warn -O1 -fsanitize=address,undefined -c "$f" -o "$out/san_$(basename "$f").o" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done; echo "core compiles clean"
"$cxx" -fsanitize=address,undefined "$out"/san_*.o -o "$out/tests"
"$out/tests"
pids=(); for r in "1 3" "4 6" "7 9" "10 12"; do "$out/tests" soak $r & pids+=($!); done; for p in "${pids[@]}"; do wait "$p"; done
"$cxx" $warn -O2 Tools/make_audio.cpp Source/InkRun/Sim/InkSynth.cpp -o "$out/audio"; mkdir -p "$out/wav"; "$out/audio" "$out/wav" > /dev/null
for f in "$out"/wav/*.wav; do cmp -s "$f" "ArtSource/Audio/$(basename "$f")" || { echo "ArtSource/Audio is out of date: run make_audio" >&2; exit 1; }; done; echo "sounds match their formulas"
python3 - <<'PY'
import json, re
want = {k[5:]: v['width'] for k, v in json.load(open('ArtSource/World/manifest.json')).items() if k.startswith('SM_B_')}
have = {n: float(w) for n, w in re.findall(r'\{ "(\w+)", ([\d.]+)f \}', open('Source/InkRun/Sim/InkStreet.cpp').read())}
assert want.keys() == have.keys() and all(abs(want[k] - have[k]) < .002 for k in want), f'building widths differ: {want} {have}'
print('building widths match the art')
PY
if [ "${1:-}" = preview ]; then
	python3 - "$out/advances.txt" <<'PY'
import sys
from fontTools.ttLib import TTFont
with open(sys.argv[1], 'w') as o:
    for i, n in enumerate(('Bangers-Regular.ttf', 'PatrickHand-Regular.ttf')):
        t = TTFont('Content/InkRun/Fonts/' + n); cm = t.getBestCmap(); u = t['head'].unitsPerEm
        for c in range(32, 127):
            if c in cm: o.write(f"{i} {c} {t['hmtx'][cm[c]][0] / u}\n")
PY
	"$cxx" $warn -O2 Tests/Preview.cpp Source/InkRun/Sim/*.cpp -o "$out/preview"; mkdir -p "$out/frames"; "$out/preview" "$out/advances.txt" "$out/frames"
	python3 Tools/render_preview.py "$out/frames" Saved/Preview | grep rendered
fi
