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
    mask = ((hsv[..., 0] >= 3) & (hsv[..., 0] <= 22) & (hsv[..., 1] > 110) & (hsv[..., 2] > 110)).astype(np.uint8) * 255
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


def paste(tile, sprite, cx, cy, size, flip, angle):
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
    sh, sw = sp.shape[:2]
    th, tw = tile.shape[:2]
    x0 = int(np.clip(cx - sw // 2, 6, tw - sw - 6))
    y0 = int(np.clip(cy - sh // 2, 6, th - sh - 6))
    a = sp[..., 3:4].astype(np.float32) / 255.0
    region = tile[y0:y0 + sh, x0:x0 + sw].astype(np.float32)
    tile[y0:y0 + sh, x0:x0 + sw] = (region * (1 - a) + sp[..., :3] * a).astype(np.uint8)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("tileset")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--plain", type=int, default=5, help="tiles without objects")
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
    for n in range(1, 17):
        tile = np.clip(random_tile() * keep + border * (1 - keep), 0, 255).astype(np.uint8)
        tile = cv2.cvtColor(tile, cv2.COLOR_BGR2BGRA)[..., :3].copy()
        if n > o.plain and small:
            for _ in range(int(rng.integers(1, 4))):
                sprite = small[int(rng.integers(0, len(small)))]
                paste(tile, sprite, int(rng.integers(8, HD - 8)), int(rng.integers(8, HD - 8)),
                      int(rng.integers(9, 17)), bool(rng.integers(0, 2)), float(rng.integers(0, 360)))
        cv2.imwrite(os.path.join(out_hd, "ground_%d.png" % n), tile)
        cv2.imwrite(os.path.join(out_sd, "ground_%d.png" % n), cv2.resize(tile, (SD, SD), interpolation=cv2.INTER_AREA))
    print("wrote ground_1..16 for", s)


if __name__ == "__main__":
    main()
