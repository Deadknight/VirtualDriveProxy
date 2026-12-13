#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
source "$ROOT/tools/wasi-layout.sh"
if [[ -n "${WASI_SDK_PATH:-}" ]];then
  wasi_find "$WASI_SDK_PATH" || { echo "Invalid WASI_SDK_PATH: $WASI_SDK_PATH (need p1 CMake toolchain, clang++, libc++/libc++abi)" >&2;exit 2; }
  exit 0
fi
[[ "$(uname -s)" == Darwin ]] || { echo 'Set WASI_SDK_PATH manually on non-macOS' >&2;exit 2; }
ARCH="$(uname -m)"
case "$ARCH" in
 arm64) SHA=9c59398106b417f8f14913380fdf0097a8cc0ff4af9eb3ce0065a859e88d49e9;;
 x86_64) SHA=87d27fa8adc68dee59bfbf2e22a6d34ef717c34d6bf1d8af2a56fc929d9ce0eb;;
 *) echo 'Unsupported host architecture' >&2;exit 2;;
esac
NAME="wasi-sdk-34.0-$ARCH-macos"
CACHE="$ROOT/.toolchains"; mkdir -p "$CACHE" "$HOME/Downloads"
# Prefer exact SDK directory, then nested archive layouts from this release.
for candidate in "$CACHE/$NAME" "$CACHE/wasi-sdk-34.0" "$CACHE/extracted-$NAME";do
  if sdk="$(wasi_find "$candidate")";then printf '%s\n' "$sdk";exit 0;fi
done
ARCHIVE="$HOME/Downloads/$NAME.tar.gz"
if ! [[ -f "$ARCHIVE" ]] || ! printf '%s  %s\n' "$SHA" "$ARCHIVE" | shasum -a 256 -c - >&2;then
  curl --fail --location --retry 2 --output "$ARCHIVE.part" "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-34/$NAME.tar.gz" >&2
  printf '%s  %s\n' "$SHA" "$ARCHIVE.part" | shasum -a 256 -c - >&2
  mv "$ARCHIVE.part" "$ARCHIVE"
else echo "Reusing verified $ARCHIVE" >&2;fi
# Extract into a dedicated directory; do not assume tarball root name.
DEST="$CACHE/extracted-$NAME";mkdir -p "$DEST"
tar -xzf "$ARCHIVE" -C "$DEST" >&2
if sdk="$(wasi_find "$DEST")";then printf '%s\n' "$sdk";exit 0;fi
echo "No usable WASI SDK found under $DEST" >&2
find "$DEST" \( -name 'wasi-sdk*.cmake' -o -name 'libc++.a' -o -name 'libc++abi.a' -o -name clang++ -o -name llvm-ar \) -print >&2
# Print per-candidate detection status, including symlink executables.
while IFS= read -r -d '' f;do
  sdk="${f%/share/cmake/*}"
  echo "candidate=$sdk" >&2
  ls -l "$sdk/bin/clang++" "$sdk/bin/llvm-ar" >&2 || true
  echo "toolchain=$(wasi_toolchain "$sdk" || echo missing); cxx=$(wasi_cxx_lib "$sdk" || echo missing)" >&2
done < <(find "$DEST" -maxdepth 5 -name 'wasi-sdk-p1.cmake' -print0)
exit 1
