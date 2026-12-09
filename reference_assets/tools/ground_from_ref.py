"""Build ground_1..16 of a tileset from the painted references in art_ref/ground, and cut the junk sheets into sprites.

Inputs (art_ref/ground): <set>_ground.png (plain seamless base), <set>_junk_small.png and <set>_junk_big.png
(objects on flat magenta). Outputs:
* art_ref/ground/cut/<set>/small_NN.png, big_NN.png    keyed sprites (RGBA), for the later object layer
* art_hd/tilesets/<set>/ground_1..16.png (64 px) and art/tilesets/<set>/ground_1..16.png (32 px)
  Pack afterwards: art.ps1 -Action Pack and -Action PackHd.

Every ground tile is seamless (cross-blended with itself shifted by half a tile) and carries a few small objects
placed fully inside it, so neighbouring tiles never cut an object.

Usage: py -3 ground_from_ref.py dirt [--seed 1]
"""
import argparse
import os

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "..", "art_ref", "ground")
HD, SD = 64, 32
CROP = 192  # source pixels per HD tile (1024 px reference -> about 5 x 5 tiles of detail)


def remove_leaves(img, rng):
    """Replace orange leaves of the base with texture copied from elsewhere in the same image."""
    hsv = cv2.cvtColor(img, cv2.COLOR_BGR2HSV)
    mask = ((hsv[..., 0] >= 2) & (hsv[..., 0] <= 24) & (hsv[..., 1] > 95) & (hsv[..., 2] > 105)).astype(np.uint8) * 255
    mask = cv2.dilate(mask, np.ones((3, 3), np.uint8), iterations=1)
    mask = cv2.dilate(mask, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (9, 9)))
    donor = np.roll(img, (int(rng.integers(200, 800)), int(rng.integers(200, 800))), axis=(0, 1))
    soft = cv2.GaussianBlur(mask, (0, 0), 2.0).astype(np.float32)[..., None] / 255.0
    return (img * (1 - soft) + donor * soft).astype(np.uint8)


def seamless(tile):
    size = tile.shape[0]
    ramp = np.sin(np.pi * (np.arange(size) + 0.5) / size) ** 2
    weight = (ramp[:, None] * ramp[None, :])[..., None]
    shifted = np.roll(tile, (size // 2, size // 2), axis=(0, 1))
    return (tile * weight + shifted * (1 - weight)).astype(np.float32)


def key_sheet(img):
    """Magenta -> alpha. Returns BGRA."""
    f = img.astype(np.float32)
    dist = np.sqrt((f[..., 0] - 255) ** 2 + f[..., 1] ** 2 + (f[..., 2] - 255) ** 2)  # BGR: magenta = (255, 0, 255)
    alpha = np.clip((dist - 70) / 70, 0, 1)
    alpha = cv2.erode(alpha, np.ones((3, 3), np.uint8))
    out = np.dstack([img, (alpha * 255).astype(np.uint8)])
    # despill: pull magenta out of the semi-transparent rim
    spill = np.clip(np.minimum(f[..., 0], f[..., 2]) - f[..., 1], 0, 255) * (alpha < 1)
    out[..., 0] = np.clip(out[..., 0] - spill * 0.8, 0, 255)
    out[..., 2] = np.clip(out[..., 2] - spill * 0.8, 0, 255)
    rim = (np.minimum(out[..., 0], out[..., 2]).astype(np.float32) > out[..., 1].astype(np.float32) + 25)
    out[..., 0] = np.where(rim, out[..., 1], out[..., 0])
    out[..., 2] = np.where(rim, out[..., 1], out[..., 2])
    return out


def cut_sprites(sheet_path, prefix, out_dir, min_area):
    img = cv2.imread(sheet_path, cv2.IMREAD_COLOR)
    keyed = key_sheet(img)
    solid = (keyed[..., 3] > 40).astype(np.uint8)
    solid = cv2.dilate(solid, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (15, 15)))  # merge parts of one object
    count, labels, stats, _ = cv2.connectedComponentsWithStats(solid)
    boxes = [tuple(stats[i][:4]) for i in range(1, count) if stats[i][4] >= min_area]
    boxes.sort(key=lambda b: (round((b[1] + b[3] / 2) / 120), b[0]))  # row-major reading order
    sprites = []
    os.makedirs(out_dir, exist_ok=True)
    for n, (x, y, w, h) in enumerate(boxes):
        pad = 3
        crop = keyed[max(0, y - pad):y + h + pad, max(0, x - pad):x + w + pad].copy()
        comp = (labels[max(0, y - pad):y + h + pad, max(0, x - pad):x + w + pad] > 0)
        crop[..., 3] = np.where(comp, crop[..., 3], 0)
        cv2.imwrite(os.path.join(out_dir, "%s_%02d.png" % (prefix, n)), crop)
        sprites.append(crop)
    print("%s: %d sprites" % (prefix, len(sprites)))
    return sprites


# Dirt sprite classes (indices of small_NN): size in HD pixels, grounded (stands on the soil, gets AO) or flat (lies on it),
# upright (never rotated more than a lean: mushrooms, grass) or free (any angle).
DIRT = {
    0: ("leaf", 13), 1: ("leaf", 13), 2: ("leaf", 12), 3: ("leaf", 12),
    4: ("nut", 9), 5: ("nut", 9), 6: ("nut", 8),
    7: ("twig", 17), 8: ("twig", 17), 9: ("bark", 13),
    10: ("stone", 17), 11: ("stone", 17), 12: ("stone", 16),
    13: ("shroom", 11), 14: ("shroom", 11), 15: ("shroom", 11),
    16: ("grass", 13), 17: ("cone", 11), 18: ("nut", 10), 19: ("mud", 14),
}
FLAT = ("leaf", "twig", "bark")
UPRIGHT = ("shroom", "grass")
# Special places: sprite groups drawn in order (first = the anchor), placed close together.
DIRT_PLACES = [
    (11, 13, 14, 1),    # mushrooms by a flat stone, a leaf on top
    (10, 15, 0),        # stone, small mushrooms, maple leaf
    (4, 5, 1, 7),       # acorn and cap under an oak leaf, a twig
    (12, 16, 2),        # pebbles with a grass tuft and a birch leaf
    (17, 8, 9),         # pine cone with a branch and bark
    (18, 3, 19),        # chestnut, dry leaf, mud
    (19, 15, 2, 6),     # mud with mushrooms, a leaf and a hazelnut
    (11, 16, 13, 0),    # stone, grass tuft, mushroom, leaf
]


def shade_object(tile, sprite_rgba, x0, y0, flat):
    """Ambient occlusion: a soft shadow under and a tight dark rim around the object (grounded objects cast more)."""
    h, w = sprite_rgba.shape[:2]
    alpha = np.zeros(tile.shape[:2], np.float32)
    alpha[y0:y0 + h, x0:x0 + w] = sprite_rgba[..., 3] / 255.0
    soft = cv2.GaussianBlur(alpha, (0, 0), 1.0 if flat else 1.8)
    soft = np.roll(soft, (1, 1) if flat else (2, 1), axis=(0, 1))
    tight = cv2.GaussianBlur(alpha, (0, 0), 0.7)
    dark = np.clip(soft * (0.30 if flat else 0.5) + tight * (0.12 if flat else 0.3), 0, 0.65) * (1 - alpha)
    tile[...] = (tile * (1 - dark[..., None])).astype(np.uint8)


def paste(tile, sprite, cx, cy, size, flip, angle, flat):
    h, w = sprite.shape[:2]
    scale = size / max(w, h)
    sp = cv2.resize(sprite, (max(1, round(w * scale)), max(1, round(h * scale))), interpolation=cv2.INTER_AREA)
    if flip:
        sp = cv2.flip(sp, 1)
    if angle:
        pad = max(sp.shape[:2])
        sp = cv2.copyMakeBorder(sp, pad // 2, pad // 2, pad // 2, pad // 2, cv2.BORDER_CONSTANT, value=(0, 0, 0, 0))
        m = cv2.getRotationMatrix2D((sp.shape[1] / 2, sp.shape[0] / 2), angle, 1.0)
        sp = cv2.warpAffine(sp, m, (sp.shape[1], sp.shape[0]), flags=cv2.INTER_LINEAR, borderValue=(0, 0, 0, 0))
        ys, xs = np.nonzero(sp[..., 3] > 8)
        sp = sp[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    if not flat:  # grounded: a little darker at the foot, as if lit from above
        grad = np.linspace(1.0, 0.82, sp.shape[0], dtype=np.float32)[:, None, None]
        sp = sp.copy()
        sp[..., :3] = (sp[..., :3] * grad).astype(np.uint8)
    sh, sw = sp.shape[:2]
    th, tw = tile.shape[:2]
    x0 = int(np.clip(cx - sw // 2, MARGIN, tw - sw - MARGIN))
    y0 = int(np.clip(cy - sh // 2, MARGIN, th - sh - MARGIN))
    shade_object(tile, sp, x0, y0, flat)
    a = sp[..., 3:4].astype(np.float32) / 255.0
    region = tile[y0:y0 + sh, x0:x0 + sw].astype(np.float32)
    tile[y0:y0 + sh, x0:x0 + sw] = (region * (1 - a) + sp[..., :3] * a).astype(np.uint8)
    return (x0, y0, sw, sh)


def place(tile, sprites, index, cx, cy, rng):
    kind, size = DIRT[index]
    size = size * float(rng.uniform(0.85, 1.15))
    angle = float(rng.integers(-18, 19)) if kind in UPRIGHT else float(rng.integers(0, 360))
    return paste(tile, sprites[index], cx, cy, int(round(size)), bool(rng.integers(0, 2)), angle, kind in FLAT)


MARGIN = 6


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tileset")
    ap.add_argument("--seed", type=int, default=1)
    o = ap.parse_args()
    rng = np.random.default_rng(o.seed)
    s = o.tileset

    ground = cv2.imread(os.path.join(REF, s + "_ground.png"), cv2.IMREAD_COLOR)
    ground = remove_leaves(ground, rng) if s == "dirt" else ground
    cv2.imwrite(os.path.join(REF, s + "_ground_clean.png"), ground)

    cut = os.path.join(REF, "cut", s)
    small = cut_sprites(os.path.join(REF, s + "_junk_small.png"), "small", cut, 800)
    cut_sprites(os.path.join(REF, s + "_junk_big.png"), "big", cut, 5000)

    out_hd = os.path.join(HERE, "..", "art_hd", "tilesets", s)
    out_sd = os.path.join(HERE, "..", "art", "tilesets", s)

    def random_tile():
        x = int(rng.integers(0, ground.shape[1] - CROP))
        y = int(rng.integers(0, ground.shape[0] - CROP))
        return cv2.resize(ground[y:y + CROP, x:x + CROP], (HD, HD), interpolation=cv2.INTER_AREA)

    # All tiles share the border of one seamless tile, so any two neighbours join without a visible seam.
    border = seamless(random_tile())
    dist = np.minimum(np.arange(HD), np.arange(HD)[::-1]).astype(np.float32)
    edge = np.minimum(dist[:, None], dist[None, :])
    keep = np.clip((edge - 1) / 9.0, 0, 1)
    keep = (keep * keep * (3 - 2 * keep))[..., None]

    info = []  # per tile: kind and object boxes, for the later placement of big objects
    scatter = [i for i in DIRT if i != 12]
    for n in range(1, 33):
        tile = np.clip(random_tile() * keep + border * (1 - keep), 0, 255).astype(np.uint8)
        boxes = []
        if n <= 16:
            kind = "clear"
        elif n <= 24:
            kind = "random"
            for k in range(int(rng.integers(1, 3))):
                cx, cy = int(rng.integers(14, HD - 14)), int(rng.integers(14, HD - 14))
                boxes.append(place(tile, small, int(rng.choice(scatter)), cx, cy, rng) + (k,))
        else:
            kind = "place"
            group = DIRT_PLACES[n - 25]
            cx, cy = int(rng.integers(24, HD - 24)), int(rng.integers(24, HD - 24))
            for k, index in enumerate(group):
                ang = float(rng.uniform(0, 2 * np.pi))
                r = 0 if k == 0 else float(rng.uniform(7, 12))
                boxes.append(place(tile, small, index, int(cx + r * np.cos(ang)), int(cy + r * np.sin(ang)), rng) + (index,))
        info.append({"frame": "ground_%d" % n, "kind": kind, "objects": [list(map(int, b)) for b in boxes]})
        cv2.imwrite(os.path.join(out_hd, "ground_%d.png" % n), tile)
        cv2.imwrite(os.path.join(out_sd, "ground_%d.png" % n), cv2.resize(tile, (SD, SD), interpolation=cv2.INTER_AREA))
    import json
    json.dump(info, open(os.path.join(cut, "tiles.json"), "w"), indent=1)
    print("wrote ground_1..32 for", s)


if __name__ == "__main__":
    main()
