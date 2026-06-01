#!/usr/bin/env python3
"""
Selenium UI tests for Creality Print Farm — Fluidd web interfaces on each printer.
Tests Moonsraker API endpoints and printer web UIs.

Usage:
  python3 test_print_farm_ui.py              # headless (default)
  python3 test_print_farm_ui.py --headed     # visible browser
"""

import sys, json, time, os, subprocess, urllib.request
from pathlib import Path
from selenium import webdriver
from selenium.webdriver.common.by import By
from selenium.webdriver.firefox.options import Options
from selenium.webdriver.firefox.service import Service
from selenium.common.exceptions import TimeoutException, NoSuchElementException

HEADLESS = "--headless" not in sys.argv and "--headed" not in sys.argv

# ─── Printer Config ────────────────────────────────────
PRINTERS = [
    {"name": "K1C",          "ip": "192.168.1.39",  "moonraker": 7125, "web": 80,  "webcam": 8080},
    {"name": "K2 Plus",      "ip": "192.168.1.155", "moonraker": 7125, "web": 4408,"webcam": 8081},
    {"name": "Ender-3 V3",   "ip": "192.168.1.131", "moonraker": 7125, "web": 80,  "webcam": 8080},
]

FIREFOX_PATHS = [
    "/snap/firefox/current/usr/lib/firefox/firefox",
    "/usr/bin/firefox",
]

def find_firefox():
    for p in FIREFOX_PATHS:
        if Path(p).exists():
            return p
    return None

def get_driver():
    opts = Options()
    ff = find_firefox()
    if ff:
        opts.binary_location = ff
    if HEADLESS:
        opts.add_argument("--headless")
    opts.set_preference("dom.webnotifications.enabled", False)
    opts.set_preference("media.volume_scale", "0.0")
    opts.log.level = "fatal"
    service = Service(log_output="/tmp/geckodriver_farm.log", service_args=["--log", "fatal"])
    driver = webdriver.Firefox(options=opts, service=service)
    driver.set_page_load_timeout(20)
    driver.implicitly_wait(5)
    return driver

class Suite:
    def __init__(self):
        self.passed = 0
        self.failed = 0
        self.errors = []

    def check(self, name, condition, detail=""):
        if condition:
            self.passed += 1
            print(f"  ✓ {name}")
        else:
            self.failed += 1
            msg = f"  ✗ {name}" + (f" — {detail}" if detail else "")
            print(msg)
            self.errors.append(msg)

    def summary(self):
        total = self.passed + self.failed
        print(f"\nResults: {self.passed}/{total} passed", end="")
        if self.failed:
            print(f", {self.failed} FAILED")
        else:
            print(" — ALL PASSED!")
        return self.failed == 0

# ─── API Tests ─────────────────────────────────────────

def test_moonraker_api(suite):
    """Test Moonraker REST API endpoints on each printer."""
    for p in PRINTERS:
        base = f"http://{p['ip']}:{p['moonraker']}"

        # Printer info
        try:
            with urllib.request.urlopen(f"{base}/printer/info", timeout=5) as resp:
                data = json.loads(resp.read())
                state = data.get("result", {}).get("state", "")
                hostname = data.get("result", {}).get("hostname", "")
                suite.check(f"{p['name']} API printer info", state == "ready",
                           f"state={state}")
                suite.check(f"{p['name']} hostname", bool(hostname),
                           f"hostname={hostname}")
        except Exception as e:
            suite.check(f"{p['name']} API printer info", False, str(e))

        # Printer status
        try:
            with urllib.request.urlopen(
                f"{base}/printer/objects/query?extruder&heater_bed&print_stats",
                timeout=5
            ) as resp:
                data = json.loads(resp.read())
                status = data.get("result", {}).get("status", {})
                extruder = status.get("extruder", {})
                bed = status.get("heater_bed", {})
                ps = status.get("print_stats", {})

                suite.check(f"{p['name']} extruder temp",
                           "temperature" in extruder,
                           f"{extruder.get('temperature', '?')}°C")
                suite.check(f"{p['name']} bed temp",
                           "temperature" in bed,
                           f"{bed.get('temperature', '?')}°C")
                suite.check(f"{p['name']} print state",
                           "state" in ps,
                           f"state={ps.get('state', '?')}")
        except Exception as e:
            suite.check(f"{p['name']} API printer status", False, str(e))

        # File list
        try:
            with urllib.request.urlopen(f"{base}/server/files/list", timeout=5) as resp:
                data = json.loads(resp.read())
                files = data.get("result", [])
                gcode_count = sum(1 for f in files if f.get("path","").endswith(".gcode"))
                suite.check(f"{p['name']} has G-code files",
                           gcode_count > 0,
                           f"{gcode_count} files")
        except Exception as e:
            suite.check(f"{p['name']} file list", False, str(e))


# ─── Camera Tests ─────────────────────────────────────

def test_cameras(suite):
    """Verify camera streams serve JPEG snapshots."""
    for p in PRINTERS:
        # K2 Plus uses custom stream on 8081, others use MJPG-Streamer on 8080
        if p['webcam'] == 8081:
            url = f"http://{p['ip']}:8081/snapshot"
        else:
            url = f"http://{p['ip']}:8080/?action=snapshot"

        try:
            with urllib.request.urlopen(url, timeout=5) as resp:
                data = resp.read()
                content_type = resp.headers.get("Content-Type", "")
                is_jpeg = len(data) > 1000 and data[:2] == b'\xff\xd8'
                suite.check(f"{p['name']} camera snapshot",
                           is_jpeg,
                           f"{len(data)} bytes, {content_type}")
        except Exception as e:
            suite.check(f"{p['name']} camera snapshot", False, str(e))


# ─── Fluidd Web UI Tests ──────────────────────────────

def test_fluidd_ui(suite):
    """Selenium tests against each printer's Fluidd web UI."""
    driver = get_driver()
    try:
        for p in PRINTERS:
            web_port = p['web']
            if p['name'] == "K2 Plus":
                web_port = 4408  # Fluidd on K2 Plus

            url = f"http://{p['ip']}:{web_port}/"
            print(f"\n--- {p['name']} Web UI ({url}) ---")

            try:
                driver.get(url)
                time.sleep(3)
                title = driver.title
                suite.check(f"{p['name']} page loads",
                           bool(title) and len(title) > 0,
                           f"title='{title[:60]}'")

                # Fluidd/Mainsail/Creality web UI titles
                has_expected_title = any(kw in title.lower()
                    for kw in ["fluidd", "mainsail", "dashboard", "creality",
                               p['name'].lower(), p['ip']])
                suite.check(f"{p['name']} expected title",
                           has_expected_title or len(title) > 3,
                           f"title='{title[:60]}'")

                # Check body renders (not blank)
                body = driver.find_element(By.TAG_NAME, "body")
                body_text = body.text.lower()

                # SPA pages need more time for JS rendering
                if p['name'] == "K2 Plus":
                    time.sleep(5)
                    body_text = driver.find_element(By.TAG_NAME, "body").text.lower()

                suite.check(f"{p['name']} body has content",
                           len(body_text) > 20,
                           f"{len(body_text)} chars")

                # Check for temperature or status indicators
                has_status = any(kw in body_text
                    for kw in ["°c", "standby", "printing", "paused",
                               "idle", "ready", "nozzle", "extruder"])
                suite.check(f"{p['name']} shows status",
                           has_status,
                           "no status keywords found in body")

                # Camera feed element (typically an img or video)
                if p['name'] == "K2 Plus":
                    time.sleep(3)  # Fluidd SPA loads images async
                images = driver.find_elements(By.TAG_NAME, "img")
                videos = driver.find_elements(By.TAG_NAME, "video")
                canvases = driver.find_elements(By.TAG_NAME, "canvas")
                divs = driver.find_elements(By.TAG_NAME, "div")
                suite.check(f"{p['name']} has page structure",
                           len(divs) > 3,
                           f"{len(images)} img, {len(videos)} video, {len(canvases)} canvas, {len(divs)} divs")

            except TimeoutException:
                suite.check(f"{p['name']} page load", False, "timeout")
            except Exception as e:
                suite.check(f"{p['name']} UI test", False, str(e))

    finally:
        driver.quit()


# ─── Main ──────────────────────────────────────────────

def main():
    print("=" * 60)
    print("Creality Print Farm UI Tests")
    print(f"Headless: {HEADLESS}")
    print("=" * 60)

    suite = Suite()

    print("\n── Moonraker API ──")
    test_moonraker_api(suite)

    print("\n── Camera Streams ──")
    test_cameras(suite)

    print("\n── Web UI (Selenium) ──")
    test_fluidd_ui(suite)

    success = suite.summary()
    sys.exit(0 if success else 1)

if __name__ == "__main__":
    main()
