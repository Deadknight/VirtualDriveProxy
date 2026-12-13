#!/usr/bin/env bash
# Source this helper; stdout functions return a single path or failure.
wasi_toolchain() {
  local sdk="$1" f
  for f in "$sdk/share/cmake/wasi-sdk-p1.cmake" "$sdk/share/cmake/wasi-sdk.cmake"; do
    if [[ -f "$f" ]]; then printf '%s\n' "$f"; return 0; fi
  done
  return 1
}
wasi_cxx_lib() {
  local sdk="$1" d reported
  # SDK 33/34 introduced exception-model multilibs. Renderer is built with
  # -fno-exceptions, so select noeh, never the eh or threads/p2/p3 variants.
  for d in "$sdk/share/wasi-sysroot/lib/wasm32-wasip1/noeh" "$sdk/share/wasi-sysroot/lib/wasm32-wasi/noeh";do
    if [[ -f "$d/libc++.a" && -f "$d/libc++abi.a" ]];then printf '%s\n' "$d";return 0;fi
  done
  # Older SDKs use a flat target directory. If the driver reports a library,
  # accept only a p1 directory with a matching libc++abi and no EH variant.
  reported="$("$sdk/bin/clang++" --target=wasm32-wasip1 -fno-exceptions -fno-rtti -print-file-name=libc++.a 2>/dev/null || true)"
  if [[ "$reported" == /* && -f "$reported" ]];then
    d="$(dirname "$reported")"
    case "$d" in "$sdk"/share/wasi-sysroot/lib/wasm32-wasip1|"$sdk"/share/wasi-sysroot/lib/wasm32-wasip1/noeh|"$sdk"/share/wasi-sysroot/lib/wasm32-wasi|"$sdk"/share/wasi-sysroot/lib/wasm32-wasi/noeh)
      if [[ -f "$d/libc++abi.a" ]];then printf '%s\n' "$d";return 0;fi;;
    esac
  fi
  for d in "$sdk/share/wasi-sysroot/lib/wasm32-wasip1" "$sdk/share/wasi-sysroot/lib/wasm32-wasi";do
    if [[ -f "$d/libc++.a" && -f "$d/libc++abi.a" ]];then printf '%s\n' "$d";return 0;fi
  done
  return 1
}
wasi_valid() {
  [[ -x "$1/bin/clang++" && -x "$1/bin/llvm-ar" ]] && wasi_toolchain "$1" >/dev/null && wasi_cxx_lib "$1" >/dev/null
}
wasi_find() {
  local root="$1" f sdk
  if wasi_valid "$root";then (cd "$root" && pwd);return 0;fi
  [[ -d "$root" ]] || return 1
  while IFS= read -r -d '' f;do
    sdk="${f%/share/cmake/*}"
    if wasi_valid "$sdk"; then (cd "$sdk" && pwd);return 0;fi
  done < <(find "$root" -maxdepth 5 -type f \( -name 'wasi-sdk-p1.cmake' -o -name 'wasi-sdk.cmake' \) -print0)
  return 1
}
