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

from ground_from_ref import SETS as CLASSES  # noqa: E402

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


def desoil(sprite):
    """Grass tufts were painted standing in a patch of brown earth; in the game that patch reads as a flower pot, so it fades out.
    Only sprites that are mostly green: a mushroom or an acorn keeps its brown."""
    rgb = sprite[..., :3].astype(np.float32)
    alpha = sprite[..., 3].astype(np.float32)
    b, g, r = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    seen = alpha > 40
    if seen.sum() == 0 or (g[seen] > r[seen] + 6).mean() < 0.45:
        return sprite
    ys = np.nonzero(seen.any(axis=1))[0]
    top, bottom = ys[0], ys[-1]
    band = np.clip((np.arange(sprite.shape[0]) - (top + (bottom - top) * 0.55)) / max(1.0, (bottom - top) * 0.2), 0, 1)[:, None]
    soil = np.clip((r - g + 4) / 24.0, 0, 1) * band
    out = sprite.copy()
    out[..., 3] = np.clip(alpha * (1.0 - soil), 0, 255).astype(np.uint8)
    return out


def desoil_grass(sprite):
    """A grass tuft of any colour (dry, reddish, pale) was painted in a patch of dark brown earth: fade the dark brown part at the foot out."""
    rgb = sprite[..., :3].astype(np.float32)
    alpha = sprite[..., 3].astype(np.float32)
    b, g, r = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    seen = alpha > 40
    if seen.sum() == 0:
        return sprite
    ys = np.nonzero(seen.any(axis=1))[0]
    top, bottom = ys[0], ys[-1]
    band = np.clip((np.arange(sprite.shape[0]) - (top + (bottom - top) * 0.35)) / max(1.0, (bottom - top) * 0.25), 0, 1)[:, None]
    value = rgb.max(axis=2)
    brown = np.clip((r - b - 6) / 20.0, 0, 1)       # earth is warm: red above blue
    dark = np.clip((150.0 - value) / 45.0, 0, 1)    # and darker than any blade
    warm = np.clip((r - g + 8) / 16.0, 0, 1)         # and not green: a dark blade has more green than red
    soil = brown * warm * dark * band
    soil = cv2.GaussianBlur(soil, (0, 0), 1.2)
    out = sprite.copy()
    out[..., 3] = np.clip(alpha * (1.0 - soil), 0, 255).astype(np.uint8)
    return out


def clean_edge(sprite):
    """The painted sheet had a magenta matte: its pink bleeds into the rim. The rim colour is replaced by the colour of the solid pixels next to it,
    and the outermost pixel row is dropped."""
    rgb = sprite[..., :3].astype(np.float32)
    alpha = sprite[..., 3]
    solid = (alpha >= 235).astype(np.uint8)
    solid = cv2.erode(solid, np.ones((3, 3), np.uint8)).astype(np.float32)
    num = cv2.GaussianBlur(rgb * solid[..., None], (0, 0), 2.5)
    den = cv2.GaussianBlur(solid, (0, 0), 2.5)[..., None]
    fill = num / np.maximum(den, 1e-3)
    rim = (alpha < 250)[..., None] & (den > 0.02)
    out = sprite.copy()
    out[..., :3] = np.where(rim, fill, rgb).clip(0, 255).astype(np.uint8)
    out[..., 3] = np.minimum(alpha, cv2.erode(alpha, np.ones((3, 3), np.uint8)))
    return out


def save(sprite, name, folder_hd, folder_sd, long_side, soil=False):
    if sprite.shape[2] == 4:
        sprite = clean_edge(sprite)
        sprite = desoil_grass(sprite) if soil else desoil(sprite)
        ys, xs = np.where(sprite[..., 3] > 24)  # empty margins out: the foot of the sprite is its bottom edge, whatever shadow or anchor is put on it
        if len(ys):
            sprite = sprite[max(0, ys.min() - 1):ys.max() + 2, max(0, xs.min() - 1):xs.max() + 2]
    os.makedirs(folder_hd, exist_ok=True)
    os.makedirs(folder_sd, exist_ok=True)
    hd = fit(sprite, long_side)
    cv2.imwrite(os.path.join(folder_hd, name + ".png"), hd)
    cv2.imwrite(os.path.join(folder_sd, name + ".png"), fit(sprite, long_side // 2))


def patch_sprites(tileset):
    """Big soft decals of another ground (bare soil, drier or darker turf) cut from the painted ground pictures, so they stay sharp when laid over the floor."""
    import ground_from_ref as g
    rng = np.random.default_rng(7 + sum(map(ord, tileset)))
    result = []
    for source, mult in g.PATCHES[tileset][:3]:
        image = cv2.imread(os.path.join(g.REF, source + ".png"), cv2.IMREAD_COLOR)
        if source == "dirt_ground":
            image = g.remove_leaves(image, rng)
        x, y = int(rng.integers(0, image.shape[1] - 320)), int(rng.integers(0, image.shape[0] - 320))
        inner = cv2.resize(image[y:y + 320, x:x + 320], (192, 192), interpolation=cv2.INTER_AREA).astype(np.float32)
        inner = np.clip(inner * np.array(mult, np.float32), 0, 255)
        yy, xx = np.mgrid[0:192, 0:192].astype(np.float32)
        noise = cv2.resize(rng.random((6, 6)).astype(np.float32), (192, 192), interpolation=cv2.INTER_CUBIC) - 0.5
        fine = cv2.resize(rng.random((16, 16)).astype(np.float32), (192, 192), interpolation=cv2.INTER_CUBIC) - 0.5
        radius = 62.0 + noise * 44.0 + fine * 14.0
        alpha = np.clip((radius - np.sqrt((xx - 96) ** 2 + (yy - 96) ** 2)) / 26.0, 0, 1) ** 1.3
        result.append(np.dstack([inner, alpha * 235.0]).astype(np.uint8))
    return result


PREP_COLORS = {  # (lush turf under grass and flowers, bare trampled soil under big objects): BGR
    "field": ((26, 66, 38), (56, 84, 110)), "dirt": ((28, 50, 60), (40, 62, 84)), "desert": ((78, 118, 150), (96, 140, 176)),
    "snow": ((200, 182, 165), (170, 160, 150)), "city": ((40, 72, 52), (88, 100, 110)),
}


def prep_sprites(tileset):
    """Soft blobs that change the ground a little under decor: darker turf under grass and flowers, bare soil under bushes and rocks."""
    rng = np.random.default_rng(31 + sum(map(ord, tileset)))
    result = {}
    for name, color, peak, radius in (("decor_lush", PREP_COLORS[tileset][0], 120.0, 46.0), ("decor_bare", PREP_COLORS[tileset][1], 150.0, 50.0)):
        size = 128
        yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
        noise = cv2.resize(rng.random((5, 5)).astype(np.float32), (size, size), interpolation=cv2.INTER_CUBIC) - 0.5
        fine = cv2.resize(rng.random((14, 14)).astype(np.float32), (size, size), interpolation=cv2.INTER_CUBIC) - 0.5
        reach = radius + noise * 26.0 + fine * 8.0
        alpha = np.clip((reach - np.sqrt((xx - 64) ** 2 + (yy - 64) ** 2)) / 30.0, 0, 1) ** 1.5 * peak
        grain = 1.0 + fine * 0.5
        rgb = np.clip(np.array(color, np.float32)[None, None, :] * grain[..., None], 0, 255)
        result[name] = np.dstack([rgb, alpha]).astype(np.uint8)
    return result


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
                if kind == "big" and index == 7 and sprite.shape[2] == 4:
                    # tall grass clumps carry a pink seed halo: the magenta tips go, the green and straw blades stay
                    b, g, r = (sprite[..., c].astype(np.int16) for c in range(3))
                    sprite[..., 3][(r - g > 10) & (b - g > -12)] = 0
                if (tileset, kind, index) in COMMON:
                    name = "c_%s_%s%02d" % (tileset, kind, index)
                    save(sprite, name, os.path.join(ROOT, "art_hd", "decor_common"), os.path.join(ROOT, "art", "decor_common"), side)
                    names["common"].append(name)
                else:
                    name = "decor_%s%02d" % (kind, index)
                    soil_kind = CLASSES[tileset][0].get(index, ("",))[0] if kind == "small" else ""
                    save(sprite, name, os.path.join(ROOT, "art_hd", "tilesets", tileset), os.path.join(ROOT, "art", "tilesets", tileset), side, soil_kind == "grass")
                    names["sets"][tileset].append(name)
                index += 1
    for tileset in SETS:
        for index, sprite in enumerate(patch_sprites(tileset)):
            hd = os.path.join(ROOT, "art_hd", "tilesets", tileset)
            sd = os.path.join(ROOT, "art", "tilesets", tileset)
            cv2.imwrite(os.path.join(hd, "decor_patch%02d.png" % index), sprite)
            cv2.imwrite(os.path.join(sd, "decor_patch%02d.png" % index), cv2.resize(sprite, (96, 96), interpolation=cv2.INTER_AREA))
    for tileset in SETS:
        for name, sprite in prep_sprites(tileset).items():
            hd = os.path.join(ROOT, "art_hd", "tilesets", tileset)
            sd = os.path.join(ROOT, "art", "tilesets", tileset)
            cv2.imwrite(os.path.join(hd, name + ".png"), sprite)
            cv2.imwrite(os.path.join(sd, name + ".png"), cv2.resize(sprite, (64, 64), interpolation=cv2.INTER_AREA))
    print("common:", len(names["common"]))
    for tileset in SETS:
        print(tileset, len(names["sets"][tileset]))


if __name__ == "__main__":
    main()
