#!/usr/bin/env python3
"""Package build output locally. This command never publishes a release."""
import argparse
import base64
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

from project import BOOT_OFFSETS, CHIP_IDS, LAYOUT, partitions, valid_version, variant


def signed_text(manifest):
    return "\n".join(str(manifest[key]) for key in ("layout", "variant", "version", "size", "sha256", "notes")).encode()


def make_manifest(image, name, version, notes, key=None):
    if not valid_version(version if key else version.removesuffix("-dev")) or "\r" in notes or "\x00" in notes or len(notes.encode()) > 512:
        raise ValueError("Invalid version or release notes")
    chip, flash = variant(name)
    if len(image) < 24 or image[0] != 0xE9 or not image[23]:
        raise ValueError("Expected an ESP application image with an appended hash")
    if int.from_bytes(image[12:14], "little") != CHIP_IDS[chip]:
        raise ValueError("Image chip does not match variant")
    if image[3] >> 4 != flash.bit_length() - 1:
        raise ValueError("Image flash size does not match variant")
    if len(image) > partitions(flash)["ota_0"][1]:
        raise ValueError("Firmware exceeds OTA slot")
    manifest = {
        "layout": LAYOUT, "variant": name, "version": version,
        "size": len(image), "sha256": hashlib.sha256(image).hexdigest(), "notes": notes,
    }
    if key:
        signature = subprocess.run(
            ["openssl", "dgst", "-sha256", "-sign", str(key)],
            input=signed_text(manifest), capture_output=True, check=True,
        ).stdout
        if not 64 <= len(signature) <= 80:
            raise ValueError("Expected a P-256 ECDSA signature")
        manifest["signature"] = base64.b64encode(signature).decode("ascii")
    return manifest


def merge_factory(esptool, build, output, chip, flash):
    if esptool is None:
        raise ValueError("Pass --esptool to point to a compatible esptool executable")
    table = partitions(flash)
    args = [
        str(esptool), "--chip", chip, "merge-bin", "-o", str(output),
        "--flash-mode", "keep", "--flash-freq", "keep", "--flash-size", "keep",
        hex(BOOT_OFFSETS[chip]), str(build / "bootloader.bin"),
        "0x8000", str(build / "partitions.bin"),
        hex(table["ota_0"][0]), str(build / "firmware.bin"),
    ]
    # A factory image leaves erased OTA data, for which the bootloader selects ota_0.
    subprocess.run(args, check=True)


def check_build_metadata(build, target, version, private_key):
    header = (build / "generated/web_assets.hpp").read_text(encoding="utf-8")
    fields = dict(re.findall(r'char (FirmwareVersion|FirmwareVariant|ReleaseKey)\[\] = ("(?:[^"\\]|\\.)*");', header))
    if json.loads(fields.get("FirmwareVariant", '""')) != target:
        raise ValueError("Build metadata does not match the requested variant")
    if json.loads(fields.get("FirmwareVersion", '""')) != version:
        raise ValueError("Build metadata does not match the requested version")
    if private_key:
        expected = json.loads(fields.get("ReleaseKey", '""'))
        actual = subprocess.run(
            ["openssl", "pkey", "-in", str(private_key), "-pubout"],
            capture_output=True, check=True, text=True,
        ).stdout
        if expected.strip() != actual.strip():
            raise ValueError("Signing key does not match the firmware trust anchor")


def package(args):
    chip, flash = variant(args.target)
    check_build_metadata(args.build, args.target, args.version, args.key)
    firmware = (args.build / "firmware.bin").read_bytes()
    notes = args.notes.read_text(encoding="utf-8").strip() if args.notes else ""
    manifest = make_manifest(firmware, args.target, args.version, notes, args.key)
    args.output.mkdir(parents=True, exist_ok=True)
    name = f"openscalebridge-{args.target}-v{args.version}"
    app = args.output / f"{name}.bin"
    shutil.copyfile(args.build / "firmware.bin", app)
    assets = [app]
    if args.factory:
        factory = args.output / f"{name}-factory.bin"
        merge_factory(args.esptool, args.build, factory, chip, flash)
        assets.append(factory)
    if args.key:
        metadata = args.output / f"openscalebridge-{args.target}.json"
        payload = json.dumps(manifest, separators=(",", ":"), ensure_ascii=False).encode()
        if len(payload) > 2048:
            raise ValueError("Manifest exceeds update envelope limit")
        metadata.write_bytes(payload)
        bundle = args.output / f"{name}.osb"
        bundle.write_bytes(struct.pack("<H", len(payload)) + payload + firmware)
        assets.extend([metadata, bundle])
    (args.output / f"{name}.sha256").write_text(
        "".join(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in assets),
        encoding="utf-8",
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--key", type=Path)
    parser.add_argument("--notes", type=Path)
    parser.add_argument("--factory", action="store_true")
    venv_esptool = Path(sys.executable).with_name("esptool")
    esptool_path = shutil.which("esptool")
    default_esptool = venv_esptool if venv_esptool.is_file() else Path(esptool_path) if esptool_path else None
    parser.add_argument("--esptool", type=Path, default=default_esptool)
    args = parser.parse_args()
    if args.key and os.name == "posix" and args.key.stat().st_mode & 0o077:
        parser.error("Restrict access to the private key before signing")
    package(args)


if __name__ == "__main__":
    main()
