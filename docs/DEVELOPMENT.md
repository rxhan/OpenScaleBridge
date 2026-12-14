# Development

A Debian host needs Git, Python 3.10 or newer with venv support, a host C++17 compiler, USB utilities and OpenSSL. Install cppcheck for the same static analysis as CI. Node is optional for the browser script syntax check. The web frontend requires no package download or JavaScript bundler.

```sh
scripts/setup-dev.sh --system
export PLATFORMIO_CORE_DIR="$PWD/.platformio"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
.venv/bin/pio run
python3 -m unittest discover -s tests -v
scripts/test-native.sh
node --check web/app.js
```

The optional `--system` switch uses sudo for Debian packages. Omit the switch on preprovisioned systems. `--build` also builds the three default 4 MiB profiles. Python packages are isolated in `.venv`. The workspace-scoped PlatformIO directory contains the pinned platform and target toolchains. See [third-party notices](../THIRD_PARTY_NOTICES.md) for versions. ARM64 Linux remains an optional host. Development and firmware builds do not need a Raspberry Pi.

On a Debian system without `ensurepip`, the setup script falls back to a pinned, SHA-256-verified pip wheel from PyPI. The fallback needs no administrator privileges. Set `OSB_VENV_DIR` to choose a separate venv directory.

The optional host configuration test uses the same ArduinoJson release as the device.

```sh
git clone --depth 1 --branch v7.4.2 https://github.com/bblanchon/ArduinoJson.git .build/ArduinoJson
OSB_ARDUINOJSON_INCLUDE="$PWD/.build/ArduinoJson/src" scripts/test-native.sh
```

The synthetic browser test serves the shipped assets on loopback and blocks external browser requests. Install the optional Playwright requirement and Chromium on a workstation with Chromium's runtime libraries.

```sh
.venv/bin/python -m pip install -r scripts/requirements-browser.txt
.venv/bin/python -m playwright install chromium --only-shell
.venv/bin/python tests/browser_smoke.py
```

```sh
for osb_chip in esp32 esp32c3 esp32s3; do
    for osb_flash in 4 8 16; do
        .venv/bin/pio run -e "${osb_chip}-${osb_flash}mb" || exit
    done
done
```

```sh
.venv/bin/pio device list
.venv/bin/pio device monitor -p /dev/ttyUSB0 -b 115200
.venv/bin/esptool --port /dev/ttyUSB0 flash-id
cppcheck --check-level=exhaustive --enable=warning,performance,portability --std=c++17 --error-exitcode=1 \
    -I include -I tests/stubs src/domain.cpp src/payload.cpp src/version.cpp src/storage.cpp src/runalyze.cpp
```

The serial probe can reset a device into its ROM loader but does not write flash. Use an account with access to the actual serial group, commonly `dialout` on Debian. Re-login after a group change. Use a serial port monitor or the provisioning script at a given time. UART0 is available for all profiles. C3 and S3 also enable the USB Serial/JTAG runtime port and may expose the ROM download mode there. Confirm actual board routing before choosing a port.

A locally packaged factory image can be booted to the setup prompt with [Espressif QEMU](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/tools/qemu.html). Use the Espressif fork and both architecture binaries as needed. This starts the ROM and bootloader and reaches the application's serial initialization against a disposable flash file.

```sh
python3 tests/emulator_smoke.py esp32c3 dist/openscalebridge-esp32c3-4mb-v0.1.0-dev-factory.bin \
    --qemu-bin /path/to/espressif-qemu/bin --log .build/qemu-esp32c3-4mb.log
```

Environment verified on 2026-12-14 · Debian 13.8 on x86_64, Git 2.47.3, Python 3.13.5, PlatformIO 6.1.19, esptool 5.4.0, Zig 0.15.2 for host C++, Node.js 22.20.0, cppcheck 2.17.1 and Playwright 1.66.0. The Python and frontend tools were installed in local venvs. Debian runtime packages for cppcheck, Chromium and QEMU were unpacked under `.build` without sudo. No physical ESP32 was present.
