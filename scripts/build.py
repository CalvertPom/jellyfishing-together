#!/usr/bin/env python3
"""Build JellyFishing Together firmware with arduino-cli and stage four flash segments."""
import glob
import hashlib
import os
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / "JellyFishing"
BUILD = ROOT / "build"
OUT = ROOT / "docs" / "firmware"
FQBN = "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=huge_app"


def find_boot_app0():
    candidates = []
    for base in (
        os.environ.get("ARDUINO_DIRECTORIES_DATA"),
        str(Path.home() / "AppData" / "Local" / "Arduino15"),
        str(Path.home() / ".arduino15"),
    ):
        if base:
            candidates += glob.glob(
                os.path.join(base, "packages", "esp32", "hardware", "esp32", "*", "tools", "partitions", "boot_app0.bin")
            )
    if not candidates:
        raise SystemExit("boot_app0.bin not found; install esp32 core first")
    return Path(sorted(candidates)[-1])


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    cli = os.environ.get("ARDUINO_CLI", "arduino-cli")
    cmd = [
        cli, "compile", "--fqbn", FQBN,
        "--build-path", str(BUILD),
        "--output-dir", str(BUILD),
        str(SKETCH),
    ]
    libs = os.environ.get("ARDUINO_LIBS")
    if libs:
        cmd += ["--libraries", libs]
    subprocess.run(cmd, check=True)

    def pick(*names):
        for name in names:
            p = BUILD / name
            if p.exists():
                return p
        return BUILD / names[-1]

    segments = {
        "bootloader.bin": pick("JellyFishing.ino.bootloader.bin", "bootloader.bin"),
        "partitions.bin": pick("JellyFishing.ino.partitions.bin", "partitions.bin"),
        "boot_app0.bin": find_boot_app0(),
        "jellyfishing.bin": BUILD / "JellyFishing.ino.bin",
    }
    for name, src in segments.items():
        if not src.exists():
            raise SystemExit("Missing segment: " + str(src))

    # STAGE=0 时只编译校验，不覆盖仓库内已实机验证的固件（CI 用）
    if os.environ.get("STAGE", "1") == "0":
        print("Build OK (check-only, no staging)")
        return

    OUT.mkdir(parents=True, exist_ok=True)
    for name, src in segments.items():
        shutil.copy2(src, OUT / name)
    for stale in OUT.glob("*.bin"):
        if stale.name not in segments:
            stale.unlink()

    merged = BUILD / "JellyFishing.ino.merged.bin"
    if merged.exists():
        shutil.copy2(merged, ROOT / "firmware" / "jellyfishing-merged-16MB.bin")

    lines = [" ".join((sha256(OUT / name), name)) for name in segments]
    (OUT / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
    for line in lines:
        print(line)
    print("Staged 4 segments + SHA256SUMS in", OUT)


if __name__ == "__main__":
    main()
