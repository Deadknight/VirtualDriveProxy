#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
export PATH="$HOME/.cargo/bin:$PATH"
export REVFORGE_DIR="${REVFORGE_DIR:-$HOME/Documents/Code/VirtualDrive/.sound-cache/revforge/source}"
mkdir -p "$HOME/Downloads"
MODE="${1:---probe}"
case "$MODE" in --probe|--revforge) ;; *) echo 'Usage: lab-build.sh --probe|--revforge';exit 2;;esac
LOG="$HOME/Downloads/VirtualDriveProxy-${MODE#--}-$(date +%Y%m%d-%H%M%S).log"
{
 if [[ "$MODE" == --revforge ]];then WASI_SDK_PATH="$(bash tools/setup-wasi.sh)" || { echo "SDK setup failed; build not started";exit 1; }; export WASI_SDK_PATH; echo "WASI_SDK_PATH=$WASI_SDK_PATH"; fi
 bash tools/build.sh "$MODE"
} 2>&1 | tee "$LOG"
echo "Log: $LOG"
