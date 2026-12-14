import base64
import configparser
import gzip
import json
import os
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from html.parser import HTMLParser
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from project import CHIP_IDS, partitions, valid_version
from release import check_build_metadata, make_manifest, signed_text


class FakeBuild:
    def __init__(self, path):
        self.path = path

    def subst(self, option):
        return {"$PROJECT_DIR": str(ROOT), "$BUILD_DIR": str(self.path), "$PIOENV": "esp32c3-4mb"}[option]

    def Append(self, *, CPPPATH):
        self.include = CPPPATH


class ElementIds(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = []

    def handle_starttag(self, tag, attrs):
        self.ids.extend(value for key, value in attrs if key == "id")


class ToolingTests(unittest.TestCase):
    def test_partition_matrix(self):
        kwargs = {"interpolation": None}
        ini = configparser.ConfigParser(**kwargs)
        ini.read(ROOT / "platformio.ini")
        for chip in CHIP_IDS:
            for flash in (4, 8, 16):
                self.assertIn(f"env:{chip}-{flash}mb", ini)
                table = partitions(flash)
                self.assertEqual(table["otadata"], (0xE000, 0x2000))
                self.assertEqual(table["ota_0"][0], int(ini["env"]["board_upload.offset_address"], 0))
                self.assertEqual(table["ota_0"][1], table["ota_1"][1])
                self.assertEqual(table["ota_0"][1], int(ini[f"flash{flash}"].get(
                    "board_upload.maximum_size", ini["env"]["board_upload.maximum_size"])))
                last_end = 0x9000
                for address, size in table.values():
                    self.assertGreaterEqual(address, last_end)
                    self.assertEqual(address % 4096, 0)
                    self.assertEqual(size % 4096, 0)
                    last_end = address + size
                self.assertLessEqual(last_end, flash * 1024 * 1024)
                for slot in ("ota_0", "ota_1"):
                    self.assertEqual(table[slot][0] % 0x10000, 0)

    def test_generated_web_assets(self):
        with tempfile.TemporaryDirectory() as folder, patch.dict(os.environ, {"SOURCE_DATE_EPOCH": "0"}, clear=True):
            env = FakeBuild(Path(folder))
            args = {"env": env, "Import": lambda _: None}
            runpy.run_path(str(ROOT / "scripts/embed.py"), init_globals=args)
            header = Path(env.include[0]) / "web_assets.hpp"
            first = header.read_text()
            self.assertIn("1970-01-01T00:00:00Z", first)
            self.assertIn('FirmwareVariant[] = "esp32c3-4mb"', first)
            for name, file in (("IndexHtml", "index.html"), ("AppJs", "app.js"), ("StyleCss", "style.css")):
                data = re.search(name + r"Bytes\[\] = \{([^}]+)\}", first)[1]
                compressed = bytes(int(x) for x in data.split(",") if x.strip())
                self.assertEqual(gzip.decompress(compressed), (ROOT / "web" / file).read_bytes())
            runpy.run_path(str(ROOT / "scripts/embed.py"), init_globals=args)
            self.assertEqual(header.read_text(), first)

    def test_ui_identifiers(self):
        html = ElementIds()
        html.feed((ROOT / "web/index.html").read_text())
        self.assertEqual(len(html.ids), len(set(html.ids)))
        js = (ROOT / "web/app.js").read_text()
        static_ids = re.findall(r'(?:\$|button|definitions)\("([^"]+)"', js)
        self.assertFalse(set(static_ids) - set(html.ids))

    def test_documented_routes_and_local_links(self):
        spec = json.loads((ROOT / "docs/openapi.json").read_text())
        marked = (ROOT / "docs/REST_API.md").read_text()
        routes = set(re.findall(r"^\| `([a-z0-9/]+)` \|", marked, flags=re.MULTILINE))
        self.assertEqual(routes, {path.lstrip("/") for path in spec["paths"]})
        handlers = (ROOT / "src/web.cpp").read_text()
        implemented = set(re.findall(r'match\(path, "([a-z0-9/]+)"\)', handlers))
        self.assertEqual(routes, implemented)
        for file in list(ROOT.glob("*.md")) + list((ROOT / "docs").rglob("*.md")):
            links = re.findall(r"\]\(([^()\s]+)\)", file.read_text())
            for link in links:
                if "://" in link or link.startswith("#"):
                    continue
                self.assertTrue((file.parent / link.split("#", 1)[0]).exists(), f"{file.name}: {link}")

    def test_version_rules(self):
        for version in ("0.1.0", "65535.0.12", "1.2.3"):
            self.assertTrue(valid_version(version))
        for version in ("0.1", "01.2.3", "65536.0.0", "1.2.3-dev", "v1.2.3"):
            self.assertFalse(valid_version(version))

    def test_package_signature_and_compatibility(self):
        image = bytearray(256)
        image[0], image[3], image[12], image[23] = 0xE9, 0x20, 5, 1
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            private = folder / "test.key"
            public = folder / "test.pem"
            signature = folder / "test.sig"
            subprocess.run(["openssl", "genpkey", "-algorithm", "EC", "-pkeyopt",
                            "ec_paramgen_curve:P-256", "-out", str(private)], check=True)
            private.chmod(0o600)
            subprocess.run(["openssl", "pkey", "-in", str(private), "-pubout", "-out", str(public)], check=True)
            generated = folder / "generated"
            generated.mkdir()
            metadata = generated / "web_assets.hpp"
            metadata.write_text('inline constexpr char FirmwareVersion[] = "0.1.0";\n'
                                'inline constexpr char FirmwareVariant[] = "esp32c3-4mb";\n'
                                'inline constexpr char ReleaseKey[] = ' + json.dumps(public.read_text()) + ';\n')
            check_build_metadata(folder, "esp32c3-4mb", "0.1.0", private)
            with self.assertRaisesRegex(ValueError, "version"):
                check_build_metadata(folder, "esp32c3-4mb", "0.2.0", private)
            manifest = make_manifest(image, "esp32c3-4mb", "0.1.0", "Synthetic release", private)
            manifest = json.loads(json.dumps(manifest))
            signature.write_bytes(base64.b64decode(manifest["signature"]))
            verify = ["openssl", "dgst", "-sha256", "-verify", str(public), "-signature", str(signature)]
            self.assertEqual(subprocess.run(verify, input=signed_text(manifest), capture_output=True).returncode, 0)
            manifest["size"] += 1
            self.assertNotEqual(subprocess.run(verify, input=signed_text(manifest), capture_output=True).returncode, 0)
        with self.assertRaisesRegex(ValueError, "chip"):
            make_manifest(image, "esp32-4mb", "0.1.0", "")
        with self.assertRaisesRegex(ValueError, "flash size"):
            make_manifest(image, "esp32c3-8mb", "0.1.0", "")
        with self.assertRaisesRegex(ValueError, "exceeds"):
            make_manifest(image + bytes(0x200000), "esp32c3-4mb", "0.1.0", "")


if __name__ == "__main__":
    unittest.main()
