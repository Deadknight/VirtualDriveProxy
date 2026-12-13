# VirtualDriveProxy v0.1 — separate project, stationary lab only

Two build modes for aa-proxy-rs 1.3.0 using the **exact `wit/world.wit` in the supplied aap.zip**. Independent controller (WebSocket CLI + local browser UI); no changes to aa-proxy or Companion App sources and no automatic installation. The real VirtualDrive app remains available separately. The companion source `src.zip` contains plugin discovery/AIDL, plugin contract data keys, `SCRIPT_EVENT` via VEC or WebSocket. A separate APK plugin can implement that contract later; there is no need to modify Companion itself. This package does not contain an Android controller APK yet.

## Source-grounded protocol
- `src/mitm.rs` runs WIT `modify-packet` on both endpoint legs, before built-in processing. The WIT includes endpoint (`head-unit`/`mobile-device`) but not `PacketFlow`; only HU leg and known sink message types are eligible for the bench mixer. No assumption that `modify-context.audio-channels` is media-only; it is populated conditionally by `audio_max_unacked`. The renderer parses actual service discovery protobuf fields from `src/protos/protos.proto` (service ID, media codec, stream type, format, sensor service) instead. Probe counters are only candidates, not channel identification.
- Media type 3, PCM codec 1, 16-bit 44.1/48k mono/stereo, exactly one unambiguous advertised media sink and one configuration, verified setup + start configuration index 0. AA DATA payload is 2-byte message ID + 8-byte big-endian PTS + little-endian PCM16, per media_tap/BT bridge. Only complete frames, never fragmentation or AAC. No channel creation, no `send()`, no ACK changes, no packet drop.
- Only replaces PCM bytes in existing music packets, keeps PTS, length, flags, channel and message ID. Head-unit guidance/system/telephony/phone channel data is not modified and disarms the mixer. Voice/focus-loss/new session/stop/stale speed disarm too. Not a full safety state machine: host does not expose flow or guarantee notification coverage, and the prototype is NOT safe for real driving until independent navigation/call/alert and multi-client validation. Fail open (forward original) on unsupported inputs. Limited 25% motor amplitude, saturating sum with original music; no silent packet synthesis.
- `SensorBatch.speed_data.speed_e3` is m/s × 1000. Native engine uses same patched Revforge C ABI (`revforge_sound_set_virtualdrive_mix`) and crossplane V8 preset; road/wind/gearbox disabled. Initial simple six-gear RPM/load logic, not Android's full physics. No Engine Simulator/Engine Audio ports yet. No WAV assets required for the Revforge path.
- The Rust/WIT guest has two configurations: `--probe` only observes/counters and returns status; `--revforge` calls the exact C++ packet/mixer core through C ABI. No audio modification until `bench-enabled=true` and explicit arm. Bench lease max 60 s, normally speed timeout 2s. Optional explicit hold of last recent speed (within 10s), 60s max, DHU only; cleared on stop/new session/focus loss. Cannot arm without successful media start/focus and valid speed. Re-arm manually after safety stop, no automatic recovery.

## 1. Setup in Downloads, no dependency on Companion
```
cd ~/Downloads
unzip -o VirtualDriveProxy_v0.1.zip
cd VirtualDriveProxy_v0.1
```
Requires Rust installed via rustup (current stable), CMake + C++20 compiler for host/renderer. Run `bash tools/host-test.sh` against existing patched VirtualDrive Revforge source (override `REVFORGE_DIR` if needed). No downloads of Revforge or changes to it by these scripts. The exact source in user archive with v0.7.2 patch was compiled in this environment; tests passed.

## 2. First run: observe-only WIT component
```
bash tools/build.sh --probe
```
Rust target is `wasm32-wasip2` (component, not core wasm). Cargo downloads dependencies if missing. If `wasm-tools` installed, script validates component and dumps WIT. Exact WASM build not tested here (no Rust or WASI SDK). Do not deploy an unvalidated output. Proxy must have `wasm-scripting` compiled/enabled; dashboard should expose `/wasm-hooks`. Set `PROXY` to your actual lab dongle web URL; no invented address.
```
export PROXY=http://YOUR_PROXY:8080
bash tools/upload.sh "$PROXY" probe
```
Upload intentionally targets only `virtualdrive.wasm`; both build modes use same filename to avoid duplicate processing. Check dashboard `loaded=true` and no error after hot reload; reconnect Android Auto after hook is loaded. No change to other hooks. Do not publish the proxy web/WS port to the internet; there is no added auth layer.

## 3. Controller
```
python3 -m pip install websocket-client   # inside your active venv if not present
export WS=ws://YOUR_PROXY:8080/ws
python3 tools/control.py "$WS" status
```
Alternatively open `controller.html` on Mac (or serve `python3 -m http.server 8765 --bind 127.0.0.1` and open http://127.0.0.1:8765/controller.html). Enter real proxy websocket URL. `virtualdrive.control` topic matches existing host `script_event` envelope; status response returned directly. Observe-only reports counters and context channel IDs, never changes audio. Counter values may include non-media packets: proof of hook loading, not proof of PCM.

## 4. Physical Revforge WASM candidate (after probe succeeds)
Install official wasi-sdk (>=25 with C++20 support) from https://github.com/WebAssembly/wasi-sdk/releases, extract and export `WASI_SDK_PATH` (actual directory). The cross link between Rust wasm32-wasip2 and WASI C++ libraries needs device/toolchain validation. Use official release matching Mac arch. Default proxy wasm memory limit in the supplied source is 5 MiB; Revforge component may need more. For isolated lab only, consider `wasm_script_memory_limit_mb=32` if the device has enough memory and loading fails from memory limit. This package never edits proxy settings, never relaxes packet deadlines, never increases limits automatically.
```
export WASI_SDK_PATH=/actual/path/to/wasi-sdk
bash tools/build.sh --revforge
bash tools/upload.sh "$PROXY" revforge
```
Check hook load; reconnect AA. Start YouTube Music (normal media). Status should show a negotiated `media_channel`, `rate`, `channels`, `started=true`, `focus=true` and speed. Enable `bench-enabled` in the VirtualDrive hook custom config on proxy dashboard. In DHU send speed 10 and immediately optionally hold:
```
python3 tools/control.py "$WS" hold-bench
python3 tools/control.py "$WS" arm-bench
python3 tools/control.py "$WS" status
python3 tools/control.py "$WS" gain 12
python3 tools/control.py "$WS" stop
```
If media uses AAC, multiple formats, fragmented frames, no live speed, or no focus, prototype may refuse mixing by design. Do not change safety gates to force it. Do not use for on-road testing. To remove: dashboard delete `virtualdrive.wasm` or `curl -fsS -X DELETE "$PROXY/wasm-hooks/virtualdrive.wasm"`. To return to observe-only re-upload probe.

## 5. Next work
A: confirm probe guest load and WIT/wasmtime compatibility; gather service discovery, PCM formats and packet frequency. B: cross-compile actual physical guest, measure execution time, packet deadline/CPU and memory on actual dongle; compare audio while music and while no stream. C: move advanced physics/gearbox and presets, Engine Simulator (Rust) then Engine Audio. D: implement standalone controller APK and optional separate Companion plugin (not a modification of Companion), using existing `IAAProxyPlugin` interface and `SCRIPT_EVENT`. E: host-side flow-aware mixer/fragment reassembly, explicit playback clock & negotiated media stream for engine-only, safe call/alert/navigation gating, session teardown and multi-client tests. WIT v1 has no periodic guest render callback or reliable media-channel creation API; cannot promise engine audio without incoming media PCM. Do not touch guidance, telephony or safety channels. AAOS stays postponed.

## Verification / licensing
Native C++ source, including packet selection, actual Revforge render and mixing, passed host tests (see TEST_RESULTS.txt). No actual WASM component binary built here, no upload/device/AA/YouTube Music test; no proxy host change. WIT copied verbatim from user-supplied aa-proxy (GPLv2 license included); Revforge remains in existing MIT-licensed local checkout. Review licensing before distributing combined components. No Companion code copied.
