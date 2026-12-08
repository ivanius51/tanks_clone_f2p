"""Wooden supply crate with strong plank / bevel relief, for the fake-3D lighting (the shader derives bump from brightness
when a sprite has no normal map, so the planks, gaps, nails and bevel are drawn with real contrast).

Spliced into the committed common atlas (SD 16 px, HD 32 px) by `py -3 tools/crate_art.py`; nothing else in the atlas changes.
`py -3 tools/crate_art.py --preview` writes art_compare/crate.png (4x, on a dirt floor).
"""
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image  # noqa: E402
import gen_placeholder_art as art  # noqa: E402

WOOD = (184, 130, 70)
GAP = (52, 32, 18)
METAL = (150, 156, 166)
GOLD = (240, 204, 74)


def tone(color, f):
    return tuple(max(0, min(255, int(v * f))) for v in color) + (255,)


def draw_crate(n):
    """n = 16 (SD) or 32 (HD). Lit from the top-left like the rest of the game."""
    rng = random.Random(n * 7 + 1)
    img = Image.new("RGBA", (n, n), tone(GAP, 1.0))
    u = max(1, n // 16)
    planks = 4 if n >= 32 else 3
    inner = n - 2 * u
    ph = inner // planks
    for p in range(planks):
        y0 = u + p * ph
        h = ph if p < planks - 1 else n - u - y0
        base = 0.9 + 0.12 * ((p * 5) % 3) / 2
        for y in range(y0, y0 + h - u):
            for x in range(u, n - u):
                grain = 0.88 + 0.2 * (0.5 + 0.5 * ((x * 3 + p * 11 + (y - y0) * 2) % 7 < 3)) * rng.random() + rng.random() * 0.05
                img.putpixel((x, y), tone(WOOD, base * grain))
        for x in range(u, n - u):  # light top edge, dark bottom edge of every plank
            img.putpixel((x, y0), tone(WOOD, 1.38))
            img.putpixel((x, y0 + h - u - 1), tone(WOOD, 0.62))
    for d in range(u):  # outer bevel
        for i in range(d, n - d):
            img.putpixel((i, d), tone(WOOD, 1.5))
            img.putpixel((d, i), tone(WOOD, 1.35))
            img.putpixel((i, n - 1 - d), tone(GAP, 0.7))
            img.putpixel((n - 1 - d, i), tone(GAP, 0.7))
    for i in range(2 * u, n - 2 * u):  # diagonal brace
        for t in range(u):
            for x, y in ((i, i + t), (n - 1 - i, i + t)):
                if 0 <= y < n:
                    img.putpixel((x, y), tone(WOOD, 0.58 if t == 0 else 0.78))
    c = 3 * u
    for x, y in ((0, 0), (n - c, 0), (0, n - c), (n - c, n - c)):  # metal corner brackets with a nail
        for yy in range(y, y + c):
            for xx in range(x, x + c):
                img.putpixel((xx, yy), tone(METAL, 0.8))
        for k in range(c):
            img.putpixel((x + k, y), tone(METAL, 1.35))
            img.putpixel((x, y + k), tone(METAL, 1.35))
        img.putpixel((x + u, y + u), tone(METAL, 1.5))
    m = n // 2 - 2 * u  # gold emblem: something is inside
    for yy in range(m, m + 4 * u):
        for xx in range(m, m + 4 * u):
            edge = yy in (m, m + 4 * u - 1) or xx in (m, m + 4 * u - 1)
            img.putpixel((xx, yy), tone(GOLD, 0.7 if edge else 1.0))
    for yy in range(m + u, m + 3 * u):
        for xx in range(m + u, m + 3 * u):
            img.putpixel((xx, yy), (255, 246, 206, 255))
    return img


def splice():
    for folder, n in (("textures", 16), ("textures_hd", 32)):
        base = os.path.join(art.GAME, "Resources", folder, "common")
        m = re.search(r"<key>crate</key>\s*<dict>\s*<key>frame</key><string>\{\{(\d+),(\d+)\}", open(base + ".plist", encoding="utf-8").read())
        x, y = int(m.group(1)), int(m.group(2))
        sheet = Image.open(base + ".png").convert("RGBA")
        tile = draw_crate(n)
        for yy in range(-1, n + 1):  # 1 px edge repeat against filtering seams, like pack_atlases
            for xx in range(-1, n + 1):
                sheet.putpixel((x + xx, y + yy), tile.getpixel((min(max(xx, 0), n - 1), min(max(yy, 0), n - 1))))
        sheet.save(base + ".png")
        print(folder, "crate", n, "px at", x, y)


def preview():
    floor = Image.open(os.path.join(art.GAME, "Resources", "textures_hd", "tilesets", "dirt.png")).convert("RGBA")
    sheet = Image.new("RGBA", (32 * 3 * 4 + 16 * 3 * 4 + 12, 32 * 3 * 4 // 3 * 3), (60, 44, 30, 255))
    out = Image.new("RGBA", (400, 140), (70, 54, 36, 255))
    for i, n in enumerate((32, 16)):
        c = draw_crate(n).resize((n * 4, n * 4), Image.NEAREST)
        out.alpha_composite(c, (10 + i * 150, 6))
    os.makedirs(os.path.join(art.ROOT, "art_compare"), exist_ok=True)
    out.save(os.path.join(art.ROOT, "art_compare", "crate.png"))


if __name__ == "__main__":
    if "--preview" in sys.argv:
        preview()
    else:
        splice()
