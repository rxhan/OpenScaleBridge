# OpenScaleBridge contributor instructions

## Product and priorities

OpenScaleBridge is a local ESP32 bridge from BLE body scales to the RUNALYZE Personal API. Prioritize a verified Medisana BS 444 capture, local persistence and correctly timestamped export. The normal runtime consists of an ESP32, Wi-Fi and the scale. The development host may be ARM64. Start with [development status](docs/DEVELOPMENT_STATUS.md), [roadmap](docs/ROADMAP.md) and [test report](docs/TEST_REPORT.md).

Use English for code, comments, commits and primary documentation. Keep the German guide and UI usable. Update this file when architectural contracts change. Update the changelog and test status when a task changes behavior. Prefer small Conventional Commits. Never publish or contact a production RUNALYZE account, flash unidentified hardware or program eFuses without the owner's explicit approval.

## Repository map

- `src/domain.cpp`, `src/payload.cpp` and `src/version.cpp` contain portable rules.
- `src/scale.cpp` owns the NimBLE client and bounded indication collection.
- `src/storage.cpp` commits settings and records to separate NVS partitions.
- `src/main.cpp` owns Wi-Fi, NTP, setup and export scheduling.
- `src/runalyze.cpp` owns the TLS transport. Add exporters behind their own transport and durable delivery state.
- `src/web.cpp`, `src/web_config.cpp` and `web/` implement local administration.
- `src/ota.cpp`, `scripts/embed.py` and `scripts/release.py` share the release trust and variant contract.
- `tests/` includes synthetic protocol frames and host mocks. Never check real personal measurements into the repository.

## Invariants

Persist a reading before any export. Commit the sending state before POST and treat an interrupted sending state as uncertain. Never reassign a pending record to a changed token silently. Keep permanent and ambiguous failures for explicit review. Never send weight, composition or time that failed validation.

Use independently validated GATT characteristics. Merge by scale profile and raw timestamp. Preserve the on-scale memory by avoiding destructive vendor commands. Require a deliberate opt-in to historical capture. Add drivers without coupling BLE callbacks to exporters or HTTP.

Build all three chips without PSRAM. Keep A/B flash addresses stable within a layout version. When changing flash record types, introduce and test a migration before accepting old firmware data. The current schema uses direct NVS blobs and a single schema version. Ensure TLS validates the hostname and certificate chain. Keep tokens, identifying measurement data and passphrases out of responses, diagnostics, serial logs, Git and artifacts. Keep authentication, host validation and mutation-header checks in front of every API path.

## Checks and reporting

Run `python3 -m unittest discover -s tests -v`, `scripts/test-native.sh`, `node --check web/app.js` and the PlatformIO matrix described in [development](docs/DEVELOPMENT.md). Document shell, tooling, build, mocked execution and hardware evidence separately. A verified packet in an upstream project is not a hardware test of this firmware.
