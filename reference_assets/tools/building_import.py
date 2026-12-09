"""Turns a generated building picture (white or magenta background, footprint inset) into a game layer.

py -3 reference_assets/tools/building_import.py <layer> <input> <style> <size> [dest dir]
layer: sheet (2x2 sheet: roof, walls / interior, front, all four at once), interior (kept whole), walls (white or magenta become transparent; the dark middle stays so the shadow is solid), roof (white transparent, cropped to the
roof body), front (white transparent, cropped). Output: art_hd/buildings/<style>_<size>_<layer>.png and the same in
TanksClone/Resources/textures/buildings/. Footprint is scaled to the whole canvas so all layers line up.
"""
import os
import shutil
import sys

from PIL import Image, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT_SRC = os.path.join(ROOT, "reference_assets", "art_hd", "buildings")
OUT_RES = os.path.join(ROOT, "TanksClone", "Resources", "textures", "buildings")


def key_white(img, limit=238):
    img = img.convert("RGBA")
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            magenta = r > 150 and b > 150 and g < 110 and (r + b) / 2 - g > 110
            if magenta or (r > limit and g > limit and b > limit):
                px[x, y] = (r, g, b, 0)
    # Eat the pink antialiased rim the keying leaves.
    img.putalpha(img.getchannel("A").filter(ImageFilter.MinFilter(5)))
    return img


def clear_middle(img):
    """The dark flat fill inside the wall ring becomes transparent (flood from the centre)."""
    px = img.load()
    w, h = img.size
    start = (w // 2, h // 2)
    stack = [start]
    seen = set()
    while stack:
        x, y = stack.pop()
        if (x, y) in seen or not (0 <= x < w and 0 <= y < h):
            continue
        seen.add((x, y))
        r, g, b, a = px[x, y]
        if a == 0 or (r < 70 and g < 70 and b < 70):
            px[x, y] = (r, g, b, 0)
            stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    return img


def body_rows(img):
    """Rows whose opaque width is at least 90% of the widest row: the roof body without dormers and canopy."""
    px = img.load()
    widths = [sum(1 for x in range(img.width) if px[x, y][3] > 0) for y in range(img.height)]
    top = max(widths) * 0.9
    rows = [y for y, w in enumerate(widths) if w >= top]
    return rows[0], rows[-1] + 1


def layer_image(layer, img, size, crop_interior=False):
    side = 256 * size
    img = img.convert("RGBA")
    if layer == "interior" and not crop_interior:
        return img.resize((side, side), Image.LANCZOS)
    img = key_white(img)
    # The dark middle of the wall ring stays opaque: the game draws only the ring cells, and the ground shadow is cut from
    # this picture's silhouette, which must be a solid square (the roof covers the whole footprint).
    left, _, right, _ = img.getchannel("A").getbbox()
    if layer == "roof":
        top, bottom = body_rows(img)
        img = img.crop((left, top, right, bottom))
    else:
        img = img.crop(img.getchannel("A").getbbox())
    out = img.resize((side, side // 2 if layer == "front" else side), Image.LANCZOS)
    if layer == "interior":
        out.putalpha(255)
    return out


def save(out, style, size, layer, dest=None):
    name = "%s_%d_%s.png" % (style, size, layer)
    if dest:
        os.makedirs(dest, exist_ok=True)
        out.save(os.path.join(dest, name))
        return
    os.makedirs(OUT_SRC, exist_ok=True)
    os.makedirs(OUT_RES, exist_ok=True)
    out.save(os.path.join(OUT_SRC, name))
    shutil.copyfile(os.path.join(OUT_SRC, name), os.path.join(OUT_RES, name))
    print(name, out.size)


def main(layer, path, style, size, dest=None):
    size = int(size)
    img = Image.open(path)
    if layer == "sheet":
        # 2x2 sheet: roof | walls over interior | front, cells of equal size.
        w, h = img.size
        cells = {"roof": (0, 0), "walls": (1, 0), "interior": (0, 1), "front": (1, 1)}
        for name, (cx, cy) in cells.items():
            cell = img.crop((cx * w // 2, cy * h // 2, (cx + 1) * w // 2, (cy + 1) * h // 2))
            save(layer_image(name, cell, size, crop_interior=True), style, size, name, dest)
        return
    save(layer_image(layer, img, size), style, size, layer, dest)


if __name__ == "__main__":
    main(*sys.argv[1:6])
