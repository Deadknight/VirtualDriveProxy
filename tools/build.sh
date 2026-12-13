#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)";cd "$ROOT"
source "$ROOT/tools/wasi-layout.sh"
MODE="${1:---probe}";export PATH="$HOME/.cargo/bin:$PATH"
case "$MODE" in --probe|--revforge) ;; *) echo 'Usage: build.sh --probe|--revforge';exit 2;;esac
command -v rustup >/dev/null || { echo 'Install Rust via rustup first';exit 1; }
rustup target add wasm32-wasip2
FEATURES=();NAME=virtualdrive_probe.wasm
if [[ "$MODE" == --revforge ]];then
  RF="${REVFORGE_DIR:-$HOME/Documents/Code/VirtualDrive/.sound-cache/revforge/source}"
  SDK="${WASI_SDK_PATH:-}"
  [[ -n "$SDK" ]] && wasi_valid "$SDK" || { echo 'Set WASI_SDK_PATH to a valid official WASI SDK with p1 static C++ libraries.';exit 1; }
  TOOLCHAIN="$(wasi_toolchain "$SDK")"
  export VD_CPP_BUILD="$ROOT/build-wasi-p1" # new build directory; never reuse an incompatible CMake cache
  VD_WASI_LIB="$(wasi_cxx_lib "$SDK")";export VD_WASI_LIB
  echo "CMake toolchain: $TOOLCHAIN"
  echo "WASI C++ libraries: $VD_WASI_LIB"
  "$SDK/bin/clang++" --version
  cmake -S "$ROOT" -B "$VD_CPP_BUILD" -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DWASI_SDK_PREFIX="$SDK" -DREVFORGE_DIR="$RF" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY
  cmake --build "$VD_CPP_BUILD" --target vd_proxy_core --parallel "${JOBS:-4}"
  FEATURES=(--features renderer);NAME=virtualdrive_revforge.wasm
fi
cargo build --release --target wasm32-wasip2 ${FEATURES[@]+"${FEATURES[@]}"}
mkdir -p dist
STAGED="dist/$NAME.tmp"
trap 'rm -f "$STAGED" "$STAGED.wit"' EXIT
cp target/wasm32-wasip2/release/virtualdrive_proxy.wasm "$STAGED"
# A core wasm binary is NOT a component. Fail early if header or WIT is wrong.
python3 - "$STAGED" <<'PY'
import sys
from pathlib import Path
p=Path(sys.argv[1]);data=p.read_bytes()
assert data[:8]==b'\0asm\x0d\0\x01\0', 'Not a WASM component'
assert len(data)<=16*1024*1024,'aa-proxy hook upload limit exceeded'
print(f'Component: {p} ({len(data)} bytes)')
PY
if command -v wasm-tools >/dev/null;then wasm-tools validate --features component-model "$STAGED";wasm-tools component wit "$STAGED" > "$STAGED.wit";fi
mv "$STAGED" "dist/$NAME"
if [[ -f "$STAGED.wit" ]];then mv "$STAGED.wit" "dist/$NAME.wit";fi
printf 'Build complete: %s/dist/%s\n' "$ROOT" "$NAME"
