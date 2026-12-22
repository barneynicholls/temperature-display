"""Collect built images and the ESP Web Tools manifest for the flashing page in flash/.

Usage: python scripts/package.py VERSION OUTPUT_DIR
Build both boards first: FIRMWARE_VERSION=VERSION pio run -e d1_mini -e esp32c3
"""
import json
import os
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
BOOT_APP0 = CORE / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"

# (chip family, build, [(flash offset, image)])
BOARDS = [
    ("ESP8266", "d1_mini", [(0x0, "firmware.bin")]),
    (
        "ESP32-C3",
        "esp32c3",
        [
            (0x0, "bootloader.bin"),
            (0x8000, "partitions.bin"),
            (0xE000, BOOT_APP0),
            (0x10000, "firmware.bin"),
        ],
    ),
]


def main(version, out):
    builds = []
    for family, env, images in BOARDS:
        folder = out / "firmware" / env
        folder.mkdir(parents=True, exist_ok=True)
        parts = []
        for offset, image in images:
            source = image if isinstance(image, Path) else ROOT / ".pio/build" / env / image
            shutil.copyfile(source, folder / source.name)
            parts.append({"path": f"firmware/{env}/{source.name}", "offset": offset})
        builds.append({"chipFamily": family, "parts": parts})
    manifest = {
        "name": "Temperature display",
        "version": version,
        # Asks before erasing, so an update can keep the saved Wi-Fi details.
        "new_install_prompt_erase": True,
        "builds": builds,
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], Path(sys.argv[2]))
