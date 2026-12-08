"""Adds ground_5..16 to the dirt, desert and field tilesets: copies of ground_1..4 (each used three times with different features) with their own boulders, mounds and holes.

The base of a copy is the original tile, so the large shapes stay the same; the new features stay away from the
border (details keep the tile seamless). Re-running rewrites ground_5..16 from ground_1..4.

    python tools/extend_ground_variants.py
"""

import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARGIN = 8
STYLES = {
    "dirt": {"stone": (126, 104, 78), "shadow": (40, 30, 22), "cap": (158, 134, 100), "relief": 2.4},
    "desert": {"stone": (150, 126, 90), "shadow": (70, 54, 36), "cap": (188, 164, 124), "relief": 2.4},
    "field": {"stone": (110, 110, 104), "shadow": (22, 28, 20), "cap": (150, 150, 142), "relief": 2.2},
}


def relief(pixels, cx, cy, radius, height):
    size = pixels.shape[0]
    y, x = np.mgrid[0:size, 0:size]
    d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2)
    h = np.where(d < radius, height * (1 - (d / radius) ** 2) ** 2, 0.0)
    gy, gx = np.gradient(h)
    factor = np.where(d < radius * 1.1, np.clip(1 + (gx * -0.7 + gy * -0.7) * 0.9, 0.75, 1.25), 1.0)
    pixels *= factor[..., np.newaxis]


def disc(pixels, cx, cy, rx, ry, color, strength=1.0):
    size = pixels.shape[0]
    y, x = np.mgrid[0:size, 0:size]
    mask = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0
    pixels[mask] = pixels[mask] * (1 - strength) + np.array(color) * strength


def boulder(pixels, rng, style, scale):
    radius = float(rng.uniform(4.5, 7.5)) * scale
    margin = MARGIN * scale + radius + 3 * scale
    cx, cy = rng.uniform(margin, pixels.shape[0] - margin, 2)
    disc(pixels, cx + radius * 0.5, cy + radius * 0.55, radius * 1.25, radius * 0.8, style["shadow"], 0.55)
    disc(pixels, cx, cy, radius, radius * 0.8, style["stone"])
    disc(pixels, cx - radius * 0.2, cy - radius * 0.3, radius * 0.8, radius * 0.45, style["cap"], 0.8)


def extend(name, style):
    for variant in range(5, 17):
        index = (variant - 1) % 4 + 1
        for folder in ("art_hd", "art"):
            source = Image.open(os.path.join(ROOT, folder, "tilesets", name, "ground_%d.png" % index)).convert("RGBA")
            scale = source.width / 64.0
            rng = np.random.default_rng(7000 + variant * 31 + len(name))
            pixels = np.asarray(source.convert("RGB")).astype(float)
            for _ in range(int(rng.choice([1, 2]))):
                radius = float(rng.uniform(9.0, 14.0)) * scale
                low, high = MARGIN * scale + radius, pixels.shape[0] - MARGIN * scale - radius
                cx, cy = rng.uniform(low, high, 2)
                relief(pixels, cx, cy, radius, float(rng.choice([-1, 1]) * rng.uniform(0.6, 1.0) * style["relief"] * scale))
            for _ in range(int(rng.choice([0, 1, 2]))):
                boulder(pixels, rng, style, scale)
            result = Image.fromarray(np.clip(pixels, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
            result.putalpha(source.getchannel("A"))
            result.save(os.path.join(ROOT, folder, "tilesets", name, "ground_%d.png" % variant))


def main():
    for name, style in STYLES.items():
        extend(name, style)


if __name__ == "__main__":
    main()
