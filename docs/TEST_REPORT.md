# Test report

Run date · 2026-12-14. Debian 13.8, x86_64, Python 3.13.5. No USB device exposed.

| Check | Result |
| --- | --- |
| `python3 -m unittest discover -s tests -v` | Passed. Partition matrix, generated compressed assets, static UI IDs, local documentation links, documented REST coverage, version rules and signed manifest creation/tampering. Test keys were temporary. |
| Shell syntax | Passed with `bash -n` for the setup and native test scripts. |
| JavaScript syntax | Parsed by V8. Browser interaction and render tests pending. |
| Portable native C++ suite | Prepared. Launch blocked because no C++ compiler is installed. Covers synthetic BLE data, malformed frames, units, matching, payload, retry, version rules, queue and mock API outcomes. |
| PlatformIO setup | Attempted. The venv could not bootstrap because ensurepip is missing. Network access required for installation is unavailable in the shell. |
| Static analysis | CI command prepared. cppcheck unavailable locally. |
| Git initialization | Attempted. The `.git` mount is read-only. |
| Production RUNALYZE | Pending separate user approval and testing. |
| Firmware packaging from compiled app | Pending actual compile. OpenSSL signing tested with a synthetic image in host tooling. |

| Platform | Flash | Compiled | Physical verification |
| --- | --- | --- | --- |
| ESP32 | 4 / 8 / 16 MiB | Pending for all | Pending |
| ESP32-C3 | 4 / 8 / 16 MiB | Pending for all | Pending |
| ESP32-S3 | 4 / 8 / 16 MiB | Pending for all | Pending |

## Hardware test sequence

1. Probe the serial hardware and flash size, preserve existing data, obtain flash approval and test the matching 4 MiB or other actual device profile.
2. Provision through UART, exercise setup AP, hidden SSID, DHCP/static IP, loss of a configured SSID, fallback, mDNS, DNS failure and NTP outage.
3. Compare weight, body fields and timestamp with the scale display and a consented, redacted capture. Test profile IDs, guest, short active window, weight-only session, duplicate memory, out-of-order frames and disconnect during GATT.
4. Save offline readings, power-cut while adding a record and while persisting request state, and verify post-boot recovery. Exercise a full queue, damaged config or records and late/duplicate readings after rotations.
5. Exercise offline, TLS, invalid token, revoked token, 429, 5xx and interruption after request delivery. Verify with a mock first. Test production only after explicit approval.
6. Verify signed compatible OTA, a bad signature, a changed payload, wrong chip/flash, wrong version, network interruption, power loss before boot selection and recovery from an unhealthy image.
7. Record binary and RAM usage per board, free/minimum heap with BLE, TLS and the HTTP page active, UI latency, watchdog reset count and memory stability over extended operation.
