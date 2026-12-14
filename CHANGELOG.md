# Changelog

## Unreleased

- Gate development binary uploads on explicit repository configuration pending redistribution review.
- Add ESP32, ESP32-C3 and ESP32-S3 PlatformIO profiles with 4, 8 and 16 MiB A/B layouts.
- Add a BS 444 GATT driver, health measurement schema, local user matching and an NVS-backed export queue.
- Add RUNALYZE Personal API transport, bounded retries and manual recovery of uncertain exports.
- Add protected WLAN provisioning, EN/DE local administration, diagnostics and signed OTA.
- Verify local firmware builds and factory boot in Espressif QEMU, and add Chromium coverage with desktop and mobile previews.
- Verify a compiled ESP32-C3 OTA package with a temporary P-256 key and add host coverage for REST input validation.
- Document the official RUNALYZE body-composition contract, including its date-only behavior.
- Add a rootless pip bootstrap and pin resolved framework and loader packages.

See the [test report](docs/TEST_REPORT.md) for verification and the [roadmap](docs/ROADMAP.md) for open items.
