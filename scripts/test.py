#!/usr/bin/env python3
"""Static consistency checks for the JellyFishing Together repository."""
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[1]
cfg = (root / "JellyFishing" / "config.h").read_text(encoding="utf-8")
ino = (root / "JellyFishing" / "JellyFishing.ino").read_text(encoding="utf-8")
web = (root / "JellyFishing" / "web.h").read_text(encoding="utf-8")
readme = (root / "README.md").read_text(encoding="utf-8")
flashing = (root / "FLASHING.md").read_text(encoding="utf-8")
guide = (root / "docs" / "从买到玩.html").read_text(encoding="utf-8")
manifest = json.loads((root / "docs" / "manifest.json").read_text(encoding="utf-8"))
bat = (root / "firmware" / "一键烧录.bat").read_bytes()

errors = []


def check(cond, msg):
    if not cond:
        errors.append(msg)


check((root / "JellyFishing" / "JellyFishing.ino").exists(), "Arduino sketch main file missing")
for name, value in {"TFT_SCLK": 12, "TFT_MOSI": 11, "TFT_RST": 8, "TFT_DC": 9, "TFT_CS": 10}.items():
    check(re.search(r"#define\s+" + name + r"\s+" + str(value) + r"\b", cfg), "config.h pin mismatch: " + name)
for pin in (12, 11, 8, 9, 10):
    check("GPIO%d" % pin in readme, "README missing GPIO%d" % pin)
for token in ("drawNet", "bagAng", "spawnWave", "Swimmer", "Catch!", "pendingWave",
              "s.dir = s.vx >= 0", "angDiff", "vby = ca",
              "int8_t dir", "s.phase = ", "BTN_SWING_CD", "AUTO_SWING_CD",
              "nextAutoSwing", "doSwing(who, ms, true, true)", "r.status===429"):
    check(token in ino or token in web, "Missing implementation token: " + token)
spr = (root / "gen_sprites.py").read_text(encoding="utf-8")
check("mirror(fish(fr))" in spr, "Sprite orientation convention (head right + mirror) missing")
check("跳跃挥网" in web, "Jump button must swing the net at the same time")
for act in ("/a?act=wave&n=", "act('jump','sb',this)", "act('swing','pt',this)"):
    check(act in web, "Missing web action: " + act)
check('AP_SSID "JellyFishTank"' in cfg, "Wrong AP SSID")
check("192.168.4.1" in web and "192.168.4.1" in flashing, "Missing AP URL")
check(manifest["version"] == "1.0.0", "manifest version mismatch")
check(manifest["builds"][0]["chipFamily"] == "ESP32-S3", "Wrong chipFamily")
check([p["offset"] for p in manifest["builds"][0]["parts"]] == [0, 32768, 57344, 65536], "Wrong flash offsets")
check(all((root / "docs" / "images" / n).exists() for n in ("ui-overview.png", "game-screen.png", "web-ui.png")),
      "Missing UI images in docs/images")
check("docs/images/ui-overview.png" in readme, "README missing interface screenshot")
check("images/ui-overview.png" in guide, "Guide HTML missing interface screenshot")
sums = root / "docs" / "firmware" / "SHA256SUMS"
if sums.exists():
    names = [line.split()[1] for line in sums.read_text(encoding="utf-8").splitlines() if line.strip()]
    check(set(names) == {"bootloader.bin", "partitions.bin", "boot_app0.bin", "jellyfishing.bin"},
          "SHA256SUMS entries mismatch")
check(b"chcp 936" in bat and b"%~dp0" in bat, "one-click bat missing chcp 936 / %~dp0")
try:
    bat.decode("gbk")
except UnicodeDecodeError:
    errors.append("one-click bat must be GBK encoded")

if errors:
    for e in errors:
        print("FAIL:", e)
    raise SystemExit(1)
print("OK: pin map, actions, physics tokens, images, manifest, docs and bat encoding are consistent")
