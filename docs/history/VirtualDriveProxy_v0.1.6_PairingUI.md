# VirtualDriveProxy v0.1.6 — App Services pairing UI

Host-only incremental patch, based on successfully compiled v0.1.5 host and the original `aap.zip` web source. Does not change WIT, WASM, APK, renderer or Companion. Already installed legacy 64-hex keys remain compatible.

## Apply

```bash
cd ~/Downloads
unzip -o VirtualDriveProxy_v0.1.6_PairingUI.zip
bash VirtualDriveProxy_v0.1.6_PairingUI/apply.sh --host
```

Default host path: `/Users/edo/Documents/Code/aa-proxy-rs-dk`. Override by passing a path after `--host` or `AA_PROXY_ROOT`. Use the same successful Linux host build/deployment workflow as v0.1.5 (do not build native macOS). Run `cargo check --tests`, `cargo check --no-default-features`, `cargo test --lib app_services::tests` in Linux before deployment. Compile web assets into the host as usual. Restart host, load the existing v0.1.5 `virtualdrive.wasm`, refresh dashboard.

## Pairing

Every live WASM script calling `app-services.register-service` automatically gets a new WASM config section: `WASM: <script-id> — App pairing`. No new WIT import required. This is a host-managed UI entry, not a guest-provided ordinary config value.

1. Open the aa-proxy dashboard on a trusted local admin connection.
2. In the VirtualDrive App pairing section select Generate key. Browser uses crypto.getRandomValues (32 bytes, 64 hex digits).
3. Copy and paste into the existing VirtualDrive Proxy APK Pairing key field. If using an HTTP dashboard, Copy may fall back to browser selection; use normal copy. Transfer the key securely to the phone; do not put it in chats or logs.
4. Save pairing on dashboard, then Auto connect (no IP) in APK. The dashboard clears the field; refresh to see configured status. Wireless MITM connection required, as before. No new APK or WASM build.
5. Revoke explicitly deletes the key. Generate a new key and repeat to rotate. Blank field or global Save never changes pairing. Old manually installed key can still be used if already known; no need to rotate unless desired.

Security: special write-only provisioning field uses existing config-entry route. Key stored internally in `/etc/aa-proxy-rs/app-keys/<script-id>.key` (0600, private directory 0700), not ordinary WASM TOML or guest config. Existing normal config API and update responses return blank for the field; special update values redacted from host config logs. Atomic write/rename. Each request rechecks current key; rotation/revocation rejects old session's next request, but an already dispatched request can complete. Revocation is not an emergency motor stop; explicitly stop motor first. Bench lease retained (60 s max).

Dashboard is an administrative interface; this patch does NOT add authentication or HTTPS to it. HTTP provisioning and reverse payloads are not encrypted. Use only a trusted local network/admin dashboard, do not expose it publicly. A dashboard user can change pairing; keys are not recoverable from the pairing field, rotate if lost. If an existing pairing directory has unsafe permissions, the update is rejected instead of making the directory public. Existing v0.1.5 key reader is unchanged. This is a lab-only transport, not a production pairing system.

## Tests

- Exact baseline install, idempotence, conflict guard and shell syntax passed.
- JavaScript syntax and Node mock DOM tests: secure random generation, copy, dedicated save, revoke, malformed key rejection, and global save omission passed.
- Rust unit tests added for provisioning and permissions, invalid paths/key, blank no-op, replacement, and revoke. Rust toolchain unavailable in preparation environment; not executed here. Linux host compile and browser/device integration are pending.
