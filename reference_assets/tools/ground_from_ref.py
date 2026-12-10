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
HD, SD = 128, 64
K = HD / 64.0  # pixel constants below were tuned for 64 px tiles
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


def edge_profile(border):
    """One palindromic colour line shared by all four edges of every tile: any turn or mirror of a tile still joins its neighbours exactly."""
    line = border[border.shape[0] // 2].astype(np.float32)
    line = cv2.GaussianBlur(line[None], (0, 0), 1.2 * K)[0]
    return (line + line[::-1]) * 0.5


def joined(tile, profile):
    """Pulls the tile edge exactly onto the shared profile; the correction fades out inward, so the tile keeps its own detail."""
    n = tile.shape[0]
    t = tile.astype(np.float32)
    idx = np.arange(n, dtype=np.float32)

    def fade(distance):
        x = np.clip(distance / (14.0 * K), 0, 1)
        return 1 - x * x * (3 - 2 * x)

    top = (profile - t[0])[None, :, :]       # per column
    bottom = (profile - t[n - 1])[None, :, :]
    left = (profile - t[:, 0])[:, None, :]   # per row
    right = (profile - t[:, n - 1])[:, None, :]
    def near(distance):  # inverse-distance weight: the nearest edge wins completely on the edge itself
        return 1.0 / (distance + 1e-3) ** 2

    d_top, d_bottom = idx[:, None, None], idx[::-1][:, None, None]
    d_left, d_right = idx[None, :, None], idx[::-1][None, :, None]
    w_top, w_bottom, w_left, w_right = near(d_top), near(d_bottom), near(d_left), near(d_right)
    def smooth(line):  # the part of the correction that reaches inward is only the slow colour drift, not the per-pixel detail
        flat = cv2.GaussianBlur(np.ascontiguousarray(line.reshape(-1, 1, 3) if line.shape[0] != 1 else line.reshape(1, -1, 3)), (0, 0), 6.0 * K)
        return flat.reshape(line.shape)

    def blend(full, slow, distance):  # full detail only on the last 2 px, slow drift beyond
        ring = np.clip(1 - distance / (2.0 * K), 0, 1)
        return slow + (full - slow) * ring

    top_b, bottom_b = blend(top, smooth(top), d_top), blend(bottom, smooth(bottom), d_bottom)
    left_b, right_b = blend(left, smooth(left), d_left), blend(right, smooth(right), d_right)
    total = w_top * top_b + w_bottom * bottom_b + w_left * left_b + w_right * right_b
    weight = w_top + w_bottom + w_left + w_right
    nearest = np.minimum(np.minimum(d_top, d_bottom), np.minimum(d_left, d_right))
    return np.clip(t + total / weight * fade(nearest), 0, 255)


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


# Per tileset: small_NN index -> (class, size in HD pixels), and the special places (index groups, first = the anchor).
# Classes: flat (lies on the soil: leaves, twigs), decal (a mark: no shadow), upright (stands: mushrooms, grass; only leans),
# everything else is a grounded object with ambient occlusion and any angle.
FLAT = ("leaf", "twig", "bark", "bone", "scrap", "glass")
DECAL = ("decal",)
UPRIGHT = ("shroom", "grass")
SETS = {
    "dirt": ({0: ("leaf", 13), 1: ("leaf", 13), 2: ("leaf", 12), 3: ("leaf", 12), 4: ("nut", 9), 5: ("nut", 9), 6: ("nut", 8),
              7: ("twig", 17), 8: ("twig", 17), 9: ("bark", 13), 10: ("stone", 17), 11: ("stone", 17), 12: ("stone", 16),
              13: ("shroom", 11), 14: ("shroom", 11), 15: ("shroom", 11), 16: ("grass", 13), 17: ("cone", 11), 18: ("nut", 10), 19: ("mud", 14)},
             [(11, 13, 14, 1), (10, 15, 0), (4, 5, 1, 7), (12, 16, 2), (17, 8, 9), (18, 3, 19), (19, 15, 2, 6), (11, 16, 13, 0)]),
    "field": ({0: ("grass", 13), 1: ("grass", 15), 2: ("decal", 12), 3: ("flower", 9), 4: ("flower", 9), 5: ("flower", 9), 6: ("flower", 9),
               7: ("flower", 9), 8: ("stone", 14), 9: ("stone", 16), 10: ("stone", 15), 11: ("twig", 17), 12: ("twig", 17), 13: ("leaf", 12),
               14: ("grass", 12), 15: ("mud", 13), 16: ("nut", 9), 17: ("nut", 9), 18: ("shroom", 11), 19: ("decal", 11)},
              [(9, 18, 13), (8, 0, 3), (10, 1, 6), (2, 19, 4), (17, 13, 11), (16, 0, 7), (15, 18, 12), (9, 5, 0)]),
    "desert": ({0: ("stone", 13), 1: ("stone", 15), 2: ("stone", 15), 3: ("twig", 17), 4: ("twig", 16), 5: ("bone", 15), 6: ("bone", 13),
                7: ("grass", 13), 8: ("cactus", 12), 9: ("cactus", 13), 10: ("nut", 10), 11: ("nut", 10), 12: ("mud", 15), 13: ("decal", 15),
                14: ("twig", 15), 15: ("leaf", 13), 16: ("nut", 10), 17: ("twig", 14), 18: ("twig", 17), 19: ("stone", 12)},
               [(1, 8, 7), (0, 5, 6), (11, 10, 12), (19, 4, 15), (13, 14, 3), (2, 9, 16), (18, 17, 5), (12, 7, 10)]),
    "snow": ({0: ("stone", 14), 1: ("stone", 14), 2: ("mud", 14), 3: ("nut", 12), 4: ("twig", 16), 5: ("twig", 16), 6: ("stone", 14),
              7: ("stone", 15), 8: ("leaf", 13), 9: ("grass", 13), 10: ("icicle", 12), 11: ("decal", 15), 12: ("cone", 11), 13: ("scrap", 13),
              14: ("decal", 15), 15: ("stone", 15), 16: ("bark", 14), 17: ("mud", 15), 18: ("decal", 14), 19: ("leaf", 11)},
             [(6, 9, 8), (0, 1, 11), (12, 5, 16), (13, 19, 2), (7, 17, 4), (15, 10, 3), (14, 18, 8), (0, 17, 9)]),
    "city": ({0: ("stone", 14), 1: ("stone", 15), 2: ("stone", 12), 3: ("stone", 15), 4: ("nut", 9), 5: ("nut", 9), 6: ("nut", 9),
              7: ("scrap", 14), 8: ("scrap", 16), 9: ("scrap", 16), 10: ("glass", 13), 11: ("grass", 13), 12: ("grass", 13), 13: ("decal", 15),
              14: ("stone", 12), 15: ("stone", 14), 16: ("twig", 15), 17: ("nut", 12), 18: ("scrap", 14), 19: ("mud", 14)},
             [(1, 11, 4), (0, 3, 12), (14, 15, 16), (7, 8, 5), (10, 2, 13), (9, 18, 6), (15, 11, 19), (1, 16, 17)]),
}


def shade_object(tile, sprite_rgba, x0, y0, flat):
    """Ambient occlusion: a soft shadow under and a tight dark rim around the object (grounded objects cast more)."""
    h, w = sprite_rgba.shape[:2]
    alpha = np.zeros(tile.shape[:2], np.float32)
    alpha[y0:y0 + h, x0:x0 + w] = sprite_rgba[..., 3] / 255.0
    soft = cv2.GaussianBlur(alpha, (0, 0), (1.0 if flat else 1.8) * K)
    soft = np.roll(soft, tuple(int(round(v * K)) for v in ((1, 1) if flat else (2, 1))), axis=(0, 1))
    tight = cv2.GaussianBlur(alpha, (0, 0), 0.7 * K)
    bright = float(tile.mean()) / 255.0
    gain = 1.0 if bright < 0.55 else 0.45  # on snow a full shadow reads as a black blot
    dark = np.clip(soft * (0.30 if flat else 0.5) + tight * (0.12 if flat else 0.3), 0, 0.65) * gain * (1 - alpha)
    tile[...] = (tile * (1 - dark[..., None])).astype(np.uint8)


def paste(tile, sprite, cx, cy, size, flip, angle, flat, decal=False):
    h, w = sprite.shape[:2]
    scale = size / max(w, h)
    # premultiplied alpha while resizing and turning, so see-through pixels do not drag dark colour into the rim
    pre = sprite.astype(np.float32)
    pre[..., :3] *= pre[..., 3:4] / 255.0
    sp = cv2.resize(pre, (max(1, round(w * scale)), max(1, round(h * scale))), interpolation=cv2.INTER_AREA)
    if flip:
        sp = cv2.flip(sp, 1)
    if angle:
        pad = max(sp.shape[:2])
        sp = cv2.copyMakeBorder(sp, pad // 2, pad // 2, pad // 2, pad // 2, cv2.BORDER_CONSTANT, value=(0, 0, 0, 0))
        m = cv2.getRotationMatrix2D((sp.shape[1] / 2, sp.shape[0] / 2), angle, 1.0)
        sp = cv2.warpAffine(sp, m, (sp.shape[1], sp.shape[0]), flags=cv2.INTER_LINEAR, borderValue=(0, 0, 0, 0))
        ys, xs = np.nonzero(sp[..., 3] > 8)
        sp = sp[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    sp[..., :3] = sp[..., :3] / np.maximum(sp[..., 3:4], 1.0) * 255.0
    sp = np.clip(sp, 0, 255).astype(np.uint8)
    if not flat and not decal:  # grounded: a little darker at the foot, as if lit from above
        grad = np.linspace(1.0, 0.82, sp.shape[0], dtype=np.float32)[:, None, None]
        sp = sp.copy()
        sp[..., :3] = (sp[..., :3] * grad).astype(np.uint8)
    sh, sw = sp.shape[:2]
    th, tw = tile.shape[:2]
    x0 = int(np.clip(cx - sw // 2, MARGIN, tw - sw - MARGIN))
    y0 = int(np.clip(cy - sh // 2, MARGIN, th - sh - MARGIN))
    if not decal:
        shade_object(tile, sp, x0, y0, flat)
    a = sp[..., 3:4].astype(np.float32) / 255.0
    region = tile[y0:y0 + sh, x0:x0 + sw].astype(np.float32)
    tile[y0:y0 + sh, x0:x0 + sw] = (region * (1 - a) + sp[..., :3] * a).astype(np.uint8)
    return (x0, y0, sw, sh)


def place(tile, sprites, table, index, cx, cy, rng):
    kind, size = table[index]
    size = size * float(rng.uniform(0.85, 1.15))
    angle = float(rng.integers(-18, 19)) if kind in UPRIGHT else float(rng.integers(0, 360))
    return paste(tile, sprites[index], cx, cy, int(round(size * K)), bool(rng.integers(0, 2)), angle, kind in FLAT, kind in DECAL)


MARGIN = int(6 * K)

# Patch tiles (ground_33..36): mostly the base, with a soft-edged patch of another ground in the middle (about 30 percent).
# (source image in art_ref/ground, BGR multiplier). The patch stays inside the tile, so the shared border is untouched.
PATCHES = {
    "field": [("dirt_ground", (1.1, 1.15, 1.25)), ("dirt_ground", (0.85, 0.9, 0.95)), ("city_ground", (1.35, 1.4, 1.45)), ("field_ground", (0.75, 0.85, 0.8))],
    "dirt": [("field_ground", (0.9, 1.0, 0.9)), ("field_ground", (0.75, 0.9, 0.8)), ("city_ground", (0.9, 1.1, 1.3)), ("dirt_ground", (1.3, 1.35, 1.45))],
    "desert": [("dirt_ground", (0.8, 1.0, 1.45)), ("dirt_ground", (0.7, 0.9, 1.3)), ("city_ground", (1.1, 1.4, 1.8)), ("desert_ground", (0.8, 0.85, 0.9))],
    "snow": [("dirt_ground", (0.9, 0.95, 1.0)), ("dirt_ground", (0.65, 0.7, 0.75)), ("city_ground", (1.5, 1.5, 1.45)), ("snow_ground", (1.0, 0.93, 0.85))],
    "city": [("city_ground", (1.0, 1.0, 1.0)), ("city_ground", (0.8, 0.8, 0.82)), ("city_ground", (1.15, 1.15, 1.18)), ("city_ground", (0.9, 0.9, 0.92))],
}


def patch_mask(rng):
    """A soft blob of about 30 percent of the tile, kept clear of the border."""
    yy, xx = np.mgrid[0:HD, 0:HD].astype(np.float32)
    cx, cy = float(rng.uniform(26 * K, HD - 26 * K)), float(rng.uniform(26 * K, HD - 26 * K))
    noise = cv2.resize(rng.random((5, 5)).astype(np.float32), (HD, HD), interpolation=cv2.INTER_CUBIC) - 0.5
    fine = cv2.resize(rng.random((12, 12)).astype(np.float32), (HD, HD), interpolation=cv2.INTER_CUBIC) - 0.5
    radius = (19.0 + noise * 18.0 + fine * 6.0) * K
    dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    return (np.clip((radius - dist) / (10.0 * K), 0, 1) * 0.8)[..., None]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tileset")
    ap.add_argument("--seed", type=int, default=1)
    o = ap.parse_args()
    rng = np.random.default_rng(o.seed)
    s = o.tileset

    ground = cv2.imread(os.path.join(REF, ("city_concrete" if s == "city" else s + "_ground") + ".png"), cv2.IMREAD_COLOR)  # city: light weathered concrete; its asphalt (city_ground) lies in patches
    ground = remove_leaves(ground, rng) if s == "dirt" else ground
    table, places = SETS[s]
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
    profile = edge_profile(border)
    dist = np.minimum(np.arange(HD), np.arange(HD)[::-1]).astype(np.float32)
    edge = np.minimum(dist[:, None], dist[None, :])
    keep = np.clip((edge - 1) / 9.0, 0, 1)
    keep = (keep * keep * (3 - 2 * keep))[..., None]

    info = []  # per tile: kind and object boxes, for the later placement of big objects
    scatter = list(table)
    for n in range(1, 33):
        tile = joined(random_tile(), profile).astype(np.uint8)
        boxes = []
        if n <= 16:
            kind = "clear"
        elif n <= 24:
            kind = "random"
            for k in range(int(rng.integers(1, 3))):
                cx, cy = int(rng.integers(int(14 * K), HD - int(14 * K))), int(rng.integers(int(14 * K), HD - int(14 * K)))
                boxes.append(place(tile, small, table, int(rng.choice(scatter)), cx, cy, rng) + (k,))
        else:
            kind = "place"
            group = places[n - 25]
            cx, cy = int(rng.integers(int(24 * K), HD - int(24 * K))), int(rng.integers(int(24 * K), HD - int(24 * K)))
            for k, index in enumerate(group):
                ang = float(rng.uniform(0, 2 * np.pi))
                r = 0 if k == 0 else float(rng.uniform(7 * K, 12 * K))
                boxes.append(place(tile, small, table, index, int(cx + r * np.cos(ang)), int(cy + r * np.sin(ang)), rng) + (index,))
        info.append({"frame": "ground_%d" % n, "kind": kind, "objects": [list(map(int, b)) for b in boxes]})
        cv2.imwrite(os.path.join(out_hd, "ground_%d.png" % n), tile)
        cv2.imwrite(os.path.join(out_sd, "ground_%d.png" % n), cv2.resize(tile, (SD, SD), interpolation=cv2.INTER_AREA))
    for n, (source, mult) in enumerate(PATCHES.get(s, []), start=33):
        other = cv2.imread(os.path.join(REF, source + ".png"), cv2.IMREAD_COLOR)
        other = remove_leaves(other, rng) if source == "dirt_ground" else other
        x = int(rng.integers(0, other.shape[1] - CROP))
        y = int(rng.integers(0, other.shape[0] - CROP))
        inner = cv2.resize(other[y:y + CROP, x:x + CROP], (HD, HD), interpolation=cv2.INTER_AREA).astype(np.float32)
        inner = np.clip(inner * np.array(mult, np.float32), 0, 255)
        mask = patch_mask(rng)
        tile = joined(random_tile(), profile)
        inner = inner * 0.7 + tile * 0.3  # keeps a trace of the base grain, so the patch is a variation, not a sticker
        tile = (tile * (1 - mask) + inner * mask).astype(np.uint8)
        info.append({"frame": "ground_%d" % n, "kind": "patch", "objects": [], "source": source})
        cv2.imwrite(os.path.join(out_hd, "ground_%d.png" % n), tile)
        cv2.imwrite(os.path.join(out_sd, "ground_%d.png" % n), cv2.resize(tile, (SD, SD), interpolation=cv2.INTER_AREA))
    import json
    json.dump(info, open(os.path.join(cut, "tiles.json"), "w"), indent=1)
    print("wrote ground tiles for", s)


if __name__ == "__main__":
    main()
