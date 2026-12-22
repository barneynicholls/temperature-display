"""Gzip everything in web/ into src/web_assets.h so the firmware is a single image.

Runs before each PlatformIO build, or by hand: python scripts/embed_web.py
"""
import gzip
from pathlib import Path

TYPES = {
    ".html": "text/html; charset=utf-8",
    ".css": "text/css",
    ".js": "application/javascript",
    ".json": "application/json",
    ".svg": "image/svg+xml",
    ".png": "image/png",
    ".ico": "image/x-icon",
    ".woff2": "font/woff2",
}


def generate(root):
    web = root / "web"
    arrays, table = [], []
    files = sorted(p for p in web.rglob("*") if p.is_file())
    for index, path in enumerate(files):
        if path.suffix not in TYPES:
            raise SystemExit(f"web/{path.name}: add its content type to embed_web.py")
        # mtime=0 keeps the output identical from one build to the next.
        data = gzip.compress(path.read_bytes(), 9, mtime=0)
        body = ",".join(str(b) for b in data)
        arrays.append(f"static const uint8_t kAsset{index}[] PROGMEM = {{{body}}};")
        url = "/" + path.relative_to(web).as_posix()
        table.append(f'    {{"{url}", "{TYPES[path.suffix]}", kAsset{index}, {len(data)}}},')
    text = "\n".join(
        [
            "// Generated from web/ by scripts/embed_web.py. Do not edit.",
            "#pragma once",
            "#include <Arduino.h>",
            "",
            "struct WebAsset {",
            "  const char* path;",
            "  const char* type;",
            "  const uint8_t* data;",
            "  size_t size;",
            "};",
            "",
            *arrays,
            "",
            "static const WebAsset kWebAssets[] = {",
            *table,
            "};",
            "",
        ]
    )
    out = root / "src" / "web_assets.h"
    if not out.exists() or out.read_text() != text:
        out.write_text(text)


try:
    Import("env")  # noqa: F821 (provided by PlatformIO)
    project = Path(env["PROJECT_DIR"])  # noqa: F821
except NameError:
    project = Path(__file__).resolve().parent.parent

generate(project)
