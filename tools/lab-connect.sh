#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
MODE="${1:-status}"; BASE="${2:-${PROXY:-}}"
if [[ -z "$BASE" ]];then read -r -p 'aa-proxy dashboard URL (e.g. http://192.168.x.x or http://host:port): ' BASE;fi
case "$BASE" in http://*|https://*) ;; *) echo 'Use complete dashboard URL';exit 2;;esac
BASE="${BASE%/}"; WS="${BASE/http/ws}/ws"
case "$MODE" in
 probe|revforge)
  command -v wasm-tools >/dev/null || { echo 'Install validator: cargo install wasm-tools --locked';exit 1; }
  FILE="dist/virtualdrive_${MODE}.wasm"
  wasm-tools validate --features component-model "$FILE"
  bash tools/upload.sh "$BASE" "$MODE"
  echo 'Check loaded=true and error=null before proceeding.';;
 status) curl -fsS "$BASE/wasm-hooks";echo;python3 tools/control.py "$WS" status;;
 *) echo 'Usage: lab-connect.sh probe|revforge|status [dashboard-url]';exit 2;;
esac
