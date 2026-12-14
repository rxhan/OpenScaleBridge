# Installation

This project has not yet produced a verified release binary. The following instructions describe the prepared installation flow for a verified build and a matching board. See [hardware](HARDWARE.md) and [test status](TEST_REPORT.md).

1. Determine the chip and physical flash size. Identify the correct port. On Linux prefer `/dev/serial/by-id/…`.

   ```sh
   .venv/bin/esptool --port /dev/ttyUSB0 flash-id
   ```

2. Flash only a device you own and have explicitly selected. Back up existing firmware or stored data where appropriate. Replace the port and profile values in the examples with the detected target.

   For a source build, run [development setup](DEVELOPMENT.md) and upload the matching profile.

   ```sh
   .venv/bin/pio run -e esp32c3-4mb -t upload --upload-port /dev/ttyUSB0
   ```

   For an initial installation from a factory binary, check its published SHA-256 and flash at offset zero. Factory images include gaps filled with erased bytes and overwrite configuration and measurement regions.

   ```sh
   .venv/bin/esptool --chip esp32c3 --port /dev/ttyUSB0 write-flash 0x0 openscalebridge-esp32c3-4mb-v0.1.0-factory.bin
   ```

3. After the first boot, use the ESP32's UART port or native USB Serial/JTAG on C3/S3 to provision two distinct passphrases. The helper reads them without terminal echo. Use 16–63 printable ASCII characters without spaces. A terminal with echo disabled can alternatively send the two passphrases separated by a single space and followed by a newline at 115200 baud.

   ```sh
   .venv/bin/python scripts/provision.py /dev/ttyUSB0
   ```

4. Connect to `OpenScaleBridge-XXXXXX` using the setup passphrase. Open `http://192.168.4.1/` and sign in as `admin` with the separate web passphrase.
5. Under **Network**, configure Wi-Fi. On connection the setup AP normally closes. Rejoin your own network and open `http://openscalebridge.local/` or the device address reported by your router.
6. Continue with the [user guide](USER_GUIDE.md). Regular verified upgrades use [OTA](OTA.md).

For recovery, first try the fallback AP and the original setup passphrase. For a failed application boot, enter the chip's serial download mode. With the partition table confirmed intact, a matching application image can be restored to the slot selected by the bootloader. If the partition layout is unknown, take a flash backup and use a matching factory image only after accepting the potential loss of settings and readings.
