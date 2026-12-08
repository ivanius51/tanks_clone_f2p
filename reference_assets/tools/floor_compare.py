"""Contact sheet to compare the floor looks A/B/C/D side by side (seams visible: every tile is shown 2x2).

Usage: py -3 tools/floor_compare.py [tileset] [--hd]   -> art_compare/floors_<tileset>.png
Rows = styles a..d, columns = road, mud, forest, water (variant 1 | variant 2), each 2x2 tiled and enlarged 3x.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pngio  # noqa: E402
import floor_art  # noqa: E402
import gen_placeholder_art as art  # noqa: E402


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    name = args[0] if args else "dirt"
    size = 64 if "--hd" in sys.argv else 32
    style = art.TILESETS[name]
    zoom, pad = (3 if size == 32 else 2), 6
    cell = size * 2 * zoom
    cols = [(k, v) for k in floor_art.FLOOR_KINDS for v in (1, 2)]
    sheet = pngio.Image(pad + len(cols) * (cell + pad), pad + 4 * (cell + pad), (24, 24, 28, 255))
    old = os.environ.get("TANKS_FLOOR_STYLE")
    for row, letter in enumerate("abcd"):
        os.environ["TANKS_FLOOR_STYLE"] = letter
        for col, (kind, variant) in enumerate(cols):
            tile = floor_art.draw_floor(kind, variant, size, style.ground, style.seed, art.Canvas, art.rgb, art.shade)
            quad = pngio.Image(size * 2, size * 2)
            for qy in range(2):
                for qx in range(2):
                    quad.copy_into(tile, qx * size, qy * size)
            sheet.copy_into(quad.scaled(cell, cell), pad + col * (cell + pad), pad + row * (cell + pad))
    if old is None:
        os.environ.pop("TANKS_FLOOR_STYLE", None)
    else:
        os.environ["TANKS_FLOOR_STYLE"] = old
    out = os.path.join(art.ROOT, "art_compare")
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "floors_%s.png" % name)
    pngio.save(sheet, path)
    print("written", path)


if __name__ == "__main__":
    main()
