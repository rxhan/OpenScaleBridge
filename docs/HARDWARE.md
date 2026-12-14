# Hardware

| Chip | CPU | PlatformIO board definition | Flash profiles | Hardware verification |
| --- | --- | --- | --- | --- |
| ESP32 | Xtensa, typically dual core | `esp32dev` | 4 / 8 / 16 MiB | Pending |
| ESP32-C3 | Single-core RISC-V | `esp32-c3-devkitm-1` | 4 / 8 / 16 MiB | Pending |
| ESP32-S3 | Dual-core Xtensa | `esp32-s3-devkitc-1` | 4 / 8 / 16 MiB | Pending |

Profiles use DIO SPI flash and require no PSRAM. ESP32 and ESP32-C3 use 40 MHz. ESP32-S3 uses 80 MHz to match the available DIO bootloader in the pinned Arduino SDK. Select the actual chip and flash size, not the marketing label on the board. Larger flash profiles require matching physical flash, and octal-only flash is outside these generic configurations. C3 and S3 can expose a ROM downloader on a native USB port. C3 and S3 profiles expose setup via native USB Serial/JTAG and UART0 where the board routes those signals. Use the board's USB-UART connector or a 3.3 V UART adapter if necessary.

| Flash | OTA slot size | App start | Durable queue partition |
| --- | ---: | --- | ---: |
| 4 MiB | 1,933,312 bytes | `0x40000` | 196,608 bytes |
| 8 MiB | 3,866,624 bytes | `0x40000` | 196,608 bytes |
| 16 MiB | 7,798,784 bytes | `0x40000` | 196,608 bytes |

Both application slots use 64 KiB-aligned offsets. All nine profiles have been compiled and exercised through first boot in QEMU. The table above specifies capacity rather than usage. See the [test report](TEST_REPORT.md).

The BS 444 is the sole configured driver. The BS 430 and BS 440 share parts of the Medisana protocol but their epoch/pairing and hardware behavior are outside the declared firmware support pending tests. Other scales require a new driver.
