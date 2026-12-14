#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
case "${1:-}" in
    --system)
        sudo apt-get update
        sudo apt-get install -y git python3 python3-venv build-essential cppcheck usbutils curl openssl
        shift
        ;;
esac
case "${1:-}" in
    ''|--build) ;;
    *) echo "Usage: $0 [--system] [--build]" >&2; exit 2 ;;
esac
git --version
python3 --version
if [[ ! -x .venv/bin/pip ]]; then
    python3 -m venv .venv
fi
.venv/bin/python -m pip install -r scripts/requirements-dev.txt
export PLATFORMIO_CORE_DIR="${PLATFORMIO_CORE_DIR:-$PWD/.platformio}"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
.venv/bin/pio --version
if [[ "${1:-}" == --build ]]; then
    .venv/bin/pio run
fi
