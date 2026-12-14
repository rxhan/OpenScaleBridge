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
osb_venv_dir="${OSB_VENV_DIR:-.venv}"
if [[ ! -x "$osb_venv_dir/bin/pip" ]] && ! python3 -m venv "$osb_venv_dir"; then
    # Debian can provide venv without ensurepip. Bootstrap pip inside the venv only.
    python3 -m venv --without-pip "$osb_venv_dir"
    "$osb_venv_dir/bin/python" - <<'PYBOOTSTRAP'
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from urllib.request import urlopen

wheel_name = "pip-26.3.1-py3-none-any.whl"
url = ("https://files.pythonhosted.org/packages/81/58/"
       "267b69da183283de67d6f1567dca30b7725f556a5a96451a096e426097e4/" + wheel_name)
checksum = "5a08f47025d7d2502ca1434017098ba9ad26ab253cbfde8065aa4accc0d22afb"
with tempfile.TemporaryDirectory() as directory:
    wheel = Path(directory) / wheel_name
    with urlopen(url, timeout=30) as response:
        payload = response.read(4 * 1024 * 1024)
    if hashlib.sha256(payload).hexdigest() != checksum:
        raise SystemExit("Unexpected SHA-256 for the pip bootstrap wheel")
    wheel.write_bytes(payload)
    subprocess.run([sys.executable, "-m", "pip", "install", "--no-index", str(wheel)],
                   env={**os.environ, "PYTHONPATH": str(wheel)}, check=True)
PYBOOTSTRAP
fi
"$osb_venv_dir/bin/python" -m pip install -r scripts/requirements-dev.txt
export PLATFORMIO_CORE_DIR="${PLATFORMIO_CORE_DIR:-$PWD/.platformio}"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
"$osb_venv_dir/bin/pio" --version
if [[ "${1:-}" == --build ]]; then
    "$osb_venv_dir/bin/pio" run
fi
