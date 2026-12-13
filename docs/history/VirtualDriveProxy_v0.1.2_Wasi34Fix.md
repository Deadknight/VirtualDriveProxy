# VirtualDriveProxy v0.1.2 — WASI SDK 34 layout fix

Requires applied v0.1.1 (probe built successfully). Default project: `/Users/edo/Documents/Code/VirtualDriveProxy`. Supports `VD_PROXY_PROJECT` override. No aa-proxy connection needed for local builds or artifact validation.

```sh
cd ~/Downloads
unzip -o VirtualDriveProxy_v0.1.2_Wasi34Fix.zip
bash VirtualDriveProxy_v0.1.2_Wasi34Fix/apply.sh --revforge
cd /Users/edo/Documents/Code/VirtualDriveProxy
bash tools/offline-check.sh
```

SDK 34 uses `wasi-sdk-p1.cmake` and `wasm32-wasip1` libraries. Reuses extracted SDK or verified archive in Downloads. No need to redownload the probe, wasm-tools or SDK. Uses a separate build-wasi-p1 CMake cache, links static p1 C++ archives into Rust wasm32-wasip2 component, stages artifact before validation. Actual cross-build/link and host instantiation remain unverified. `offline-check.sh` checks existing components, not host ABI linkage or audio runtime behavior. `MISSING revforge` means render not ready.

No host uploads until aa-proxy available. Then `bash tools/lab-connect.sh probe http://YOUR_PROXY` and `bash tools/lab-connect.sh status http://YOUR_PROXY`. Keep renderer bench-only; no real driving.
