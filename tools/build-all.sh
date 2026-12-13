#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
export PATH="$HOME/.cargo/bin:$PATH"
mode=${1:---build};case "$mode" in --build|--install|--wasm-only) ;; *) echo 'Usage: build-all.sh [--build|--install|--wasm-only]';exit 2;;esac
command -v wasm-tools >/dev/null || { echo 'wasm-tools missing: cargo install wasm-tools --locked';exit 1; }
# Do not modify host sources, cached SDK, native renderer or Android project.
HOST="${AA_PROXY_ROOT:-$HOME/Documents/Code/aa-proxy-rs-dk}"
if [[ -f "$HOST/wit/world.wit" ]];then cmp -s wit/world.wit "$HOST/wit/world.wit" || { echo 'Host WIT mismatch: inspect before deploying';exit 2; };echo 'PASS local host WIT match';else echo 'NOTE: local host WIT not found; verify before upload';fi
bash tools/test-physics.sh
bash tools/lab-build.sh --probe
bash tools/lab-build.sh --revforge
bash tools/offline-check.sh
for f in dist/virtualdrive_probe.wasm dist/virtualdrive_revforge.wasm; do
  for i in app-services vehicle-data ws-events; do grep -q "aa:packet/$i" "$f.wit" || { echo "Missing import $i in $f";exit 1; }; done
done
if [[ "$mode" != --wasm-only ]];then bash android-controller/tools/build-apk.sh "$mode";fi
printf '\nArtifacts built. No WASM uploaded; use tools/lab-connect.sh explicitly.\n'
