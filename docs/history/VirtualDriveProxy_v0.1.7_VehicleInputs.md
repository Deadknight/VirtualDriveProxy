# VirtualDriveProxy v0.1.7 — Vehicle inputs + WebSocket subscriptions

Base: aa-proxy host v0.1.6 PairingUI; guest and Controller v0.1.5 AppServices. No Companion patch. Keep pairing keys, build caches, compiled previous artifacts.

```sh
cd ~/Downloads
unzip -o VirtualDriveProxy_v0.1.7_VehicleInputs.zip
bash VirtualDriveProxy_v0.1.7_VehicleInputs/apply.sh --host
bash VirtualDriveProxy_v0.1.7_VehicleInputs/apply.sh --install
bash VirtualDriveProxy_v0.1.7_VehicleInputs/build-wasm.sh
```
Host path defaults to /Users/edo/Documents/Code/aa-proxy-rs-dk; build and test host on Linux using the previous working build workflow. With changed dependencies in the guest, Cargo.lock can update on build. Use the patched host for new guests, preserve old WASMs until device validation.

## WIT
`vehicle-data.get-sdr` returns original SDR protobuf bytes (not message ID); `get-state` returns live JSON (advertised sensor/input channels, observed phone requests, timestamp ages, original HU sensor values). `ws-events.subscribe(topic)` / `unsubscribe(topic)` register a guest for existing telemetry bus notifications, no web client required. `ws-script-handler(topic,payload)` receives notifications; notification return values and packet effects are discarded. `speed`, `location`, `odometer`, `tpms`, `battery`, `vehicle_energy_forecast`, `vehicle.raw`, `vehicle.input` are allowed. Topics remain subject to host producers/config. The existing bus can carry client-provided events; never use its payload as authenticated physical input. The renderer and shift logic use original HU packets, not bus payloads. The guest subscribes to speed, vehicle.raw and vehicle.input on-create and counts received notifications in `ws_events` status; subscriptions live only for the component instance. A single bounded broadcast consumer is used; lag can lose events. No exact delivery/cadence guarantee. The dashboard no longer calls WASM again for telemetry; non-telemetry hook replacements go straight to the requesting socket instead of rebroadcasting. Old binaries can still import the old interfaces, but old scripts depending on implicit per-dashboard telemetry callbacks need to opt in with the new WIT. No unrestricted arbitrary event subscriptions. No synthetic sensor requests are sent yet.

## Inputs
Controller: discover, manual/auto, shift up/down, real/virtual RPM, real/virtual/hybrid gear, media key learning. Only observed advertised media codes 87–90, pure reports, explicitly enabled, armed manual bench. Mapping is session scoped; mapped keys may be consumed rather than changing songs. No long-press split yet. RPM/gear may not be available on a given HU. Protocol gears 1–10 exposed in telemetry; first Revforge virtual gearbox has six ratios (real gears 1–6 map directly; other values use virtual fallback). Hybrid respects Park/Neutral/Reverse when fresh. Bench lease 60 seconds and freshness gates retained. BLE HID external keyboard F9/F10 works only with focused controller activity and enabled manual/armed mode; no background key interception, firmware or hardware included. Raw key/SDR discovery is not a guarantee all keys/sensors are accessible. Actual driving tests not authorized by this lab package.

## Verification
Native Revforge test passed (100 frames, manual/auto, bounded shifts, real gear, hybrid park, arm gate, PCM header/length, wrong leg, guidance, AAC, fragments, stale speed, focus loss, disconnect). Installer verified against reconstructed previous sources, twice. WIT text matches host/guest, source hashes verified. Linux Rust host, new WASM and Android APK have not been compiled here. WebSocket callback integration and real device tests remain pending.
