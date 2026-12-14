# Development status

Updated 2026-12-14. The working tree holds a development implementation. The [test report](TEST_REPORT.md) is the authoritative verification record.

## Implemented in source

- PlatformIO candidate targets for ESP32, C3 and S3 with A/B partitions for 4, 8 and 16 MiB flash.
- Medisana BS 444 candidate discovery, configured device connection, frame pairing, time conversion, history toggle and bounded session diagnostics.
- Profile routing including local guest and manual review, persistent NVS measurement storage and export status, peer-specific replay floor when rotating finalized history.
- Local password-protected Wi-Fi setup and recovery, English/German UI, versioned REST API, and credential-free settings/profile snapshot.
- RUNALYZE HTTPS transport and payload, test ping, rate-limit retry, uncertain delivery review and per-token revision.
- Signed update validation and transfer for manual upload and GitHub Releases. CI and signed release staging, application/factory packaging and tests.

## Verified here

Local Git, PlatformIO and toolchains are working on x86_64 Debian. The tests cover the portable C++ domain, mocked transport and NVS, the actual ArduinoJson-based input validators, the Python build and release tools, and the browser UI with a synthetic API. Espressif QEMU checks factory-image startup before radio initialization. A compiled ESP32-C3 development image was also packaged with a temporary P-256 key and verified independently using OpenSSL. Follow the [test report](TEST_REPORT.md) for per-target results.

## Known gaps

First setup requires USB/UART input. Browser setup starts after provisioning. The live-only BS 444 path needs an initialized clock to identify fresh readings confidently. A cold start without network can still miss live readings if the scale waits for the clock write. Devices may differ in indications, bonding or stored history behavior. A/B firmware selection is implemented, automatic rollback is unverified. The baseline writes sensitive data to ordinary ESP32 flash and serves local HTTP. MQTT/Home Assistant, browser-based installation, persistent log storage, automatic upgrade checks, native management HTTPS, screenshots from a physical device and a stable public release are pending.

No ESP32 or scale is attached. Before any flash or live export, confirm the exact device, get the owner's approval for writing flash, and obtain separate permission for real RUNALYZE writes. Source publication does not imply a firmware release or hardware validation.
