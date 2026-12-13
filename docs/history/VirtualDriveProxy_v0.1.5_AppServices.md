# VirtualDriveProxy v0.1.5 — App Services (experimental)

Baseline: Proxy v0.1.4 applied (including Controller); aa-proxy-rs source from `aap.zip` (1.3.0, Nov 30 snapshot). No Companion patch required. VirtualDrive Android v0.9.11 remains untouched.

## Install

```sh
cd ~/Downloads
unzip -o VirtualDriveProxy_v0.1.5_AppServices.zip
bash VirtualDriveProxy_v0.1.5_AppServices/apply.sh --install
bash VirtualDriveProxy_v0.1.5_AppServices/build-wasm.sh
```

APK application id unchanged, version 0.1.2. Existing manual WebSocket mode remains available; Companion IPC code and permission removed. Controller uses local TCP listener port 24120 while foreground. After initial key entry it starts listening on app open and retries a lost authenticated connection. It does not run a persistent background service. Manual mode requires disconnecting the reverse listener first.

Host patch is separate:

```sh
bash ~/Downloads/VirtualDriveProxy_v0.1.5_AppServices/apply.sh --host /actual/path/to/aa-proxy-rs
```

Use the real source tree path. Check on the supported Linux build environment:

```sh
cargo fmt --check # if formatting required, run cargo fmt after applying the patch
cargo check --tests
cargo check --no-default-features
cargo test --lib app_services::tests
# USB gadget build example, use the existing board toolchain/deployment workflow:
cargo build --release --no-default-features --features wasm-scripting
```

Do not install a desktop binary on the dongle. Keep an existing host binary and hook backup. New hooks import `aa:packet/app-services`; they require the patched host. Existing WIT world exports and the `aa:packet/host` interface were not changed. Old components should still link with the extended host (runtime compatibility not yet tested). `build-wasm.sh` saves legacy artifacts to Downloads before overwriting dist.

## Pairing / offline test

Generate one local key (do not post it or include it in reports):

```sh
cd ~/Downloads
(umask 077; set -C; openssl rand -hex 32 > virtualdrive-app.key)
adb forward tcp:24120 tcp:24120
python3 VirtualDriveProxy_v0.1.5_AppServices/mock_reverse.py --key-file virtualdrive-app.key
```

If key already exists, reuse it. Enter the 64 hex characters from the private key file into the app's Pairing key field; tap Auto connect (no IP). Mock provides status, gain, hold, arm, stop but not sound. `adb forward --remove tcp:24120` after test.

On the actual proxy, securely copy the SAME key file using your existing SSH / provisioning method and install it as `/etc/aa-proxy-rs/app-keys/virtualdrive.key` (directory 0700, file 0600, readable by the aa-proxy process). Name must match the actual script file stem `virtualdrive.wasm`. Do not enable globally for other scripts. If host runs as non-root, use appropriate file ownership. With patched host and new hook loaded, reconnect wireless Android Auto in MITM mode and open Controller. The host uses the current inbound phone TCP peer, not an IP entered by user. A key is required for each registered script. This first implementation does not initiate direct AA server mode, wired USB or loopback connections. Manual WS remains for those modes and for existing unpatched hosts.

## WIT and transport

`aa:packet/app-services.register-service(port: u16, topic: string) -> bool` registers one reverse service per live WASM script, on ports 24120–24151, bounded topic. Host reserves only one service per port, ignores collisions, at most 8 workers. No app arbitrary TCP destinations or general-purpose REST proxy. Registration is in-memory; it is removed on reload/destroy. Each worker is scoped to active inbound wireless MITM session, canceled on session cleanup. It uses Tokio TCP independent of native IO backend, no change to Companion ports. Host sends commands ONLY to the declaring WASM's existing `ws-script-handler`, discards packet effects of app calls. No change to PCM renderer, lab enable/lease, gain clamp or vehicle/call safeguards.

Protocol AAP-APP-1: phone starts with random nonce, host returns its random nonce + HMAC, phone authenticates in return. All requests/replies HMAC-SHA256 over session context and monotonically increasing sequence; bounded ASCII framing and hex-encoded UTF8. Pairing secret never transmitted. Payloads are **not encrypted**; use only trusted local networks. Pairing key is stored in private app preferences, not Android Keystore in this prototype. No auto arm; existing 60s bench limit remains. No guarantee of stop on link loss; lease may continue. No real driving until validated. Key change takes effect on next connection.

Future additions: explicit `on-app-event`/push events, timers, independent audio stream, encrypted transport, Android background lifecycle, general application manifests. Not included in this patch.

## Tests performed
- Host and Proxy patches applied to extracted exact baselines, second application idempotent, local edits rejected without overwrite.
- Java AppWire compiled and connected to Python mock with HMAC; status, gain 22, hold, arm, stop verified.
- XML and shell syntax checked. No Android SDK or Rust toolchain here: full Android build, host cargo check, actual WASM link and host runtime not verified. No actual aa-proxy device access. Do not treat this as a production-tested transport.
