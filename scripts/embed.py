"""Generate firmware metadata and deterministic compressed web resources."""
import gzip
import json
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

Import("env")

root = Path(env.subst("$PROJECT_DIR"))
sys.path.insert(0, str(root / "scripts"))
from project import CHIP_IDS, partitions, valid_version, variant

target = env.subst("$PIOENV")
chip, flash = variant(target)
layout = partitions(flash)
slot_size = layout["ota_0"][1]
version = os.environ.get("OSB_VERSION", "0.1.0-dev")
if not valid_version(version.removesuffix("-dev")):
    raise ValueError("OSB_VERSION must be a numeric version or a numeric version followed by -dev")
repo = os.environ.get("OSB_RELEASE_REPO", "")
if repo and not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9-]{0,38}/[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,89}", repo):
    raise ValueError("OSB_RELEASE_REPO must be a GitHub owner/repository pair")
key_path = os.environ.get("OSB_RELEASE_PUBLIC_KEY")
key = Path(key_path).read_text(encoding="ascii") if key_path else ""
if key and (not key.startswith("-----BEGIN PUBLIC KEY-----\n") or
            not key.rstrip().endswith("-----END PUBLIC KEY-----") or len(key) > 512):
    raise ValueError("OSB_RELEASE_PUBLIC_KEY must contain a PEM public key")

revision = subprocess.run(
    ["git", "-C", str(root), "rev-parse", "HEAD"], capture_output=True, text=True, check=False
).stdout.strip() or "unknown"
epoch = os.environ.get("SOURCE_DATE_EPOCH")
if epoch is None:
    epoch = subprocess.run(
        ["git", "-C", str(root), "show", "-s", "--format=%ct"], capture_output=True, text=True, check=False
    ).stdout.strip()
timestamp = datetime.fromtimestamp(int(epoch), timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if epoch else "unknown"

web = {
    "IndexHtml": ("index.html", "text/html; charset=utf-8"),
    "AppJs": ("app.js", "text/javascript; charset=utf-8"),
    "StyleCss": ("style.css", "text/css; charset=utf-8"),
}
lines = [
    "#pragma once", "#include <cstddef>", "#include <cstdint>", "namespace osb {",
    "struct Asset { const uint8_t* data; size_t size; const char* type; };",
    f"inline constexpr char FirmwareVersion[] = {json.dumps(version)};",
    f"inline constexpr char FirmwareVariant[] = {json.dumps(target)};",
    f"inline constexpr char BuildCommit[] = {json.dumps(revision)};",
    f"inline constexpr char BuildTimestamp[] = {json.dumps(timestamp)};",
    f"inline constexpr char ReleaseRepo[] = {json.dumps(repo)};",
    f"inline constexpr char ReleaseKey[] = {json.dumps(key)};",
    f"inline constexpr uint16_t FirmwareChipId = {CHIP_IDS[chip]};",
    f"inline constexpr uint32_t FirmwareSlotBytes = {slot_size};",
    f"inline constexpr uint32_t FirmwareFirstAddress = {layout['ota_0'][0]};",
    f"inline constexpr uint32_t FirmwareSecondAddress = {layout['ota_1'][0]};",
    f"inline constexpr uint8_t FirmwareFlashHeader = {flash.bit_length() - 1};",
    f"inline constexpr uint32_t FirmwareFlashBytes = {flash * 1024 * 1024};",
]
for name, (filename, media_type) in web.items():
    data = gzip.compress((root / "web" / filename).read_bytes(), mtime=0)
    lines.append(f"inline constexpr uint8_t {name}Bytes[] = {{")
    for start in range(0, len(data), 24):
        lines.append("    " + ", ".join(str(byte) for byte in data[start:start + 24]) + ",")
    lines.append("};")
    lines.append(f"inline constexpr Asset {name}{{{name}Bytes, sizeof({name}Bytes), {json.dumps(media_type)}}};")
lines.append("}\n")

generated = Path(env.subst("$BUILD_DIR")) / "generated"
generated.mkdir(parents=True, exist_ok=True)
header = generated / "web_assets.hpp"
contents = "\n".join(lines)
if not header.exists() or header.read_text(encoding="utf-8") != contents:
    header.write_text(contents, encoding="utf-8")
env.Append(CPPPATH=[str(generated)])
