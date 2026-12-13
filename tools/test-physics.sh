#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
TMP=$(mktemp -d);trap 'rm -rf "$TMP"' EXIT
CXX=${CXX:-c++}
"$CXX" -std=c++20 -O2 -Wall -Wextra cpp/physics_test.cpp -o "$TMP/test"; "$TMP/test"
if [[ $# -gt 0 ]];then
  command -v kotlinc >/dev/null || { echo 'Install kotlinc for Android parity test';exit 1; }
  kotlinc "$1" tests/ParityMotion.kt -include-runtime -d "$TMP/parity.jar"
  java -jar "$TMP/parity.jar" > "$TMP/kotlin.csv"
  "$CXX" -std=c++20 -Icpp tests/parity.cpp -o "$TMP/parity"; "$TMP/parity" > "$TMP/cpp.csv"
  python3 - "$TMP" <<'PY'
import csv,math,sys,pathlib
p=pathlib.Path(sys.argv[1]);a,b=(list(csv.reader((p/n).open())) for n in ('kotlin.csv','cpp.csv'))
assert len(a)==len(b)==21
for x,y in zip(a,b):
    assert len(x)==len(y)==7
    for v,w in zip(x,y):assert math.isclose(float(v),float(w),abs_tol=1e-8),(x,y)
print('PASS: 21 samples, 126 numeric outputs vs Android VirtualThrottle (speed-only, grade 4%)')
PY
fi
