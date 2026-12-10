"""Forest per tileset from AI-generated references (art_ref/forest/<set>_side.png and <set>_top.png): seamless side-view ground + keyed top-down canopy.

* <set>_side.png -> forest slot of Resources/textures/merge/materials_forest_<tileset>.png
* <set>_top.png  -> Resources/textures/merge/canopy_<tileset>.png (black gaps become transparent)
Both are cropped (zoomed in) so a tree is 2-3x the height of a tank, then made seamless by a half-shift cross-fade.
Usage: py -3 tools/autumn_textures.py [--ground-zoom 2.3] [--canopy-zoom 2.5] [--key-low 70 --key-high 110]
"""
import argparse
import glob
import plistlib
import re
import os
import random

import numpy as np
from scipy import ndimage as ndi
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the game project: where the finished resources go
GAME = os.path.join(os.path.dirname(ROOT), "TanksClone")
REF = os.path.join(ROOT, "art_ref", "forest")
SOURCE = {"dirt": "dirt", "field": "field", "snow": "snow", "desert": "desert", "city": "field"}  # city reuses the green set
OUT = os.path.join(GAME, "Resources", "textures", "merge")


def make_seamless(a, band=0.22):
    """One axis at a time: cross-fade with the copy shifted by half, but only inside a border band (weight 0 on the border,
    1 from `band` inwards). A full-width fade makes the result repeat every half size, and a 2D product weight leaves a
    visible line in the middle where the shifted copy's own seam shows through."""
    for axis in (1, 0):
        n = a.shape[axis]
        t = np.clip(np.minimum(np.arange(n) + 0.5, n - np.arange(n) - 0.5) / (band * n), 0, 1)
        w = (t * t * (3 - 2 * t)).astype(np.float32)
        w = w[None, :, None] if axis == 1 else w[:, None, None]
        a = a * w + np.roll(a, n // 2, axis=axis) * (1 - w)
    return a


def crop_zoom(img, zoom, ox=0.5, oy=0.5):
    w, h = img.size
    s = int(min(w, h) / zoom)
    x, y = int((w - s) * ox), int((h - s) * oy)
    return img.crop((x, y, x + s, y + s))


SLOT = 1024
PAD = 4  # = 1/512 of the 2048 atlas, the shader inset
CELLS = 13  # forest_texture_tiles in tile_merge.json


TILESETS = ("dirt", "field", "snow", "desert", "city")


def ground_frames(tileset):
    """The plain ground frames (ground_N) of the HD tileset atlas, read from its plist."""
    sheet = Image.open(os.path.join(GAME, "Resources", "textures_hd", "tilesets", tileset + ".png")).convert("RGB")
    frames = plistlib.load(open(os.path.join(GAME, "Resources", "textures_hd", "tilesets", tileset + ".plist"), "rb"))["frames"]
    out = []
    for name, info in sorted(frames.items()):
        if "/ground_" in name or name.startswith("ground_"):
            x, y, w, h = (int(v) for v in re.findall(r"\d+", info["frame"]))
            out.append(sheet.crop((x, y, x + w, y + h)))
    return out


def ground_background(tileset, cells, size):
    """The level's own ground colours as soft patches, `cells` x `cells` and wrapping: the pebbles and grit of the tiles are
    left out, the trees on top carry the detail."""
    frames = ground_frames(tileset)
    means = np.array([np.asarray(frame, dtype=np.float32).reshape(-1, 3).mean(axis=0) for frame in frames])
    rng = random.Random(4)
    grid = np.array([[means[rng.randrange(len(means))] for _ in range(cells)] for _ in range(cells)], dtype=np.float32)
    smooth = ndi.zoom(grid, (size / cells, size / cells, 1), order=3, mode="grid-wrap")
    return Image.fromarray(np.clip(smooth, 0, 255).astype(np.uint8))


def side_key(tileset):
    """(low, span) of the black key of the side view: the winter trees are so dark that the usual key leaves only their snow."""
    return (14, 22) if SOURCE[tileset] in ("snow", "field") else (35, 45)


FOREST_GAIN = {"city": 1.0, "field": 0.72}  # brightness of the lower layer of the forest per tileset (the green side view melts into a green ground: darker, the trunks and gaps show)
SOFT_KEY = ("field", "desert")  # canopies keyed softly (the shaded sides of the crowns stay) and joined with a narrow seam band
TRAIL_WIDTH = 0.025  # half width of a trail in noise units
CLEARING_AT = 0.5  # share of the noise above which a glade opens (higher: fewer glades)
FOREST_UNDER = {"city": 0.45, "field": 0.5}
BRANCH_LIFT = {"city": 3.0, "field": 3.0}
FOREST_SHADE = {"city": 0.6, "field": 0.75}  # how dark the floor under the crowns gets (default 0.45)


def forest_slot(o, tileset):
    """Side-view trees (black keyed out) over autumn dirt, with a top-view shadow: the whole floor is dimmed under the
    trees and a soft shadow falls below every crown."""
    t = np.asarray(Image.open(os.path.join(REF, SOURCE[tileset] + "_side.png")).convert("RGB"), dtype=np.float32)
    t = make_seamless(t)
    low, span = side_key(tileset)
    ta = np.clip((t.max(axis=2) - low) / span, 0, 1)
    n = ta.shape[0]
    hrng = np.random.RandomState(11)
    field = ndi.zoom(hrng.rand(5, 5), n / 5, order=3, mode="grid-wrap")[:n, :n]
    field = (field - field.min()) / (field.max() - field.min())
    hole = np.clip((field - CLEARING_AT) / 0.06, 0, 1)  # glades: smooth patches without trees, the lawn shows through
    trail_field = ndi.zoom(np.random.RandomState(23).rand(7, 7), n / 7, order=3, mode="grid-wrap")[:n, :n]
    trail_field = (trail_field - trail_field.min()) / (trail_field.max() - trail_field.min())
    for centre in (0.38, 0.62):  # two sets of winding lines where the noise crosses a level: trails of bare ground between the trees
        hole = np.maximum(hole, 1 - np.clip((np.abs(trail_field - centre) - TRAIL_WIDTH) / 0.02, 0, 1))
    ta = ta * (1 - hole)
    trees = Image.fromarray(np.dstack([t, ta * 255]).astype(np.uint8), "RGBA").resize((SLOT, SLOT), Image.LANCZOS)
    a = np.asarray(trees)[..., 3].astype(np.float32) / 255
    shadow = np.roll(a, (SLOT // 24, SLOT // 60), axis=(0, 1))
    shadow = np.asarray(Image.fromarray((shadow * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(SLOT / 60)), dtype=np.float32) / 255
    rgb = np.asarray(trees)[..., :3].astype(np.float32)
    rgb = np.clip(rgb * FOREST_GAIN.get(tileset, 1.0), 0, 255)  # the side view is dark: on a grey ground it reads as black blots
    if tileset in BRANCH_LIFT:  # dark branches and trunks under the crowns: lifted to a light bark so they read on a dark floor
        dark = np.clip(1 - rgb.max(axis=2) / 90.0, 0, 1)[..., None]
        rgb = rgb * (1 - dark) + np.maximum(rgb * BRANCH_LIFT[tileset], np.array([118, 100, 78], dtype=np.float32)) * dark
    hole_s = np.asarray(Image.fromarray((hole * 255).astype(np.uint8)).resize((SLOT, SLOT), Image.LANCZOS), dtype=np.float32) / 255
    under = FOREST_UNDER.get(tileset, 0.4) * (1 - hole_s)  # the ground between the trees: dark earth, only outside the glades
    shade = np.maximum(shadow * FOREST_SHADE.get(tileset, 0.45), under) * (1 - a)       # transparent layer: the tileset's own ground shows through, shaded below the crowns
    total = a + shade
    color = rgb * (a / np.maximum(total, 1e-4))[..., None]
    out = np.dstack([color, total * 255])
    period = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA").resize((SLOT - 2 * PAD, SLOT - 2 * PAD), Image.LANCZOS)
    # the shader insets the slot by PAD texels, so the visible span must be exactly one period: wrap-pad the border
    return Image.fromarray(np.pad(np.asarray(period), ((PAD, PAD), (PAD, PAD), (0, 0)), mode="wrap"))


# Slot of each ground material in the atlas (the forest has the top right one).
GROUND_SLOTS = {"water": (0, 0), "dirt": (0, 1), "road": (1, 1)}


FINE_ROADS = ("field", "city")  # detail that is already small enough in the source picture
DARK_ROADS = ("city",)  # asphalt needs no toning down


WATER_LOOK = {"city": ((0.95, 1.05, 1.0), 0.8), "dirt": ((1.0, 1.5, 1.8), 1.8)}  # colour gain, ripple contrast: grey water would read as asphalt


MUD_LOOK = {"dirt": (0.72, 1.4)}  # (gain, detail contrast): the mud must read darker and wetter than the dry soil around it


def ground_art(tileset, kind):
    """art_ref/ground/<tileset>_<kind>.png made to repeat and toned for the game, as a wrap-padded slot; None without art."""
    path = os.path.join(ROOT, "art_ref", "ground", "%s_%s.png" % (tileset, kind))
    if not os.path.exists(path):
        return None
    a = np.asarray(Image.open(path).convert("RGB"), dtype=np.float32)
    if kind == "water":  # generated water fades from deep to shallow: keep only the detail over one even colour
        base = np.median(a[:a.shape[0] // 6].reshape(-1, 3), axis=0) * 0.9  # the deep end, at the top
        light, detail = WATER_LOOK.get(tileset, (1.0, 1.0))
        a = np.clip(base * light + (a - ndi.gaussian_filter(a, (45, 45, 0), mode="reflect")) * detail, 0, 255)
    elif kind == "road":  # much brighter than the ground
        if tileset not in FINE_ROADS:  # its stones would be as large as a tank
            a = np.tile(a[::2, ::2], (2, 2, 1))
        if tileset not in DARK_ROADS:
            a = a * 0.78
    else:
        a = (a * 0.8 + a.mean(axis=2, keepdims=True) * 0.2) * 0.92
        if tileset in MUD_LOOK:
            gain, detail = MUD_LOOK[tileset]
            a = np.clip(ndi.gaussian_filter(a, (45, 45, 0), mode="reflect") * gain + (a - ndi.gaussian_filter(a, (45, 45, 0), mode="reflect")) * detail, 0, 255)
        if tileset == "snow":  # its white patches repeat too visibly: pull the highlights towards the mud
            lum = a.mean(axis=2, keepdims=True)
            a = a * np.minimum(1.0, (np.median(lum) + np.maximum(lum - np.median(lum), 0) * 0.45) / np.maximum(lum, 1))
    if not (tileset == "city" and kind in ("water", "road")):  # the procedural ones (gen_city_ref.py) already wrap: a half-shifted cross-fade would ghost them
        a = make_seamless(a, 0.1)
    a = np.clip(a, 0, 255).astype(np.uint8)
    period = np.asarray(Image.fromarray(a).resize((SLOT - 2 * PAD, SLOT - 2 * PAD), Image.LANCZOS))
    return Image.fromarray(np.pad(period, ((PAD, PAD), (PAD, PAD), (0, 0)), mode="wrap")).convert("RGBA")


def bake_atlas(o, tileset):
    """2048 atlas (water | forest / dirt | road): the other slots are the old 256 px ones enlarged."""
    old = Image.open(os.path.join(OUT, "materials_oak.png")).convert("RGB")
    atlas = Image.new("RGBA", (SLOT * 2, SLOT * 2), (0, 0, 0, 255))
    for (sx, sy) in [(0, 0), (1, 1), (0, 1)]:
        atlas.paste(old.crop((sx * 256, sy * 256, sx * 256 + 256, sy * 256 + 256)).resize((SLOT, SLOT), Image.LANCZOS).convert("RGBA"), (sx * SLOT, sy * SLOT))
    atlas.paste(Image.new("RGBA", (SLOT, SLOT), (0, 0, 0, 0)), (SLOT, 0))
    atlas.alpha_composite(forest_slot(o, tileset), (SLOT, 0))
    for kind, (sx, sy) in GROUND_SLOTS.items():
        art = ground_art(tileset, kind)
        if art:
            atlas.paste(art, (sx * SLOT, sy * SLOT))
    return atlas


CLUMP_SCALE = 0.8
CLUMP_COUNT = 6
CLUMP_SIZE = 300


def find_clumps(alpha):
    """Windows whose border is nearly empty (the black gaps between groups) and whose inside is full of foliage, best first,
    not overlapping: a clump cut out of them has no hard crop line."""
    size, band, step = CLUMP_SIZE, 14, 20
    height, width = alpha.shape
    integral = np.pad(alpha, ((1, 0), (1, 0))).cumsum(0).cumsum(1)

    def box(x0, y0, x1, y1):
        return integral[y1, x1] - integral[y0, x1] - integral[y1, x0] + integral[y0, x0]

    scored = []
    for y in range(0, height - size, step):
        for x in range(0, width - size, step):
            inner = box(x, y, x + size, y + size)
            border = inner - box(x + band, y + band, x + size - band, y + size - band)
            scored.append((inner - 6.0 * border, x, y))
    chosen = []
    for _, x, y in sorted(scored, reverse=True):
        if all(abs(x - cx) >= size * 0.6 or abs(y - cy) >= size * 0.6 for cx, cy in chosen):
            chosen.append((x, y))
        if len(chosen) == CLUMP_COUNT:
            break
    return [(x, y, x + size, y + size) for x, y in chosen]


def tree_sprites(tileset):
    """Separate tree clumps (cut along the black gaps of the side view, black keyed out) with a soft shadow below, for the
    sprite layer above the tanks. Every set keeps the layout of the first one, so the same rectangles work."""
    side = np.asarray(Image.open(os.path.join(REF, SOURCE[tileset] + "_side.png")).convert("RGB"), dtype=np.float32)
    low, span = side_key(tileset)
    alpha = np.clip((side.max(axis=2) - low) / span, 0, 1)
    rgba = Image.fromarray(np.dstack([side, alpha * 255]).astype(np.uint8), "RGBA")
    folder = os.path.join(OUT, "trees")
    os.makedirs(folder, exist_ok=True)
    for old in glob.glob(os.path.join(folder, tileset + "_*.png")):
        os.remove(old)
    for index, rect in enumerate(find_clumps(alpha)):
        clump = rgba.crop(rect)
        arr = np.asarray(clump).copy()
        # fade the window borders so no straight crop line is left where a tree was cut
        fade = 26
        edge = lambda n: np.clip(np.minimum(np.arange(n), n - 1 - np.arange(n)) / fade, 0, 1)
        arr[..., 3] = (arr[..., 3] * edge(arr.shape[0])[:, None] * edge(arr.shape[1])[None, :]).astype(np.uint8)
        # keep only the biggest connected piece: the rest are cut-off bits of the neighbouring trees
        solid = arr[..., 3] > 40
        # erode so thin necks to the neighbouring trees break, keep the biggest core, then grow it back inside the mask
        for erosion in (6, 4, 2, 1):
            core = ndi.binary_erosion(solid, iterations=erosion)
            labels, count = ndi.label(core)
            if count:
                break
        if count == 0:
            continue
        sizes = ndi.sum(core, labels, range(1, count + 1))
        keep = ndi.binary_dilation(labels == (int(np.argmax(sizes)) + 1), iterations=erosion + 4) & ndi.binary_dilation(solid, iterations=2)
        keep = ndi.binary_dilation(keep, iterations=1)
        arr[..., 3] = (arr[..., 3] * keep).astype(np.uint8)
        ys, xs = np.nonzero(arr[..., 3] > 8)
        arr = arr[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        clump = Image.fromarray(arr, "RGBA")
        clump = clump.resize((max(1, int(clump.width * CLUMP_SCALE)), max(1, int(clump.height * CLUMP_SCALE))), Image.LANCZOS)
        # the game scales a sprite by its width: a narrow cut gets empty sides instead of being blown up
        full = int(CLUMP_SIZE * CLUMP_SCALE)
        if clump.width < full:
            wide = Image.new("RGBA", (full, clump.height), (0, 0, 0, 0))
            wide.paste(clump, ((full - clump.width) // 2, 0))
            clump = wide
        w, h = clump.size
        pad = int(h * 0.19)  # the shadow below; ForestSpriteLayer anchors the base this far up
        out = Image.new("RGBA", (w, h + pad), (0, 0, 0, 0))
        shadow = Image.new("L", out.size, 0)
        # the blurred shadow must die out inside the image: a clipped one leaves a straight line on the ground
        ImageDraw.Draw(shadow).ellipse([w * 0.18, h - pad * 0.9, w * 0.82, h + pad * 0.1], fill=125)
        shadow = shadow.filter(ImageFilter.GaussianBlur(pad * 0.3))
        dark = Image.new("RGBA", out.size, (10, 6, 4, 255))
        dark.putalpha(shadow)
        out.alpha_composite(dark)
        out.alpha_composite(clump, (0, 0))
        out.save(os.path.join(folder, "%s_%d.png" % (tileset, index)))

def pixelate(path, boxes):
    """The pixel art style: the used area `box` brought down to `pixels` across (32 per tile), few colours, hard edges."""
    image = Image.open(path).convert("RGBA")
    for box, pixels in boxes:
        part = image.crop(box)
        small = np.asarray(part.resize((pixels, pixels), Image.BOX)).copy()
        small[..., :3] = np.asarray(Image.fromarray(small[..., :3]).quantize(24, dither=Image.Dither.NONE).convert("RGB"))
        small[..., 3] = np.where(small[..., 3] > 110, 255, 0)
        image.paste(Image.fromarray(small, "RGBA").resize(part.size, Image.NEAREST), box[:2])
        pad = box[0] % SLOT  # the wrap border follows the new edge pixels
        inner = np.asarray(image.crop(box))
        image.paste(Image.fromarray(np.pad(inner, ((pad, pad), (pad, pad), (0, 0)), mode="wrap")), (box[0] - pad, box[1] - pad))
    image.save(path.replace(".png", "_px.png"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ground-zoom", type=float, default=2.3)
    ap.add_argument("--canopy-zoom", type=float, default=1.875)
    ap.add_argument("--key-low", type=float, default=70)
    ap.add_argument("--key-high", type=float, default=110)
    o = ap.parse_args()

    for tileset in TILESETS:
        bake_atlas(o, tileset).save(os.path.join(OUT, "materials_forest_%s.png" % tileset))

    for tileset in TILESETS:
        top = np.asarray(Image.open(os.path.join(REF, SOURCE[tileset] + "_top.png")).convert("RGB"), dtype=np.float32)
        if tileset == "snow":  # the generated top view was greener and darker than the side view: pull its colour towards it
            side = np.asarray(Image.open(os.path.join(REF, "snow_side.png")).convert("RGB"), dtype=np.float32)
            gain = (side[side.max(axis=2) > 70].mean(axis=0) / top[top.max(axis=2) > 70].mean(axis=0)) ** 0.7
            top = np.clip(top * gain, 0, 255)
        winter = tileset == "snow"  # dark needles: the usual key would leave only the snow, and its crowns read small
        low, high = (26, 58) if (winter or SOURCE[tileset] in SOFT_KEY) else (o.key_low, o.key_high)  # the green crowns have dark shaded sides: the usual key ate them and left airy blotches
        c = crop_zoom(Image.fromarray(top.astype(np.uint8)), o.canopy_zoom * (1.35 if winter else 1.0), 0.3, 0.3)
        c = make_seamless(np.asarray(c, dtype=np.float32), 0.09 if SOURCE[tileset] in SOFT_KEY else 0.22)  # a cropped part never wraps: a narrow band hides the seam with little ghosting
        # the shader insets the canopy by 1 texel (1/512): the visible 510 texels must be exactly one period, plus a wrap border
        c = np.asarray(Image.fromarray(np.clip(c, 0, 255).astype(np.uint8)).resize((510, 510), Image.LANCZOS), dtype=np.float32)
        c = np.pad(c, ((1, 1), (1, 1), (0, 0)), mode="wrap")
        alpha = np.clip((c.max(axis=2) - low) / (high - low), 0, 1)
        Image.fromarray(np.dstack([c, alpha * 255]).astype(np.uint8), "RGBA").save(os.path.join(OUT, "canopy_%s.png" % tileset))
        tree_sprites(tileset)
        boxes = [((SLOT + PAD, PAD, 2 * SLOT - PAD, SLOT - PAD), 13 * 32)]
        boxes += [((sx * SLOT + PAD, sy * SLOT + PAD, (sx + 1) * SLOT - PAD, (sy + 1) * SLOT - PAD), 4 * 32)
                  for kind, (sx, sy) in GROUND_SLOTS.items() if ground_art(tileset, kind)]
        pixelate(os.path.join(OUT, "materials_forest_%s.png" % tileset), boxes)
        pixelate(os.path.join(OUT, "canopy_%s.png" % tileset), [((1, 1, 511, 511), 4 * 32)])
        print("%s canopy opaque %.0f%%" % (tileset, alpha.mean() * 100))


main()
