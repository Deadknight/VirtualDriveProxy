#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
export PATH="$HOME/.cargo/bin:$PATH"
command -v wasm-tools >/dev/null || { echo 'wasm-tools missing';exit 1; }
mkdir -p "$HOME/Downloads"
REPORT="$HOME/Downloads/VirtualDriveProxy-offline-$(date +%Y%m%d-%H%M%S).log"
{
 echo "Offline artifact validation (no aa-proxy network calls)"
 rustc --version;wasm-tools --version
 for mode in probe revforge;do
  f="dist/virtualdrive_$mode.wasm"
  if [[ ! -f "$f" ]];then echo "MISSING $f (build first)";if [[ "$mode" == probe ]];then exit 1;fi;continue;fi
  echo "=== $f ==="
  wc -c < "$f";shasum -a 256 "$f"
  wasm-tools validate --features component-model "$f"
  wasm-tools component wit "$f" > "$f.wit"
  for symbol in on-create on-destroy custom-configs on-config-changed modify-packet ws-script-handler;do
   grep -q "export $symbol:" "$f.wit" || { echo "Missing export $symbol";exit 1; }
  done
  cat "$f.wit"
  echo "PASS component structure and expected guest exports: $mode"
 done
} 2>&1 | tee "$REPORT"
echo "Report: $REPORT"
