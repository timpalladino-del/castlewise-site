#!/usr/bin/env bash
# Everything that can be checked without Unreal: a strict compile of the game core, the tests, and soak runs. Under a minute on four cores.
set -euo pipefail
cd "$(dirname "$0")/.."
cxx="${CXX:-c++}"; out="$(mktemp -d)"; trap 'rm -rf "${out:?}"' EXIT
warn="-std=c++17 -Wall -Wextra -Wno-misleading-indentation -ISource/LastTorch"
pids=(); for f in Source/LastTorch/Sim/*.cpp; do "$cxx" $warn -Wshadow -Wundef -Werror -fno-exceptions -fno-rtti -fsyntax-only "$f" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done; echo "core compiles clean"
pids=(); for f in Tests/SimTests.cpp Source/LastTorch/Sim/*.cpp; do "$cxx" $warn -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -c "$f" -o "$out/$(basename "$f").o" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
"$cxx" -fsanitize=address,undefined "$out"/*.o -o "$out/tests"
"$out/tests"; bad=0; pids=(); for r in "ocean" "underworld" "soak 1 3" "soak 4 6" daily "woven 1 60" "woven 1001 1060"; do "$out/tests" $r & pids+=($!); done; for p in "${pids[@]}"; do wait "$p" || bad=1; done
if python3 -c "import scipy" 2>/dev/null; then pids=(); for r in ocean underworld; do { "$out/tests" path $r > "$out/$r.txt" && python3 Tools/check_world.py "$out" $r; } & pids+=($!); done; for p in "${pids[@]}"; do wait "$p" || bad=1; done; fi
[ $bad = 0 ] && echo "all checks passed" || { echo "CHECKS FAILED" >&2; exit 1; }
