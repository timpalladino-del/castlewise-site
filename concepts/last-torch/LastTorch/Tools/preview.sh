#!/usr/bin/env bash
# Pictures of real moments of the game without Unreal: preview.sh <out folder> <ocean|underworld|title> <seconds> ...   (four at a time)
set -euo pipefail
cd "$(dirname "$0")/.."; out="$1"; mode="$2"; shift 2; mkdir -p "$out"; rm -f "$out"/f*.txt "$out"/f*.hud
c++ -std=c++17 -O2 -ISource/LastTorch Tests/Preview.cpp Source/LastTorch/Sim/*.cpp -o "$out/preview"; ADVANCES=Tools/advances.txt "$out/preview" "$out" "$mode" "$@"
ls "$out"/f*.txt | xargs -P "${JOBS:-2}" -I{} sh -c 'python3 Tools/preview.py "{}.png" "{}" --world > "{}.log" 2>&1 || tail -5 "{}.log"'
python3 - "$out" <<'PY'
import sys, glob
from PIL import Image
f = sorted(glob.glob(sys.argv[1] + '/f*.txt.png')); ims = [Image.open(x) for x in f]; w, h = ims[0].size; n = min(5, len(ims)); S = Image.new('RGB', (w * n, h * -(-len(ims) // n))); [S.paste(im, (i % n * w, i // n * h)) for i, im in enumerate(ims)]; S.save(sys.argv[1] + '/sheet.png'); print(len(ims), 'pictures')
PY
