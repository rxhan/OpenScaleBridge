# OpenScaleBridge

OpenScaleBridge is local ESP32 firmware for capturing measurements from the Medisana BS 444 and exporting selected values to RUNALYZE. It uses a local browser interface, saves readings to flash before export and runs independently after setup.

**Development status** · Local development builds and automated checks run on an ordinary x86_64 Debian workstation. The current images have no physical hardware or live RUNALYZE verification. See the [development status](docs/DEVELOPMENT_STATUS.md) and [test report](docs/TEST_REPORT.md) before installing.

- Medisana GATT discovery and weight/body-composition decoding
- Persistent offline queue, multi-user routing and review of uncertain deliveries
- Protected local setup, network recovery and English/German administration
- Verified outbound TLS and signed A/B firmware updates
- ESP32, ESP32-C3 and ESP32-S3 build profiles for 4, 8 and 16 MiB SPI flash

```mermaid
flowchart LR
    Scale[Medisana BS 444] -->|BLE indications| Driver[Scale driver]
    Driver --> Assign[Validation and profile routing]
    Assign --> NVS[(Persistent queue)]
    NVS --> Export[RUNALYZE exporter]
    Export -->|HTTPS Personal API| Runalyze[RUNALYZE]
    Browser[Local browser] <-->|REST v1| HTTP[Embedded administration]
    HTTP <--> NVS
    HTTP --> OTA[Signed A/B update]
```

The [desktop dashboard](docs/screenshots/dashboard-desktop.png) and [mobile dashboard](docs/screenshots/dashboard-mobile.png) were captured in Chromium with synthetic measurements.

[Install](docs/INSTALLATION.md) · [User guide](docs/USER_GUIDE.md) · [Deutsch](docs/ANLEITUNG_DE.md) · [Hardware](docs/HARDWARE.md) · [Development](docs/DEVELOPMENT.md) · [REST API](docs/REST_API.md) · [Security](SECURITY.md)

OpenScaleBridge is distributed under [GPL-3.0-only](LICENSE). It is an independent project with no affiliation with Medisana or RUNALYZE.
