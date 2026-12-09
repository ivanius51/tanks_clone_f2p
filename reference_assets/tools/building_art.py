"""Placeholder building art: three layers per style and size (interior, walls, roof) plus the front facade.

Replace with the generated art from art_ref/buildings/PROMPTS.md later; the file names stay the same.
Writes reference_assets/art_hd/buildings/<style>_<2|4>_<layer>.png (64 px per tile) and copies them to
TanksClone/Resources/textures/buildings/. Run: py -3 reference_assets/tools/building_art.py
"""
import os
import random
import shutil

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT_SRC = os.path.join(ROOT, "reference_assets", "art_hd", "buildings")
OUT_RES = os.path.join(ROOT, "TanksClone", "Resources", "textures", "buildings")
TILE_PX = 64
# Wall thickness of the ring in tiles (the game's cell grid is 8 cells per tile).
RING = 0.25

STYLES = {
    "city": dict(wall=(150, 66, 48), mortar=(96, 42, 30), roof=(112, 52, 44), roof_dark=(76, 34, 30), floor=(150, 130, 100), glass=(60, 84, 112), door=(58, 44, 32)),
    "field": dict(wall=(226, 214, 186), mortar=(96, 66, 36), roof=(196, 160, 84), roof_dark=(150, 116, 56), floor=(140, 108, 70), glass=(92, 112, 120), door=(92, 62, 36)),
    "dirt": dict(wall=(150, 112, 80), mortar=(104, 76, 52), roof=(118, 98, 80), roof_dark=(84, 68, 54), floor=(88, 66, 48), glass=(50, 44, 36), door=(66, 48, 34)),
}


def shade(c, f):
    return tuple(max(0, min(255, int(v * f))) for v in c) + (255,)


def noisy(img, rng, amount=10):
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a:
                d = rng.randint(-amount, amount)
                px[x, y] = (max(0, min(255, r + d)), max(0, min(255, g + d)), max(0, min(255, b + d)), a)


def walls(style, s, size):
    p = STYLES[style]
    rng = random.Random(size * 31 + len(style))
    img = Image.new("RGBA", (s, s), shade(p["mortar"], 0.8))
    d = ImageDraw.Draw(img)
    t = int(RING * TILE_PX)
    # Bricks (or plaster / clay) over the whole canvas; the game only draws the ring cells.
    bh = 8
    for row in range(s // bh):
        off = (row % 2) * 8
        for x in range(-16, s, 16):
            f = 0.9 + 0.2 * rng.random()
            d.rectangle([x + off + 1, row * bh + 1, x + off + 14, row * bh + bh - 1], fill=shade(p["wall"], f))
    # Darker inner edge of the ring so the thickness reads.
    d.rectangle([t - 2, t - 2, s - t + 1, s - t + 1], outline=shade(p["mortar"], 0.7), width=2)
    d.rectangle([0, 0, s - 1, s - 1], outline=shade(p["mortar"], 0.5), width=2)
    noisy(img, rng)
    return img


def roof(style, s, size):
    p = STYLES[style]
    rng = random.Random(size * 17 + len(style) * 3)
    img = Image.new("RGBA", (s, s), shade(p["roof"], 1.0))
    d = ImageDraw.Draw(img)
    row = 7 if style != "dirt" else 10
    for y in range(0, s, row):
        d.line([0, y, s, y], fill=shade(p["roof_dark"], 0.9), width=2)
        if style == "city":
            for x in range((y // row % 2) * 6, s, 12):
                d.line([x, y, x, y + row], fill=shade(p["roof_dark"], 1.0), width=1)
    if style == "dirt":
        # Single slope: planks run down the slope, lighter on the high side.
        for x in range(0, s, 9):
            d.line([x, 0, x, s], fill=shade(p["roof_dark"], 1.0), width=1)
        d.rectangle([0, 0, s - 1, 5], fill=shade(p["roof_dark"], 0.7))
    else:
        d.rectangle([0, s // 2 - 3, s - 1, s // 2 + 3], fill=shade(p["roof_dark"], 0.75))
        if style == "field":
            d.line([0, 0, s // 2, s // 2], fill=shade(p["roof_dark"], 0.8), width=3)
            d.line([s - 1, 0, s // 2, s // 2], fill=shade(p["roof_dark"], 0.8), width=3)
            d.line([0, s - 1, s // 2, s // 2], fill=shade(p["roof_dark"], 0.8), width=3)
            d.line([s - 1, s - 1, s // 2, s // 2], fill=shade(p["roof_dark"], 0.8), width=3)
    chimneys = 2 if size == 4 else 1
    for i in range(chimneys):
        cx = int(s * (0.7 - 0.4 * i))
        d.rectangle([cx, 6, cx + 12, 18], fill=(130, 122, 114, 255), outline=(40, 30, 26, 255))
        d.rectangle([cx + 3, 9, cx + 9, 15], fill=(30, 28, 26, 255))
    # Skylights make the roof read as a house from above.
    for i in range(size - 1):
        x = int(s * (0.2 + 0.3 * i))
        d.rectangle([x, int(s * 0.62), x + 14, int(s * 0.62) + 12], fill=shade(p["glass"], 1.3), outline=(30, 24, 20, 255))
    # Door canopy at the bottom edge.
    d.rectangle([s // 2 - 12, s - 14, s // 2 + 12, s - 2], fill=shade(p["door"], 1.0), outline=(30, 24, 20, 255))
    d.rectangle([0, 0, s - 1, s - 1], outline=(30, 20, 18, 255), width=2)
    noisy(img, rng, 8)
    return img


def interior(style, s, size):
    p = STYLES[style]
    rng = random.Random(size * 5 + len(style))
    img = Image.new("RGBA", (s, s), shade(p["floor"], 1.0))
    d = ImageDraw.Draw(img)
    for y in range(0, s, 12):
        d.line([0, y, s, y], fill=shade(p["floor"], 0.8), width=1)
    for _ in range(size * 3):
        x, y = rng.randint(14, s - 40), rng.randint(14, s - 40)
        d.rectangle([x, y, x + 18, y + 12], fill=shade(p["door"], 1.2), outline=(30, 24, 20, 255))
    noisy(img, rng, 10)
    return img


def front(style, s, size):
    p = STYLES[style]
    rng = random.Random(size * 13 + len(style))
    h = s // 2
    img = Image.new("RGBA", (s, h), shade(p["wall"], 1.0))
    d = ImageDraw.Draw(img)
    for row in range(h // 8):
        d.line([0, row * 8, s, row * 8], fill=shade(p["mortar"], 1.0), width=1)
    windows = 2 if size == 2 else 6
    per = windows if size == 2 else 3
    for i in range(per):
        x = int(s * (i + 0.5) / per) - 9
        d.rectangle([x, 8, x + 18, 26], fill=shade(p["glass"], 1.0), outline=shade(p["mortar"], 0.5), width=2)
    d.rectangle([s // 2 - 9, h - 26, s // 2 + 9, h - 1], fill=shade(p["door"], 1.0), outline=shade(p["mortar"], 0.5), width=2)
    d.rectangle([0, h - 4, s - 1, h - 1], fill=shade(p["mortar"], 0.8))
    noisy(img, rng)
    return img


LAYERS = {"walls": walls, "roof": roof, "interior": interior, "front": front}


def main():
    os.makedirs(OUT_SRC, exist_ok=True)
    os.makedirs(OUT_RES, exist_ok=True)
    for style in STYLES:
        for size in (2, 4):
            s = size * TILE_PX
            for layer, fn in LAYERS.items():
                name = "%s_%d_%s.png" % (style, size, layer)
                path = os.path.join(OUT_SRC, name)
                fn(style, s, size).save(path)
                shutil.copyfile(path, os.path.join(OUT_RES, name))
    print("wrote %d files" % (len(STYLES) * 2 * len(LAYERS)))


if __name__ == "__main__":
    main()
