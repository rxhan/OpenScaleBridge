# Third-party notices

The project's original source uses GPL-3.0-only. Protocol facts and external interface descriptions were used as interoperability references. No reference project code, images or packet fixtures were copied into the firmware. The synthetic tests use invented values.

| Dependency | Pin | License and provenance |
| --- | --- | --- |
| PlatformIO Core | 6.1.19 | [Apache-2.0](https://github.com/platformio/platformio-core/blob/v6.1.19/LICENSE) |
| PlatformIO Espressif 32 | 8.0.0, release commit `39d87f8` | [Apache-2.0](https://github.com/platformio/platform-espressif32/tree/v8.0.0) |
| Arduino-ESP32 | 3.3.12 (PlatformIO package 4.30312.261116) | [LGPL-2.1 baseline and component notices](https://github.com/espressif/arduino-esp32/tree/3.3.12) |
| ESP-IDF SDK | Arduino-ESP32 3.3.12 precompiled bundle | [Apache-2.0 and component-specific terms](https://github.com/espressif/esp-idf/blob/v5.5.5/LICENSE) |
| NimBLE-Arduino | 2.3.8 | [Apache-2.0](https://github.com/h2zero/NimBLE-Arduino/tree/2.3.8) |
| ArduinoJson | 7.4.2 | [MIT](https://github.com/bblanchon/ArduinoJson/tree/v7.4.2) |
| esptool | 5.4.0 | [GPL-2.0 build and flashing tool](https://github.com/espressif/esptool/tree/v5.4.0) |

Before distributing binaries, inventory the resolved packages and their licenses, including Espressif's binary radio components and the CA bundle. Include applicable license and attribution texts, provide corresponding source and the actual build scripts for the covered work, and meet the LGPL relinking obligations for the linked Arduino libraries. Preserve dependency notices and any applicable installation information. The prebuilt SDK and vendor binary redistribution terms are a release review item. Do not assume that a license label applies to every file in an upstream repository. See [research](docs/RESEARCH.md) for the licensing boundary of reference repositories.
