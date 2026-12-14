# Test report

Run date · 2026-12-14. Debian 13.8 on x86_64. All tests below were run locally. No physical ESP32 or scale was attached.

| Check | Result |
| --- | --- |
| Python tooling | Six tests passed. Checked flash partitions, deterministic embedded assets, UI IDs, documentation links, REST route coverage, version rules and signed manifest tampering. |
| Native C++ | Passed using Zig 0.15.2. Checked synthetic BLE frames, unit conversion, matching, payload construction, backoff, mocked HTTP/TLS configuration and NVS behavior. |
| Native REST configuration | Passed against ArduinoJson 7.4.2 with host adapter mocks. Checked field types, unsupported schema, address and value limits, token rotation, and public credential omission. |
| Bash and JavaScript | Syntax checks passed with Bash and Node.js 22.20.0. |
| Chromium UI | Passed with Playwright 1.66.0 against a local synthetic REST fixture. Checked German and English views, navigation, network and profile forms, changing the selected scale, history, and update status. Captured desktop and mobile previews. |
| Static analysis | cppcheck 2.17.1 in exhaustive mode passed for the portable domain, payload, version, NVS adapter and RUNALYZE transport with ESP-IDF stubs. |
| Rootless setup | Passed in a new venv and with simulated missing ensurepip. The fallback validated the pinned pip wheel before installing it. |
| Build and packaging | PlatformIO 6.1.19 built all nine targets with Arduino-ESP32 3.3.12 and esptool 5.4.0. All nine app images and nine factory images share firmware source commit `0c0b3be`. The app and factory headers and payload bytes were checked against the selected layout and the build outputs. All 18 firmware images passed SHA-256 verification. |
| Emulator | Espressif QEMU 9.2.2 (2026-11-09 build) loaded the factory images and reached the UART provisioning prompt. One parallel run on the classic ESP32 triggered a cache panic in the vendor SDK secondary-core startup before a successful reboot. A separate cold run of the same packaged image passed without a panic. Single-threaded TCG also produced watchdog timeouts and is excluded from the smoke test. These emulator results leave physical startup timing unverified. Radio, provisioning interaction, and steady-state operation are outside these tests. |
| Signed OTA packaging | An actual ESP32-C3 app built with a temporary P-256 trust anchor passed independent OpenSSL signature and image digest verification. No package was installed on a physical board. |
| Production RUNALYZE | Public Personal API schema reviewed. Live calls await separate user approval and hardware testing. |

The following sizes reflect PlatformIO's link-time calculation. Raw application binaries also include image headers, alignment and integrity metadata. Minimum free heap, dynamic radio/TLS memory pressure, and runtime stability remain hardware measurements.

| Profile | Static RAM | Flash used / OTA slot | QEMU first boot | Physical |
| --- | ---: | ---: | --- | --- |
| `esp32-4mb` | 115,632 B | 1,494,469 B / 1,933,312 B (77.3%) | Passed | Pending |
| `esp32-8mb` | 115,632 B | 1,494,469 B / 3,866,624 B (38.7%) | Passed | Pending |
| `esp32-16mb` | 115,632 B | 1,494,461 B / 7,798,784 B (19.2%) | Passed | Pending |
| `esp32c3-4mb` | 101,408 B | 1,561,487 B / 1,933,312 B (80.8%) | Passed | Pending |
| `esp32c3-8mb` | 101,408 B | 1,561,487 B / 3,866,624 B (40.4%) | Passed | Pending |
| `esp32c3-16mb` | 101,408 B | 1,561,507 B / 7,798,784 B (20.0%) | Passed | Pending |
| `esp32s3-4mb` | 110,920 B | 1,432,361 B / 1,933,312 B (74.1%) | Passed | Pending |
| `esp32s3-8mb` | 110,920 B | 1,432,361 B / 3,866,624 B (37.0%) | Passed | Pending |
| `esp32s3-16mb` | 110,920 B | 1,432,377 B / 7,798,784 B (18.4%) | Passed | Pending |

## Hardware test sequence

1. Probe the serial hardware and flash size, preserve existing data, obtain flash approval and test the matching 4 MiB or other actual device profile.
2. Provision through UART, exercise setup AP, hidden SSID, DHCP/static IP, loss of a configured SSID, fallback, mDNS, DNS failure and NTP outage.
3. Compare weight, body fields and timestamp with the scale display and a consented, redacted capture. Test profile IDs, guest, short active window, weight-only session, duplicate memory, out-of-order frames and disconnect during GATT.
4. Save offline readings, power-cut while adding a record and while persisting request state, and verify post-boot recovery. Exercise a full queue, damaged config or records and late/duplicate readings after rotations.
5. Exercise offline, TLS, invalid token, revoked token, 429, 5xx and interruption after request delivery. Verify with a mock first. Test production only after explicit approval.
6. Verify signed compatible OTA, a bad signature, a changed payload, wrong chip/flash, wrong version, network interruption, power loss before boot selection and recovery from an unhealthy image.
7. Record binary and RAM usage per board, free/minimum heap with BLE, TLS and the HTTP page active, UI latency, watchdog reset count and memory stability over extended operation.
