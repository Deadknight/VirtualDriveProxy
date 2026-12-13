#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; BASE="${1:?Usage: upload.sh http://PROXY:8080 probe|revforge}";MODE="${2:-probe}"
case "$BASE" in http://*|https://*) ;;*) echo 'Provide explicit proxy URL';exit 2;;esac
case "$MODE" in probe|revforge) ;;*) exit 2;;esac
FILE="virtualdrive_${MODE}.wasm"; [[ -f "$ROOT/dist/$FILE" ]] || { echo 'Build component first';exit 1; }
curl -fsS -X PUT --data-binary "@$ROOT/dist/$FILE" "${BASE%/}/wasm-hooks/virtualdrive.wasm";echo
curl -fsS "${BASE%/}/wasm-hooks";echo
printf 'Verify loaded=true/error=null; reconnect AA after hook upload. The same virtualdrive.wasm slot is used for both builds.\n'
