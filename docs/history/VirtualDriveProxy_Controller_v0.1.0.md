# VirtualDrive Proxy Controller 0.1.0

Independent Android phone application (`com.virtualdrive.proxy.controller`). Installs into `~/Documents/Code/VirtualDriveProxy/android-controller`. No change to existing WASM source, Gradle project VirtualDrive, or Companion App. No Android Auto manifest / CAL / MediaSession, no audio engine on phone. The currently built Revforge WASM stays the audio engine on proxy. First version is explicitly stationary/DHU only.

## Build/install

```
cd ~/Downloads
unzip -o VirtualDriveProxy_Controller_v0.1.0.zip
bash VirtualDriveProxy_Controller_v0.1.0/apply.sh --install
```

JDK 17, Android SDK 36, Gradle wrapper 8.9, AGP 8.2.2, OkHttp 4.12.0. Same SDK/toolchain generation as current Android project; Internet needed to fetch uncached Gradle dependencies. `--build` makes APK without installing; `--source-only` only copies source. `ANDROID_SERIAL=...` selects device. APK copied to Downloads. No APK binary included because Android SDK/Gradle unavailable in authoring environment.

## Offline end-to-end UI test with mock (not audio)

```
cd ~/Documents/Code/VirtualDriveProxy/android-controller
python3 -m venv .venv
.venv/bin/python -m pip install 'websockets>=13,<17'
.venv/bin/python tools/mock_proxy.py
```

Separate terminal: `adb reverse tcp:8765 tcp:8765` then enter `127.0.0.1:8765` in app, or enter `10.0.2.2:8765` in emulator. Connect, confirm trusted LAN, move gain slider and Apply, Hold, Arm, Stop. All values fake. Probe-only: restart server with `--probe`. `adb reverse --remove tcp:8765` cleans up. No proxy required. No automatic connection or arm, polling only foreground. Mock binds loopback only.

## Actual aa-proxy (later)

Upload probe first using existing `tools/lab-connect.sh probe "$PROXY"` from parent directory, then connect app using proxy dashboard IPv4 address. For renderer, upload `revforge` instead of probe. Explicitly enable bench-enabled in proxy config, start media PCM and provide fresh speed; Hold only stationary/DHU if necessary. Arm lasts at most 60 s; no automatic rearm. Gain 0–25 is the current WASM contract, not 0–100. Crossplane V8 is the only renderer preset exposed now. If connection closes, proxy might remain armed until its lease expires; use STOP and verify response before leaving, or stop media. No preset or advanced physics controls until hook supports them. No independent PCM generation without music frames yet. Never use bench controls while driving.

Protocol from aa-proxy source: `/ws`, `type=script_event`, `topic=virtualdrive.control`, payload string; reply `type=event`, same topic, JSON encoded as string. No subscription needed. Only direct replies are processed, one outstanding request at a time except STOP can queue immediately. Unencrypted `ws` restricted to explicit private IPv4 addresses and user confirmation; `wss` uses normal certificate validation. No credentials, no cloud, no background service. Connection status is not proof of rendering; actual hardware test pending.
