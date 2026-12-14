# Roadmap

| Phase | Current work | Remaining gate |
| --- | --- | --- |
| 0 · Setup and research | Reference heads pinned, local Git initialized and x86_64 Debian setup verified without sudo | Optional ARM64 host check |
| 1 · Firmware baseline | Nine profiles, dual-slot partitions, image packaging and emulator boot check | Physical boot and runtime heap measurements |
| 2 · Bluetooth | BS 444 protocol implementation and synthetic decode tests | Physical trace, guest handling, history completeness, radio coexistence and reconnect tests |
| 3 · Network and export | Wi-Fi/NTP, verified TLS design, NVS queue, native mocked transport tests and official API schema review | Verify cold offline behavior and authorized live export |
| 4 · UI | Local English/German UI, REST, and desktop/mobile Chromium checks with synthetic API data | Exercise browser and REST on-device and assess responsiveness |
| 5 · Updates and security | Signatures, verified local signing of compiled firmware, release check/install and protected configuration | Verify on-device OTA, bootloader rollback, power loss and optional at-rest hardening |
| 6 · Extensions | Interfaces and domain boundaries for further drivers and exporters | MQTT/Home Assistant after core verification, scale variants, optional CSV, more logging controls |
| 7 · Release | CI workflows, factory and app packaging, installation and user documentation | Physical soak tests, redistribution review, and explicit publication approval |
