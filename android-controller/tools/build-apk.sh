#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mode=${1:---build}; case "$mode" in --build|--install) ;; *) echo 'Usage: build-apk.sh [--build|--install]'; exit 2;; esac
if [[ "$(uname)" == Darwin ]]; then export JAVA_HOME="$(/usr/libexec/java_home -v 17)"; fi
if [[ -z "${ANDROID_HOME:-}" && -d "$HOME/Library/Android/sdk" ]]; then export ANDROID_HOME="$HOME/Library/Android/sdk"; fi
if [[ -n "${ANDROID_HOME:-}" ]]; then export PATH="$ANDROID_HOME/platform-tools:$PATH"; fi
java -version
bash gradlew :app:assembleDebug
APK="$PWD/app/build/outputs/apk/debug/app-debug.apk"
[[ -s "$APK" ]] || { echo 'APK not found'; exit 1; }
mkdir -p "$HOME/Downloads"
cp "$APK" "$HOME/Downloads/VirtualDriveProxy_Controller_v0.1.3-debug.apk"
echo "APK: $HOME/Downloads/VirtualDriveProxy_Controller_v0.1.3-debug.apk"
if [[ "$mode" == --install ]]; then
  args=(); [[ -z "${ANDROID_SERIAL:-}" ]] || args=(-s "$ANDROID_SERIAL")
  adb "${args[@]}" install -r "$APK"
  adb "${args[@]}" shell am start -n com.virtualdrive.proxy.controller/.MainActivity
fi
