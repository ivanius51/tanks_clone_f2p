"""Splat strips for the base ground (tile_merge.json "splat"): Resources/textures/merge/splat_<tileset>.png.

A strip holds a few square seamless pictures side by side: the first is the base ground, the others lie over it in patches
(the game mixes them by smooth noise at the start of a level, see CreateSplatSprite in ui/Background.cpp).

    python tools/gen_splat.py
"""
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "..", "art_ref", "ground")
OUT = os.path.join(HERE, "..", "..", "TanksClone", "Resources", "textures", "merge")
SIZE = 512

# tileset: [(source image in art_ref/ground, BGR-free RGB gain)] first = base
STRIPS = {
    "city": [("city_concrete", (1.0, 1.0, 1.0)), ("city_ground", (1.05, 1.05, 1.08)), ("city_dirt", (1.7, 1.55, 1.35))],
    "dirt": [("dirt_ground", (1.0, 1.0, 1.0)), ("dirt_ground", (1.45, 1.3, 1.15)), ("dirt_dirt", (1.5, 1.4, 1.3))],
    "field": [("field_ground", (1.0, 1.0, 1.0)), ("field_ground", (1.18, 1.12, 0.8)), ("field_dirt", (1.35, 1.3, 1.25))],
    "desert": [("desert_ground", (1.0, 1.0, 1.0)), ("desert_ground", (0.86, 0.82, 0.76)), ("desert_dirt", (1.1, 1.1, 1.1))],
    "snow": [("snow_ground", (1.0, 1.0, 1.0)), ("snow_ground", (0.9, 0.94, 1.04)), ("snow_dirt", (1.25, 1.25, 1.25))],
}


def seamless(a, band=0.25):
    for axis in (1, 0):
        n = a.shape[axis]
        t = np.clip(np.minimum(np.arange(n) + 0.5, n - np.arange(n) - 0.5) / (band * n), 0, 1)
        w = (t * t * (3 - 2 * t)).astype(np.float32)
        w = w[None, :, None] if axis == 1 else w[:, None, None]
        a = a * w + np.roll(a, n // 2, axis=axis) * (1 - w)
    return a


def piece(name, gain):
    img = Image.open(os.path.join(REF, name + ".png")).convert("RGB")
    img = img.crop((0, 0, 1024, 1024)).resize((SIZE, SIZE), Image.LANCZOS)
    a = np.asarray(img, dtype=np.float32) * np.array(gain, dtype=np.float32)
    return np.clip(seamless(a), 0, 255).astype(np.uint8)


if __name__ == "__main__":
    for tileset, sources in STRIPS.items():
        strip = np.concatenate([piece(n, g) for n, g in sources], axis=1)
        Image.fromarray(strip).save(os.path.join(OUT, "splat_%s.png" % tileset))
        print("splat_%s.png" % tileset, strip.shape)
