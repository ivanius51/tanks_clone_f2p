import json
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

import shadow_project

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


def fix_pink_rim(sprite):
    """Edge pixels with the pink matte of the cut sheet take the colour of the nearest non-pink solid pixels; sprites that are pink inside (flowers) are left alone."""
    b, g, r = (sprite[..., i].astype(np.int16) for i in range(3))
    pink = (r - g > 12) & (b - g > 4) & (b > r * 0.55)
    alpha = sprite[..., 3]
    solid = cv2.erode((alpha > 200).astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)
    edge = (alpha > 0) & ~cv2.erode((alpha > 200).astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool)
    if solid.sum() == 0 or pink[solid].mean() > 0.12:
        return sprite
    bad = edge & pink
    if not bad.any():
        return sprite
    good = (solid & ~pink).astype(np.float32)
    rgb = sprite[..., :3].astype(np.float32)
    num = cv2.GaussianBlur(rgb * good[..., None], (0, 0), 3.0)
    den = cv2.GaussianBlur(good, (0, 0), 3.0)[..., None]
    fill = num / np.maximum(den, 1e-3)
    out = sprite.copy()
    out[..., :3][bad] = np.clip(fill[bad], 0, 255).astype(np.uint8)
    return out


def fade_snow_base(sprite, reach=0.28, lower=0.5, floor=185):
    """The white snow patches that stick out at the foot of a snow rock or grass clump read as pasted cut-outs: the near-white, low-saturation pixels of the lower part, away from the middle, fade out (a soft mask, like desoil)."""
    ys, xs = np.where(sprite[..., 3] > 24)
    if not len(ys):
        return sprite
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    h, w = y1 - y0 + 1, x1 - x0 + 1
    yy, xx = np.mgrid[0:sprite.shape[0], 0:sprite.shape[1]]
    low = np.clip((yy - (y0 + h * lower)) / (h * 0.2), 0, 1)
    side = np.clip((np.abs(xx - (x0 + x1) / 2.0) - w * reach) / (w * 0.1), 0, 1)
    rgb = sprite[..., :3].astype(np.float32)
    white = np.clip((rgb.min(axis=2) - floor) / 30.0, 0, 1) * np.clip((55 - (rgb.max(axis=2) - rgb.min(axis=2))) / 20.0, 0, 1)
    gone = cv2.GaussianBlur(low * side * white, (0, 0), 1.5)
    out = sprite.copy()
    out[..., 3] = (sprite[..., 3].astype(np.float32) * (1.0 - gone)).astype(np.uint8)
    return out


def shadow_of(sprite):
    """A soft black silhouette of a big sprite on the same canvas: twigs and gaps closed, then blurred, so a squashed or sheared copy has no hairline streaks."""
    pad = int(sprite.shape[1] * 0.12)  # room around the shape: the blur must not be cut off by the canvas edge (the run time pins the frame by this margin)
    sprite = np.pad(sprite, ((pad, pad), (pad, pad), (0, 0)))
    alpha = sprite[..., 3]
    w = sprite.shape[1] - 2 * pad
    k = max(3, int(w * 0.07)) | 1
    closed = cv2.morphologyEx(alpha, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (k, k)))
    soft = cv2.GaussianBlur(closed, (0, 0), max(1.0, w * 0.025))
    out = np.zeros(sprite.shape[:2] + (4,), np.uint8)
    out[..., 3] = soft
    return out


def contact_of(sprite):
    """The contact shadow, already squashed to a fifth of the height with area filtering: squashing it at run time would alias into hairlines."""
    soft = shadow_of(sprite)
    h = max(3, int(sprite.shape[0] * 0.22))
    out = cv2.resize(soft, (sprite.shape[1], h), interpolation=cv2.INTER_AREA)
    out[..., 3] = cv2.GaussianBlur(out[..., 3], (0, 0), max(0.8, sprite.shape[1] * 0.012))
    return out


def drop_specks(sprite):
    """Removes loose specks: small alpha islands (under 4% of the main body) left over from the cut-out."""
    count, labels, stats, _ = cv2.connectedComponentsWithStats((sprite[..., 3] > 24).astype(np.uint8), connectivity=8)
    if count <= 2:
        return sprite
    biggest = stats[1:, cv2.CC_STAT_AREA].max()
    for index in range(1, count):
        if stats[index, cv2.CC_STAT_AREA] < max(12, biggest * 0.04):
            sprite[..., 3][labels == index] = 0
    return sprite


SHADOW_META = {}
META_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "decor_shadow_meta.json")  # read by decor_config.py into background.json


def save(sprite, name, folder_hd, folder_sd, long_side, soil=False, shadow=False, projection=None):
    if sprite.shape[2] == 4:
        sprite = fix_pink_rim(sprite)
        sprite = clean_edge(sprite)
        sprite = drop_specks(sprite)
        sprite = desoil_grass(sprite) if soil else desoil(sprite)
        ys, xs = np.where(sprite[..., 3] > 24)  # empty margins out: the foot of the sprite is its bottom edge, whatever shadow or anchor is put on it
        if len(ys):
            sprite = sprite[max(0, ys.min() - 1):ys.max() + 2, max(0, xs.min() - 1):xs.max() + 2]
    os.makedirs(folder_hd, exist_ok=True)
    os.makedirs(folder_sd, exist_ok=True)
    hd = fit(sprite, long_side)
    cv2.imwrite(os.path.join(folder_hd, name + ".png"), hd)
    cv2.imwrite(os.path.join(folder_sd, name + ".png"), fit(sprite, long_side // 2))
    if shadow:
        if projection:
            # the 2.5D projected shadow (shadow_project.py), params from decor_shadow_params.json by frame key
            key, profile = projection
            params = dict(shadow_project.load_params().get(key, {}))
            params.setdefault("profile", profile)
            small = fit(sprite, long_side // 2)
            kind = params.get("kind", profile)
            if kind == "stone":
                # the stone darkens away from the light: baked into the sprite itself
                hd = shadow_project.self_shade(hd)
                small = shadow_project.self_shade(small)
                cv2.imwrite(os.path.join(folder_hd, name + ".png"), hd)
                cv2.imwrite(os.path.join(folder_sd, name + ".png"), small)
            cv2.imwrite(os.path.join(folder_hd, name + "_ss.png"), shadow_project.soft_silhouette(hd))
            cv2.imwrite(os.path.join(folder_sd, name + "_ss.png"), shadow_project.soft_silhouette(small))
            SHADOW_META[key] = shadow_project.shadow_meta(hd, kind)
            cv2.imwrite(os.path.join(folder_hd, name + "_pj.png"), shadow_project.bake_flip(hd, kind))
            cv2.imwrite(os.path.join(folder_sd, name + "_pj.png"), shadow_project.bake_flip(small, kind))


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
                if tileset == "snow" and kind == "big" and index in (0, 7, 10) and sprite.shape[2] == 4:
                    sprite = fade_snow_base(sprite, 0.16, 0.45, 150) if index == 0 else (fade_snow_base(sprite, 0.2, 0.5, 135) if index == 7 else fade_snow_base(sprite, 0.1, 0.4, 150))
                if kind == "big" and index == 7 and sprite.shape[2] == 4:
                    # tall grass clumps carry a pink seed halo: the magenta tips go, the green and straw blades stay
                    b, g, r = (sprite[..., c].astype(np.int16) for c in range(3))
                    sprite[..., 3][(r - g > 10) & (b - g > -12)] = 0
                if (tileset, kind, index) in COMMON:
                    name = "c_%s_%s%02d" % (tileset, kind, index)
                    save(sprite, name, os.path.join(ROOT, "art_hd", "decor_common"), os.path.join(ROOT, "art", "decor_common"), side, shadow=(kind == "big"), projection=(name, shadow_project.kind_by_frame(name, index, tileset)))
                    names["common"].append(name)
                else:
                    name = "decor_%s%02d" % (kind, index)
                    soil_kind = CLASSES[tileset][0].get(index, ("",))[0] if kind == "small" else ""
                    save(sprite, name, os.path.join(ROOT, "art_hd", "tilesets", tileset), os.path.join(ROOT, "art", "tilesets", tileset), side, soil_kind == "grass", shadow=(kind == "big"), projection=("%s/%s" % (tileset, name), shadow_project.kind_by_frame("%s/%s" % (tileset, name), index, tileset)))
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
    with open(META_FILE, "w", encoding="utf-8", newline="\n") as out:
        json.dump(SHADOW_META, out, indent="\t", sort_keys=True)
        out.write("\n")
