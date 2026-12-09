"""Builds the decor sprites (small and big ground objects) from the cut sheets of art_ref/ground/cut/<set>/.

* art_hd/decor_common/c_<set>_<kind><NN>.png   neutral objects shared by every tileset (bricks, planks, rebar, stones, logs, ...),
                                               tinted per tileset in the game; packed as the atlas decor_common
* art_hd/tilesets/<set>/decor_<kind><NN>.png   what belongs to one season only (leaves, flowers, cacti, ice, ...)
  and the same at half size in art/.
Pack afterwards: art.ps1 -Action Pack and -Action PackHd (the frames appear in decor_common and in the tileset atlases).

Cut first with ground_from_ref.py. Usage: py -3 decor_atlas.py
"""
import os

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
CUT = os.path.join(ROOT, "art_ref", "ground", "cut")
SETS = ("dirt", "field", "desert", "snow", "city")
SMALL_LONG_SIDE = 48  # HD pixels of the longest side; SD is half
BIG_LONG_SIDE = 160

# Neutral objects: (set the sprite is taken from, kind, index in the cut sheet). Everything else stays with its own tileset.
COMMON = {
    ("dirt", "small", i) for i in (7, 8, 9, 10, 11, 12, 19)
} | {
    ("city", "small", i) for i in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 16, 17, 18, 19)
} | {
    ("dirt", "big", i) for i in (0, 2, 3, 9, 10, 11)
} | {
    ("city", "big", i) for i in (0, 1, 2, 3, 6, 7, 9, 10, 11)
}
# Cut pictures of stones that sit in a snow drift or sand mound are not neutral, and city sprites 11 and 12 are weeds.


def fit(sprite, long_side):
    """Resizes with premultiplied alpha, so see-through edge pixels do not darken the rim."""
    h, w = sprite.shape[:2]
    scale = long_side / max(w, h)
    pre = sprite.astype(np.float32)
    pre[..., :3] *= pre[..., 3:4] / 255.0
    out = cv2.resize(pre, (max(1, round(w * scale)), max(1, round(h * scale))), interpolation=cv2.INTER_AREA)
    out[..., :3] = out[..., :3] / np.maximum(out[..., 3:4], 1.0) * 255.0
    return np.clip(out, 0, 255).astype(np.uint8)


def save(sprite, name, folder_hd, folder_sd, long_side):
    os.makedirs(folder_hd, exist_ok=True)
    os.makedirs(folder_sd, exist_ok=True)
    hd = fit(sprite, long_side)
    cv2.imwrite(os.path.join(folder_hd, name + ".png"), hd)
    cv2.imwrite(os.path.join(folder_sd, name + ".png"), fit(sprite, long_side // 2))


def main():
    for folder in ("art_hd/decor_common", "art/decor_common"):
        full = os.path.join(ROOT, folder)
        if os.path.isdir(full):
            for old in os.listdir(full):
                os.remove(os.path.join(full, old))
    for tileset in SETS:
        for old_root in ("art_hd", "art"):
            folder = os.path.join(ROOT, old_root, "tilesets", tileset)
            for old in os.listdir(folder):
                if old.startswith("decor_"):
                    os.remove(os.path.join(folder, old))
    names = {"common": [], "sets": {}}
    for tileset in SETS:
        names["sets"][tileset] = []
        for kind, side in (("small", SMALL_LONG_SIDE), ("big", BIG_LONG_SIDE)):
            index = 0
            while True:
                path = os.path.join(CUT, tileset, "%s_%02d.png" % (kind, index))
                if not os.path.exists(path):
                    break
                sprite = cv2.imread(path, cv2.IMREAD_UNCHANGED)
                if (tileset, kind, index) in COMMON:
                    name = "c_%s_%s%02d" % (tileset, kind, index)
                    save(sprite, name, os.path.join(ROOT, "art_hd", "decor_common"), os.path.join(ROOT, "art", "decor_common"), side)
                    names["common"].append(name)
                else:
                    name = "decor_%s%02d" % (kind, index)
                    save(sprite, name, os.path.join(ROOT, "art_hd", "tilesets", tileset), os.path.join(ROOT, "art", "tilesets", tileset), side)
                    names["sets"][tileset].append(name)
                index += 1
    print("common:", len(names["common"]))
    for tileset in SETS:
        print(tileset, len(names["sets"][tileset]))


if __name__ == "__main__":
    main()
