#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
case "${1:---real}" in
--mock)
  BIN="$(mktemp -d)"; trap 'rm -rf "$BIN"' EXIT
  "${CXX:-c++}" -std=c++20 -O2 cpp/motion_test.cpp -o "$BIN/motion"
  "$BIN/motion"
  "${CXX:-c++}" -std=c++20 -O2 cpp/cal_gearbox_test.cpp -o "$BIN/cal-gearbox"
  "$BIN/cal-gearbox"
  "${CXX:-c++}" -std=c++20 -O2 cpp/hu_imu_test.cpp -o "$BIN/hu-imu"
  "$BIN/hu-imu"
  "${CXX:-c++}" -std=c++20 -O2 cpp/hu_native_test.cpp -o "$BIN/hu-native"
  "$BIN/hu-native"
  "${CXX:-c++}" -std=c++20 -O2 -DVD_TEST_CLOCK -DVD_MOCK_RENDERER -Itests/mock cpp/core.cpp cpp/production_test.cpp -o "$BIN/test"
  "$BIN/test"
  "${CXX:-c++}" -std=c++20 -O2 -Itests/mock cpp/core.cpp cpp/test.cpp -o "$BIN/bench"
  "$BIN/bench"
  ;;
--real)
  RF="${REVFORGE_DIR:-$HOME/Documents/Code/VirtualDrive/.sound-cache/revforge/source}"
  cmake -S "$ROOT" -B "$ROOT/build-production-native" -DREVFORGE_DIR="$RF" -D CMAKE_BUILD_TYPE=Release -D VD_TEST_CLOCK=ON
  cmake --build "$ROOT/build-production-native" --target vd_production_test --parallel "${JOBS:-4}"
  "$ROOT/build-production-native/vd_production_test"
  ;;
*) echo 'Usage: test-production.sh --mock|--real' >&2; exit 2;;
esac
