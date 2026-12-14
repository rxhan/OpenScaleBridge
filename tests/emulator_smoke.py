"""Boot a regular factory image in Espressif QEMU and check first startup."""
import argparse
from pathlib import Path
import subprocess
import tempfile

TARGETS = {"esp32": "xtensa", "esp32c3": "riscv32", "esp32s3": "xtensa"}
PROVISIONING_PROMPT = b"Setup: send distinct AP and admin passphrases"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chip", choices=TARGETS)
    parser.add_argument("image", type=Path)
    parser.add_argument("--flash-mib", type=int, default=4, choices=[4, 8, 16])
    parser.add_argument("--qemu-bin", type=Path, required=True)
    parser.add_argument("--log", type=Path)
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
            "-M", args.chip, "-nographic", "-monitor", "none", "-serial", "stdio",
            "-drive", f"file={flash},if=mtd,format=raw",
        ]
        try:
            result = subprocess.run(command, input=b"", stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, timeout=10)
        except subprocess.TimeoutExpired as stopped:
            log = stopped.output or b""
        else:
            log = result.stdout
        if args.log:
            args.log.write_bytes(log)
        if PROVISIONING_PROMPT not in log or b"Guru Meditation" in log or b"assert failed" in log:
            raise SystemExit(log.decode(errors="replace") or "QEMU produced no boot output")
        print(f"{args.chip}: reached first-boot provisioning with emulated flash")


if __name__ == "__main__":
    main()
