"""Shared release and partition definitions for build tooling."""
import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CHIP_IDS = {"esp32": 0, "esp32c3": 5, "esp32s3": 9}
BOOT_OFFSETS = {"esp32": 0x1000, "esp32c3": 0, "esp32s3": 0}
VERSION = re.compile(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}")
LAYOUT = "ab-nvs-v1"


def variant(name):
    match = re.fullmatch(r"(esp32|esp32c3|esp32s3)-(4|8|16)mb", name)
    if not match:
        raise ValueError(f"Unknown firmware variant {name}")
    return match[1], int(match[2])


def partitions(flash):
    path = ROOT / "partitions" / f"{flash}mb.csv"
    with path.open(encoding="utf-8") as file:
        rows = csv.reader(file, skipinitialspace=True)
        return {
            name: (int(offset, 0), int(size, 0))
            for row in rows
            if row and not row[0].startswith("#")
            for name, _, _, offset, size, *_ in [row]
        }


def valid_version(value):
    return bool(VERSION.fullmatch(value)) and all(int(part) <= 65535 for part in value.split("."))
