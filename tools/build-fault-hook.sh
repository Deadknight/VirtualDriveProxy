#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PATH="$HOME/.cargo/bin:$PATH"
cd "$ROOT"
rustup target add wasm32-wasip2
cargo build --manifest-path tests/fault-hook/Cargo.toml --target-dir "$ROOT/build-fault-hook" --target wasm32-wasip2 --release
mkdir -p dist
cp build-fault-hook/wasm32-wasip2/release/virtualdrive_fault_hook.wasm dist/virtualdrive_fault_hook.wasm
wasm-tools validate --features component-model dist/virtualdrive_fault_hook.wasm
printf '%s\n' 'Intentional fault hook built; never deploy except on disconnected DHU test rig.'
