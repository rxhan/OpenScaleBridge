"""Boot a regular factory image in Espressif QEMU and check first startup."""
import argparse
import errno
import os
import pty
from pathlib import Path
import select
import subprocess
import tempfile
import time


TARGETS = {"esp32": "xtensa", "esp32c3": "riscv32", "esp32s3": "xtensa"}
PROVISIONING_PROMPT = b"Setup: send distinct AP and admin passphrases"


def collect_boot(command, timeout):
    master, terminal = pty.openpty()
    try:
        process = subprocess.Popen(command, stdin=terminal, stdout=terminal, stderr=terminal)
    finally:
        os.close(terminal)
    output = bytearray()
    deadline = time.monotonic() + timeout
    try:
        while time.monotonic() < deadline:
            ready, _, _ = select.select([master], [], [], max(0, deadline - time.monotonic()))
            if not ready:
                break
            try:
                chunk = os.read(master, 8192)
            except OSError as error:
                if error.errno != errno.EIO:
                    raise
                break
            if not chunk:
                break
            output.extend(chunk)
            if PROVISIONING_PROMPT in output:
                break
    finally:
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
        os.close(master)
    return bytes(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chip", choices=TARGETS)
    parser.add_argument("image", type=Path)
    parser.add_argument("--flash-mib", type=int, default=4, choices=[4, 8, 16])
    parser.add_argument("--qemu-bin", type=Path, required=True)
    parser.add_argument("--log", type=Path)
    parser.add_argument("--timeout", type=int, default=30)
    args = parser.parse_args()
    image = args.image.read_bytes()
    flash_size = args.flash_mib * 1024**2
    if len(image) > flash_size:
        parser.error("Factory image exceeds the selected flash size")
    with tempfile.TemporaryDirectory() as temp:
        flash = Path(temp) / "flash.bin"
        flash.write_bytes(image + b"\xff" * (flash_size - len(image)))
        command = [
            str(args.qemu_bin / f"qemu-system-{TARGETS[args.chip]}"),
            "-M", args.chip, "-display", "none", "-monitor", "none", "-serial", "stdio",
            "-d", "guest_errors,unimp",
            "-drive", f"file={flash},if=mtd,format=raw",
        ]
        log = collect_boot(command, args.timeout)
        if args.log:
            args.log.write_bytes(log)
        if PROVISIONING_PROMPT not in log or b"Guru Meditation" in log or b"assert failed" in log:
            if args.log:
                raise SystemExit(f"{args.chip}: QEMU startup failed. See {args.log}")
            raise SystemExit(log[-4096:].decode(errors="replace") or "QEMU produced no boot output")
        print(f"{args.chip}: reached first-boot provisioning with emulated flash")


if __name__ == "__main__":
    main()
