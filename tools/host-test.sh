#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RF="${REVFORGE_DIR:-$HOME/Documents/Code/VirtualDrive/.sound-cache/revforge/source}"
cmake -S "$ROOT" -B "$ROOT/build-host" -DREVFORGE_DIR="$RF" -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/build-host" --target vd_proxy_test --parallel "${JOBS:-4}"
"$ROOT/build-host/vd_proxy_test"
