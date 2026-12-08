"""Shrinks the pictures and music of a shipping copy, in place (tools/make_dist.ps1, Release only).

The originals in Resources/ are the sources and are never touched: only the folder given here is rewritten.

* PNG -> WebP under the same name (the engine reads the format from the file's bytes, so no config changes):
  lossy for painted textures, lossless for normal maps and pixel art, where every value matters.
* OGG -> Vorbis at a lower quality (the engine plays no Opus, and MP3 would be larger at equal sound).

A file is replaced only when the result is smaller. Needs Pillow and ffmpeg.

Usage: python tools/pack_media.py dist/Release/Resources
"""
import io
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

WEBP_QUALITY = 90
VORBIS_QUALITY = 1


def is_exact(path):
    """Pictures that must keep every value."""
    name = path.stem.lower()
    return name.endswith("_n") or name.endswith("_px") or "pixel" in path.as_posix().lower()


def pack_picture(path):
    with Image.open(path) as picture:
        if picture.mode not in ("RGB", "RGBA"):
            picture = picture.convert("RGBA")
        packed = io.BytesIO()
        if is_exact(path):
            picture.save(packed, "WEBP", lossless=True, quality=100, method=4, exact=True)
        else:
            picture.save(packed, "WEBP", quality=WEBP_QUALITY, alpha_quality=100, method=6)
    return packed.getvalue()


def pack_music(path):
    command = ["ffmpeg", "-v", "error", "-i", str(path), "-map_metadata", "0", "-vn",
               "-c:a", "libvorbis", "-q:a", str(VORBIS_QUALITY), "-f", "ogg", "-"]
    return subprocess.run(command, check=True, capture_output=True).stdout


def pack(path):
    before = path.stat().st_size
    packed = pack_picture(path) if path.suffix.lower() == ".png" else pack_music(path)
    if len(packed) >= before:
        return path.suffix.lower(), before, before
    path.write_bytes(packed)
    return path.suffix.lower(), before, len(packed)


def main():
    root = Path(sys.argv[1]).resolve()
    if root.name != "Resources" or "dist" not in root.parts:
        sys.exit(f"pack_media rewrites files in place: only a dist Resources folder, not {root}")
    files = [path for path in root.rglob("*") if path.suffix.lower() in (".png", ".ogg")]
    with ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        results = list(pool.map(pack, files))
    for suffix in (".png", ".ogg"):
        before = sum(old for kind, old, _ in results if kind == suffix)
        after = sum(new for kind, _, new in results if kind == suffix)
        print(f"packed {suffix}: {before / 1e6:.1f} MB -> {after / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
