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

The optional `--system` switch uses sudo for Debian packages. Omit the switch on preprovisioned systems. `--build` also builds the three default 4 MiB profiles. Python packages are isolated in `.venv`. The workspace-scoped PlatformIO directory contains the pinned platform and transitive target toolchains. See [third-party notices](../THIRD_PARTY_NOTICES.md) for versions. ARM64 Linux package resolution and host compatibility remain to be verified on a Pi.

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
cppcheck --enable=warning,performance,portability --std=c++17 --error-exitcode=1 \
    -I include -I tests/stubs src/domain.cpp src/payload.cpp src/version.cpp src/storage.cpp src/runalyze.cpp
```

The serial probe can reset a device into its ROM loader but does not write flash. Use an account with access to the actual serial group, commonly `dialout` on Debian. Re-login after a group change. Use a serial port monitor or the provisioning script at a given time. UART0 is available for all profiles. C3 and S3 also enable the USB Serial/JTAG runtime port and may expose the ROM download mode there. Confirm actual board routing before choosing a port.

Environment observed on 2026-12-14 · Linux x86_64 in a restricted session, Debian 13.8, Git 2.47.3, Python 3.13.5. No USB bus or serial devices were exposed. The shell lacked Python ensurepip, a C/C++ toolchain, PlatformIO, esptool and cppcheck. The shell could not resolve PyPI or GitHub. No system packages were installed. The workspace's `.git` was an empty read-only mount so Git initialization failed. No alternative metadata location was used.
