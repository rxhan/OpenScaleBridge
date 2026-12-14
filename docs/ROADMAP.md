# Roadmap

| Phase | Current work | Remaining gate |
| --- | --- | --- |
| 0 · Setup and research | Local source research, environment inventory, licensing baseline and reproducible setup script | Initialize Git in a writable session, pin remaining reference repositories and install toolchains on ARM64 |
| 1 · Firmware baseline | Nine profiles, dual-slot partitions, embedded build diagnostics | Compile all profiles, check binaries, measure 4 MiB fit and boot |
| 2 · Bluetooth | BS 444 protocol implementation and synthetic decode tests | Physical trace, guest handling, history completeness, radio coexistence and reconnect tests |
| 3 · Network and export | Wi-Fi/NTP, verified TLS design, route matching, NVS queue and mocked transport adapter tests | Run C++ suite, verify cold offline behavior, API schema and authorized live export |
| 4 · UI | Local English/German assets, REST, setup, profile administration and history | Exercise browser and API on-device, capture clean screenshots and assess responsiveness |
| 5 · Updates and security | Signatures, manual package, release check/install and protected configuration | Verify positive and negative OTA cases, bootloader rollback, power loss and optional at-rest hardening |
| 6 · Extensions | Interfaces and domain boundaries for further drivers and exporters | MQTT/Home Assistant after core verification, scale variants, optional CSV, more logging controls |
| 7 · Release | CI workflows, signing and factory tooling, installation and user documentation | Generate and validate all binaries, review notices, run soak tests, obtain approval to publish |
