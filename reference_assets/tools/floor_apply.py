"""Splices ONLY the floor_* frames (road, mud, forest, water) into the committed tileset atlases, colour and normal map.

Everything else in the atlases (reworked ground, walls, sprites) stays byte for byte; frame rectangles come from the
existing .plist files, so no plist changes. The look comes from TANKS_FLOOR_STYLE (see floor_art.py).
Each floor frame is also saved to its source picture in art/ or art_hd/, so a later pack_atlases.py run keeps it.
Usage: py -3 tools/floor_apply.py
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402,F401
from PIL import Image  # noqa: E402
import floor_art  # noqa: E402
import gen_placeholder_art as art  # noqa: E402
import gen_normal_maps as normals  # noqa: E402

FRAME = re.compile(r"<key>(\w+/floor_(\w+)_(\d))</key>\s*<dict>\s*<key>frame</key><string>\{\{(\d+),(\d+)\},\{(\d+),(\d+)\}\}</string>")
PAD = 2
# The city floors are made by the full art pipeline (gen_placeholder_art.py / hd_art.py, then pack_atlases.py), not here.
SKIP_TILESETS = {"city"}


def to_image(canvas):
    img = Image.new("RGBA", (canvas.width, canvas.height))
    img.putdata(canvas.pixels)
    return img


def paste_wrapped(sheet, tile, left, top):
    for y in range(-PAD, tile.height + PAD):
        for x in range(-PAD, tile.width + PAD):
            sheet.putpixel((left + x, top + y), tile.getpixel((x % tile.width, y % tile.height)))


def main():
    for folder, hd in (("textures", False), ("textures_hd", True)):
        for name, style in art.TILESETS.items():
            if name in SKIP_TILESETS:
                continue
            base = os.path.join(art.GAME, "Resources", folder, "tilesets", name)
            sources = os.path.join(art.ROOT, "art_hd" if hd else "art", "tilesets")
            plist = open(base + ".plist", encoding="utf-8").read()
            color, normal = Image.open(base + ".png").convert("RGBA"), Image.open(base + "_n.png").convert("RGBA")
            count = 0
            for frame, kind, variant, x, y, w, h in FRAME.findall(plist):
                x, y, w = int(x), int(y), int(w)
                tile = to_image(floor_art.draw_floor(kind, int(variant), w, style.ground, style.seed, art.Canvas, art.rgb, art.shade))
                paste_wrapped(color, tile, x, y)
                tile.save(os.path.join(sources, frame + ".png"))
                paste_wrapped(normal, normals.tile_normal_map(tile), x, y)
                count += 1
            color.save(base + ".png")
            normal.save(base + "_n.png")
            print("%s/%s: %d floor frames (style %s)" % (folder, name, count, floor_art.current_style()))


if __name__ == "__main__":
    main()
