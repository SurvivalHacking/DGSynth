# Network access

DG-SYNTH uses a plain HTTP server on port 80. Use it on a trusted LAN or
behind a VPN / an authenticated HTTPS reverse proxy. Do not expose port 80
directly to the Internet. This patch does not add TLS or protect against
traffic interception, a compromised router, or denial of service.

## Configure a device-specific key

An empty `PV_WEB_TOKEN` now **disables API and SD-card access** instead of
allowing anonymous access. Local touch, encoders, MIDI and audio still work.
The public browser pages load, but protected requests return 503 until a key
is configured. A configured but missing/incorrect key returns 401.

Create `SKETCH/dg_synth/wifi_config.local.h` on your own computer:

```cpp
#pragma once
#define PV_WEB_TOKEN "REPLACE_WITH_A_UNIQUE_LONG_RANDOM_KEY"
```

Replace the example with a unique, long random value before building. This
local file is ignored by Git. Never publish your real key or WiFi password.
The browser asks for the key and keeps it in `sessionStorage` for that tab.

## HTTP contract

- Access by the device IP, `dgsynth-XX`, or `dgsynth-XX.local`, on port 80.
  Other Host names are rejected. A reverse proxy must preserve a permitted
  upstream Host and must not forward arbitrary public requests.
- APIs and SD file operations require `X-DG-Token`.
- Mutations require POST and `X-DG: 1`. An Origin, when present, must match
  the request Host. No cross-origin CORS access is advertised.
- Only `/fs/get` also accepts legacy `k` query authentication, to retain
  native browser downloads and audio streaming. Such URLs contain a secret;
  do not share or log them. Responses use `no-store` and `no-referrer`.
- The file manager rejects ambiguous FAT path components ending in a dot
  or space, as well as traversal, control characters and invalid separators.

These are application-level controls; plain HTTP still exposes the key and
content to a party able to observe the connection. For remote use, provide
transport protection outside the device. An authenticated user can still
delete files and overwrite presets as intended by the original application.

## Validation and reporting

Run `SKETCH/dg_synth/tools/run_security_checks.ps1`, or compile
`tools/security_check.cpp` with a C++17 compiler and run
`node SKETCH/dg_synth/tools/security_web_check.cjs`. CI runs the same native
C++ cases on Ubuntu. They cover policy and browser request generation;
they do not replace an ESP32 firmware build or testing the actual HTTP server.
Keep the Espressif Arduino core and its networking dependencies maintained.

For new security reports, use the upstream repository's private reporting
facility if available, or ask the maintainer for a private channel. Avoid
publishing device credentials or user data in issues or pull requests.
