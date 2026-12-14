# ADR 0001 · PlatformIO, Arduino-ESP32 and NimBLE

Status · Accepted for initial implementation, compile and board verification pending.

Use PlatformIO 8 with Arduino-ESP32 3.3.12 and NimBLE-Arduino. This keeps hardware setup and serial tooling uniform and gives direct access to ESP-IDF NVS, HTTP and OTA APIs. Plain embedded HTML, CSS and JavaScript avoids a second runtime toolchain. Python generates deterministic gzip resources. Device code and frontend move together through A/B updates.

Verify ARM64 tool packaging, combined radio usage, heap and flash fit. Retain the option of a future ESP-IDF build if prebuilt bootloader configuration prevents required rollback and encryption behavior.
