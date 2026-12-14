"""Exercise the shipped UI in Chromium against a synthetic local REST fixture."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread

from playwright.sync_api import expect, sync_playwright

ROOT = Path(__file__).resolve().parents[1]
CONFIG = {
    "ssid": "Fixture Wi-Fi", "hostname": "openscalebridge", "ntp": "pool.ntp.org",
    "timezone": "CET-1CEST,M3.5.0,M10.5.0/3", "scale": "", "history": False,
    "queue_limit": 256, "log_level": 2, "has_wifi_password": True,
}
PROFILE_NAME = "<fixture> Runner"
PROFILE = {
    "id": 42, "name": PROFILE_NAME, "enabled": True, "scale_user": 2, "height_cm": 175,
    "min_centi_kg": 6000, "max_centi_kg": 8000, "last_centi_kg": 7420,
    "export": False, "metrics": 15, "has_token": True,
}
READING = {
    "slot": 0, "stamp": 504921600, "owner": 42, "name": "Testprofil",
    "time": 1767225600, "weight_kg": 74.2, "fat_percent": 18.5, "state": "local",
}
MOCK = {
    "/api/v1/status": {
        "latest": READING, "ble": "received", "capture": "stored",
        "network": {"connected": True, "ip": "192.0.2.10", "rssi": -49},
        "exports": {"last_http_status": 0, "last_success": 0, "pending": 0, "failed": 0},
        "system": {"version": "0.1.0-dev", "uptime_seconds": 200},
    },
    "/api/v1/config": CONFIG,
    "/api/v1/users": {"items": [PROFILE]},
    "/api/v1/scales": {
        "status": "scanning",
        "items": [{"name": "Medisana BS 444", "mac": "02:00:00:00:00:01", "rssi": -54}],
    },
    "/api/v1/measurements": {"items": [READING]},
    "/api/v1/system/info": {
        "version": "0.1.0-dev", "commit": "fixture", "build_time": "2026-01-01",
        "variant": "esp32c3-4mb", "chip": "ESP32-C3", "flash_bytes": 4 * 1024**2,
        "free_heap": 90000, "min_free_heap": 78000, "partition": "ota_0",
        "nvs_records": 1, "damaged_records": 0, "queue_limit": 256,
    },
    "/api/v1/logs": {"events": [{"uptime": 123, "component": "bluetooth", "event": "received"}]},
    "/api/v1/ota/status": {
        "signature_key_configured": True, "github_configured": True,
        "status": "available", "version": "0.1.0", "notes": "Synthetic release notes",
    },
}


class FixtureHandler(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def json_response(self, value):
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(json.dumps(value).encode())

    def do_GET(self):
        path = self.path.partition("?")[0]
        if path in MOCK:
            if self.headers.get("X-OSB-Client") != "local-v1":
                self.send_error(403)
                return
            self.json_response(MOCK[path])
            return
        super().do_GET()

    def do_POST(self):
        if self.headers.get("X-OSB-Client") != "local-v1":
            self.send_error(403)
            return
        data = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.server.mutations.append((self.path, data))
        self.json_response({"ok": True})


def smoke(browser, server):
    origin = f"http://127.0.0.1:{server.server_port}"
    context = browser.new_context(locale="en-US", timezone_id="Europe/Berlin",
                                  viewport={"width": 1200, "height": 800})
    context.route("**/*", lambda route: route.continue_() if route.request.url.startswith(origin + "/") else route.abort())
    page = context.new_page()
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.goto(origin)
    expect(page.locator("#weight")).to_have_text("74.2 kg")
    expect(page.locator("#reading-subtitle")).to_contain_text(READING["name"])
    page.select_option("#language", "de")
    expect(page.locator("#weight")).to_have_text("74,2 kg")
    expect(page.locator("#dashboard h1")).to_have_text("Übersicht")
    page.get_by_role("link", name="Netzwerk").click()
    expect(page.locator("#network-form input[name=ssid]")).to_have_value(CONFIG["ssid"])
    expect(page.locator("#network-form input[name=wifi_password]")).to_have_value("")
    page.get_by_role("link", name="Waage", exact=True).click()
    page.get_by_role("button", name="Medisana BS 444", exact=False).click()
    page.get_by_role("button", name="Waage speichern").click()
    expect(page.locator("#notice")).to_contain_text("Waage gespeichert")
    assert server.mutations[-1] == ("/api/v1/config", {"scale": "02:00:00:00:00:01", "history": False})
    page.get_by_role("link", name="Benutzer und Exporte").click()
    page.select_option("#user-select", "42")
    expect(page.locator("#user-form input[name=name]")).to_have_value(PROFILE_NAME)
    expect(page.locator("#user-form input[name=token]")).to_have_value("")
    page.get_by_role("link", name="Messwerte").click()
    expect(page.locator("#measurements")).to_contain_text("74,2 kg")
    page.get_by_role("link", name="System", exact=True).click()
    expect(page.locator("#release-notes")).to_have_text("Synthetic release notes")
    expect(page.locator("#ota-install")).to_be_visible()
    page.get_by_role("link", name="Übersicht").click()
    expect(page.locator("#weight")).to_have_text("74,2 kg")
    expect(page.locator("#notice")).to_be_hidden()
    screenshots = ROOT / ".build" / "screenshots"
    screenshots.mkdir(parents=True, exist_ok=True)
    page.screenshot(path=screenshots / "dashboard-desktop.png")
    page.set_viewport_size({"width": 390, "height": 844})
    assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
    page.screenshot(path=screenshots / "dashboard-mobile.png")
    assert not errors, errors
    context.close()


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 0), partial(FixtureHandler, directory=ROOT / "web")) as server:
        server.mutations = []
        Thread(target=server.serve_forever, daemon=True).start()
        try:
            with sync_playwright() as playwright:
                browser = playwright.chromium.launch()
                smoke(browser, server)
                print("Chromium UI smoke test passed")
        finally:
            server.shutdown()
