"""Projected ground shadows for the big decor sprites: a 2.5D height field of the sprite is projected along a light ray onto the ground
plane, the way the wall renderer (wall_ref_art.py) sees its blocks: camera tilted 39 degrees, the base row of the sprite is the ground.

bake(rgba, params) -> RGBA picture (black, alpha = shadow) of PAD_* larger than the sprite, base row at PAD_BOTTOM above the bottom edge.
Every pixel of the sprite has a height h above the ground (a dome from the distance to the silhouette edge, or a profile of a kind).
A pixel stands on the ground at footprint (x, row + h*cos tilt); its shadow lands at footprint + h / tan(elevation) along the light azimuth,
the ground depth axis shown with sin tilt. Pixels on the silhouette edge have h = 0: they shadow exactly their own footprint, so no gap.
The ambient occlusion is the blurred footprint of everything low enough, darkest at the ground contact."""
import json
import math
import os

import cv2
import numpy as np

PAD_X = 0.35      # extra width on both sides, share of the sprite width
PAD_TOP = 0.10    # extra height above, share of the sprite height
PAD_BOTTOM = 0.25  # extra height below (the base row sits here), share of the sprite height

DEFAULTS = {
    "profile": "dome",      # dome | cylinder | low | tuft
    "height": 2.0,          # peak height, share of the half thickness of the object (a hemisphere = 1)
    "azimuth": -68.7,       # ground azimuth of the shadow, degrees = the default SceneLight (111.3 toward the light); on screen, after the tilt squash, it points -58 like the wall shadows
    "elevation": 66.0,      # degrees above the ground
    "tilt": 39.0,           # camera tilt of the game
    "blur": 0.012,          # share of the sprite width
    "cast": 0.55,           # cast shadow opacity
    "ao": 0.45,             # contact occlusion strength
    "ao_radius": 0.03,      # share of the sprite width
    "ao_height": 0.18,      # pixels lower than this share of the peak height are occluded
    "sink": 0.0,            # share of the sprite height the object sinks into the ground
    "close": 0.0,           # fills gaps between twigs before projecting (share of the sprite width): an airy bush then casts one blob below it
}

PARAMS_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "decor_shadow_params.json")


def load_params():
    return json.load(open(PARAMS_FILE, encoding="utf-8")) if os.path.exists(PARAMS_FILE) else {}


# the profile of each kind of object, by its number in the sheets (see decor_config.NAME_BY_FRAME)
PROFILE_BY_INDEX = {9: "billboard", 10: "low", 11: "low", 7: "tuft"}


def profile_for(index, tileset=None):
    profile = PROFILE_BY_INDEX.get(index, "dome")
    if tileset == "snow" and index in (5, 6):
        profile = "billboard"  # the fir
    if tileset == "city" and index in (6, 7):
        profile = "cylinder"
    return profile


def column_base(mask):
    """For every pixel, the row of the lowest opaque pixel in its column."""
    rows = np.arange(mask.shape[0], dtype=np.float32)[:, None]
    lowest = np.where(mask > 0, rows, -1).max(axis=0)
    return np.broadcast_to(lowest[None, :], mask.shape).astype(np.float32)


def column_height(mask):
    return np.where(mask > 0, np.maximum(column_base(mask) - np.arange(mask.shape[0], dtype=np.float32)[:, None], 0), 0.0).astype(np.float32)


def height_map(alpha, params):
    """Height above the ground of every pixel, in pixels."""
    mask = (alpha > 96).astype(np.uint8)
    width = mask.shape[1]
    dist = cv2.distanceTransform(mask, cv2.DIST_L2, 5)
    peak = max(dist.max(), 1.0)
    kind = params["profile"]
    scale = params["height"] * (width if kind == "box" else peak)  # a share of the object's own half thickness, so a thin log stays low

    if kind == "cylinder":
        ridge = cv2.dilate(dist, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(width * 0.2) | 1, int(width * 0.2) | 1)))
        unit = np.clip(dist / np.maximum(ridge, 1.0), 0, 1)
        return scale * np.sqrt(1.0 - (1.0 - unit) ** 2) * (ridge / peak)
    unit = np.clip(dist / peak, 0, 1)
    if kind == "billboard":
        # height of a pixel = how far it is above the lowest opaque pixel of its own column (opaque pixels only, not the bounding box)
        return column_height(mask) * params["height"] * 0.4
    if kind == "box":
        return np.where(mask > 0, scale, 0.0).astype(np.float32)
    if kind == "low":
        # a pile of twigs is thin everywhere: its height comes from how dense it is (blurred coverage), highest in the core bundle
        density = cv2.GaussianBlur(mask.astype(np.float32), (0, 0), max(2.0, width * 0.06))
        return scale * 0.5 * np.clip(density / max(density.max(), 1e-3), 0, 1) ** 1.5 * (mask > 0)
    if kind == "tuft":
        return scale * unit ** 0.6
    return scale * np.sqrt(1.0 - (1.0 - unit) ** 2)


def bake(rgba, overrides=None):
    params = dict(DEFAULTS)
    params.update(overrides or {})
    h, w = rgba.shape[:2]
    alpha = rgba[..., 3]
    if params["close"] > 0:
        size = int(w * params["close"]) | 1
        alpha = cv2.morphologyEx(alpha, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (size, size)))
    out_w = int(round(w * (1 + 2 * PAD_X)))
    out_h = int(round(h * (1 + PAD_TOP + PAD_BOTTOM)))
    offset_x = (out_w - w) // 2
    offset_y = int(round(h * PAD_TOP))
    height = height_map(alpha, params)
    tilt = math.radians(params["tilt"])
    azimuth = math.radians(params["azimuth"])
    reach = 1.0 / math.tan(math.radians(max(params["elevation"], 5.0)))
    ys, xs = np.nonzero(alpha > 96)
    hs = height[ys, xs]
    sink = params["sink"] * h
    foot_x = xs + 0.0
    foot_y = ys + hs * math.cos(tilt) + sink
    foot_y = np.minimum(foot_y, column_base((alpha > 96).astype(np.uint8))[ys, xs] + 2 + sink)  # a footprint never lies below the lowest opaque pixel of its column
    if params["profile"] == "billboard":
        foot_y = column_base((alpha > 96).astype(np.uint8))[ys, xs] + sink  # every column stands on its own lowest opaque pixel
    shadow_x = foot_x + hs * reach * math.cos(azimuth)
    shadow_y = foot_y - hs * reach * math.sin(azimuth) * math.sin(tilt)
    cast = np.zeros((out_h, out_w), np.float32)
    ix = np.rint(shadow_x).astype(int) + offset_x
    iy = np.rint(shadow_y).astype(int) + offset_y
    keep = (ix >= 1) & (ix < out_w - 1) & (iy >= 1) & (iy < out_h - 1)
    # each pixel splats a small cross so neighbours that moved apart still overlap: no pinholes
    for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
        np.maximum.at(cast, (iy[keep] + dy, ix[keep] + dx), 1.0)
    cast = cv2.morphologyEx(cast, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))
    # the ground right under the object: footprints of the low pixels, blurred
    low = hs <= (params["ao_height"] if params["profile"] != "low" else 1.0) * max(height.max(), 1.0)
    contact = np.zeros_like(cast)
    fx = np.rint(foot_x[low]).astype(int) + offset_x
    fy = np.rint(foot_y[low]).astype(int) + offset_y
    ok = (fx >= 0) & (fx < out_w) & (fy >= 0) & (fy < out_h)
    contact[fy[ok], fx[ok]] = 1.0
    contact = cv2.dilate(contact, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (3, 3)))
    if params["profile"] == "low":
        # an airy pile: a wide soft bed over the whole hull of its low pixels, so the gaps between twigs lie on darkened ground
        size = int(w * 0.14) | 1
        contact = cv2.morphologyEx(contact, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (size, size)))
    radius = max(1.0, params["ao_radius"] * w)
    contact = np.clip(cv2.GaussianBlur(contact, (0, 0), radius) * 2.2, 0, 1)
    sigma = max(0.8, params["blur"] * w)
    cast = cv2.GaussianBlur(cast, (0, 0), sigma)
    shadow = 1.0 - (1.0 - np.clip(cast * params["cast"], 0, 1)) * (1.0 - np.clip(contact * params["ao"], 0, 1))
    result = np.full((out_h, out_w, 4), 255, np.uint8)  # white: the game tints it with the shadow colour
    result[..., 3] = np.clip(shadow * 255.0, 0, 255).astype(np.uint8)
    return result


# ---- flipped-silhouette shadows (the approved prototype): the picture itself is thrown on the ground, no height field ----
# Kinds: "stand" (bush, grass, fern: silhouette flipped down from its ground line and sheared along the light),
# "tuft" (thin grass: same, ground line kept at its foot), "stone" (contact rim under the lower half + the far half of the
# silhouette smeared along the light, self-shaded sprite), "lying" (log, twig pile: its own silhouette smeared a little along the light).
SHADOW_DIR = 58.0    # screen direction of the baked shadow, degrees below the right (matches the default light the game turns from)
SHADOW_LEN = 1.0
SHADOW_OPACITY = 0.6
NEW_PAD_X = 0.6
NEW_PAD_TOP = 0.3
NEW_PAD_BOTTOM = 0.7


def kind_for(index, tileset=None):
    if tileset == "snow" and index in (5, 6):
        return "stand"  # the fir
    if index in (0, 1, 2, 3, 11):
        return "stone"
    if index in (9, 10):
        return "lying"
    if index == 7:
        return "tuft"
    return "stand"


def _unit():
    return math.cos(math.radians(SHADOW_DIR)), math.sin(math.radians(SHADOW_DIR))


def _ao(shape, px, foot, ow):
    oval = np.zeros(shape, np.float32)
    cv2.ellipse(oval, (int(px), int(foot - ow * 0.04)), (int(ow * 0.42), max(1, int(ow * 0.11))), 0, 0, 360, 1, -1)
    oval = cv2.GaussianBlur(oval, (0, 0), max(0.5, ow * 0.025)) * 0.85
    core = np.zeros(shape, np.float32)
    cv2.ellipse(core, (int(px), int(foot - ow * 0.04)), (int(ow * 0.25), max(1, int(ow * 0.06))), 0, 0, 360, 1, -1)
    return np.maximum(oval, cv2.GaussianBlur(core, (0, 0), max(0.5, ow * 0.012)) * 0.97)  # almost black in the middle


def _stand(a, lift):
    ux, uy = _unit()
    h, w = a.shape
    kx, ky = 0.806 * ux * SHADOW_LEN, 0.806 * uy * SHADOW_LEN
    ky += 0.22 * (1 - abs(uy)) * SHADOW_LEN
    mask = a > 30
    cols = np.nonzero(mask.sum(0) > 3)[0]
    bot = np.array([np.nonzero(mask[:, c])[0].max() for c in cols], np.float32)
    step = max(1, len(cols) // 8)
    cs, bs = cols[::step].astype(np.float32), bot[::step]
    sl, c0 = np.polyfit(cs, bs, 1)
    for _ in range(3):  # pull the ground line down onto the contour
        keep = bs >= c0 + sl * cs - h * 0.04
        if keep.sum() >= 2:
            sl, c0 = np.polyfit(cs[keep], bs[keep], 1)
    ys, xs = np.nonzero(mask)
    weight = a[ys, xs].astype(np.float64)
    px = float((xs * weight).sum() / weight.sum())
    cy = float((ys * weight).sum() / weight.sum())
    sl = float(np.clip(sl, -0.8, 0.8))
    c0 = float(c0)
    py = c0 + sl * px
    near = np.abs(cols - px) < (np.ptp(xs) + 1) * 0.2
    foot = float(np.median(bot[near])) if near.any() else py
    rise = (py - cy) * lift  # ground line moved up toward the weight centre
    c0 -= rise
    tall, wide = mask.any(1).sum(), mask.any(0).sum()
    k = 0.45 if wide > 1.25 * tall else 1.0
    kx, ky = kx * k, ky * k
    unit = a.astype(np.float32) / 255.0
    m = np.float32([[1 + kx * sl, -kx, kx * c0], [(1 + ky) * sl, -ky, (1 + ky) * c0]])
    s = cv2.warpAffine(unit, m, (w, h))
    below = np.arange(h)[:, None] >= c0 + sl * np.arange(w)[None, :]
    s = np.maximum(s, np.where(below, unit, 0))  # what is below the ground line already lies on the ground
    s = cv2.GaussianBlur(s, (0, 0), max(0.5, wide * 0.0065)) * SHADOW_OPACITY
    return np.maximum(s, _ao(a.shape, px, foot, float(wide)))


def _smear(mask, dx, dy, steps=10):
    out = np.zeros_like(mask)
    for t in np.linspace(0.0, 1.0, steps):
        out = np.maximum(out, cv2.warpAffine(mask, np.float32([[1, 0, dx * t], [0, 1, dy * t]]), mask.shape[::-1]))
    return out


def _lying(a, thick):
    ux, uy = _unit()
    unit = a.astype(np.float32) / 255.0
    mask = unit > 0.1
    ys, xs = np.nonzero(mask)
    hh, ww = np.ptp(ys) + 1, np.ptp(xs) + 1
    # thickness from the silhouette itself (twice the deepest inside distance), not the bounding box: a diagonal beam has a tall box but is thin
    depth = 2.0 * float(cv2.distanceTransform(mask.astype(np.uint8), cv2.DIST_L2, 5).max())
    d = max(2.0, thick * 2.0 * depth if thick > 0.05 else 0.05 * max(hh, ww))
    s = _smear(unit, d * 1.27 * ux * SHADOW_LEN, d * 1.27 * uy * SHADOW_LEN)
    return np.maximum(cv2.GaussianBlur(s, (0, 0), 0.8 + d * 0.25) * 0.65, cv2.GaussianBlur(unit, (0, 0), d * 0.5) * 0.55)


def _stone(a):
    ux, uy = _unit()
    unit = a.astype(np.float32) / 255.0
    mask = unit > 0.1
    ys, xs = np.nonzero(mask)
    cx, cy = xs.mean(), ys.mean()
    hh, ww = np.ptp(ys) + 1, np.ptp(xs) + 1
    d = max(2.0, 0.05 * max(hh, ww))
    yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    rel = (np.degrees(np.arctan2(xx - cx, cy - yy)) - np.degrees(np.arctan2(ux, -uy)) + 360) % 360  # 0 = along the shadow
    tall = float(np.clip(0.6 + 0.9 * (hh / ww - 0.5), 0.6, 1.6))  # a standing stone throws a longer shadow than a flat one
    lower = unit * ((rel <= 90) | (rel >= 270))
    ring = cv2.GaussianBlur(cv2.warpAffine(lower, np.float32([[1, 0, d * 0.85 * ux], [0, 1, d * 0.85 * uy]]), lower.shape[::-1]), (0, 0), d * 0.35) * 0.75
    half = unit * ((rel >= 285) | (rel <= 135))  # the far half of the silhouette (60..270 degrees for the default light)
    reach = d * 2.7 * SHADOW_LEN * tall
    cast = cv2.GaussianBlur(_smear(half, reach * ux, reach * uy, 12), (0, 0), d * 0.4) * 0.55
    return np.maximum(ring, cast)


def self_shade(rgba):
    """A stone darkens toward the side away from the light: a standing one more than a flat one. rgba or bgra, alpha last."""
    mask = rgba[..., 3] > 25
    ys, xs = np.nonzero(mask)
    if not len(ys):
        return rgba
    ux, uy = _unit()
    h, w = np.ptp(ys) + 1, np.ptp(xs) + 1
    strength = float(np.clip(0.2 + 0.35 * (h / w - 0.5), 0.15, 0.5))
    yy, xx = np.mgrid[0:rgba.shape[0], 0:rgba.shape[1]]
    t = ((xx - xs.min()) / w - 0.5) * ux + ((yy - ys.min()) / h - 0.5) * uy + 0.5
    k = 1 - strength * np.clip((t - 0.35) / 0.65, 0, 1) ** 1.3
    out = rgba.copy()
    out[..., :3] = np.clip(rgba[..., :3] * k[..., None], 0, 255).astype(rgba.dtype)
    return out


def bake_flip(rgba, kind):
    """White picture whose alpha is the shadow; the sprite's bottom row sits NEW_PAD_BOTTOM of its height above the frame bottom, centred."""
    h, w = rgba.shape[:2]
    out_w = int(round(w * (1 + 2 * NEW_PAD_X)))
    out_h = int(round(h * (1 + NEW_PAD_TOP + NEW_PAD_BOTTOM)))
    offset_x = (out_w - w) // 2
    offset_y = int(round(h * NEW_PAD_TOP))
    alpha = np.zeros((out_h, out_w), np.uint8)
    alpha[offset_y:offset_y + h, offset_x:offset_x + w] = rgba[..., 3]
    if kind == "stone":
        shadow = _stone(alpha)
    elif kind == "lying":
        shadow = _lying(alpha, 0.12)
    else:
        shadow = _stand(alpha, 0.15 if kind == "tuft" else 0.5)
    result = np.full((out_h, out_w, 4), 255, np.uint8)
    result[..., 3] = np.clip(shadow * 255.0, 0, 255).astype(np.uint8)
    return result


KIND_BY_WORD = (  # first match wins, checked against the object's name (decor_config.NAME_BY_FRAME)
    ("log", "lying"), ("branch", "lying"), ("wire", "lying"),
    ("grass", "tuft"),
    ("bush", "stand"), ("fern", "stand"), ("agave", "stand"), ("cactus", "stand"), ("fir", "stand"), ("tumbleweed", "stand"),
    ("plank", "stone"), ("beam", "stone"), ("boulder", "stone"), ("rock", "stone"), ("slab", "stone"), ("concrete", "stone"), ("brick", "stone"), ("curb", "stone"), ("ice", "stone"), ("mound", "stone"),
)


def kind_by_frame(frame, index, tileset=None):
    import decor_config
    name = decor_config.NAME_BY_FRAME.get(frame)
    if name:
        for word, kind in KIND_BY_WORD:
            if word in name:
                return kind
    return kind_for(index, tileset)


# ---- live shadows: the game projects the sprite itself from the current sun; it needs where the object stands and a soft silhouette ----
SOFT_PAD = 0.15  # the soft silhouette frame (_ss) is this share of the sprite size larger on every side


def soft_silhouette(rgba):
    """White picture, alpha = the sprite's silhouette slightly blurred, SOFT_PAD larger on every side (the game tints and projects it)."""
    h, w = rgba.shape[:2]
    px, py = int(round(w * SOFT_PAD)), int(round(h * SOFT_PAD))
    alpha = np.zeros((h + 2 * py, w + 2 * px), np.float32)
    alpha[py:py + h, px:px + w] = rgba[..., 3] / 255.0
    alpha = cv2.GaussianBlur(alpha, (0, 0), max(0.6, w * 0.008))
    out = np.full(alpha.shape + (4,), 255, np.uint8)
    out[..., 3] = np.clip(alpha * 255, 0, 255).astype(np.uint8)
    return out


def shadow_meta(rgba, kind):
    """Where the object stands, in shares of the sprite picture (x from the left, y from the bottom)."""
    a = rgba[..., 3]
    h, w = a.shape
    mask = a > 30
    ys, xs = np.nonzero(mask)
    weight = a[ys, xs].astype(np.float64)
    px = float((xs * weight).sum() / weight.sum())
    cy = float((ys * weight).sum() / weight.sum())
    cols = np.nonzero(mask.sum(0) > 3)[0]
    bot = np.array([np.nonzero(mask[:, c])[0].max() for c in cols], np.float32)
    step = max(1, len(cols) // 8)
    cs, bs = cols[::step].astype(np.float32), bot[::step]
    sl, c0 = np.polyfit(cs, bs, 1)
    for _ in range(3):
        keep = bs >= c0 + sl * cs - h * 0.04
        if keep.sum() >= 2:
            sl, c0 = np.polyfit(cs[keep], bs[keep], 1)
    py = float(c0 + float(np.clip(sl, -0.8, 0.8)) * px)
    near = np.abs(cols - px) < (np.ptp(xs) + 1) * 0.2
    foot = float(np.median(bot[near])) if near.any() else py
    lift = 0.15 if kind == "tuft" else 0.5
    ground = py - (py - cy) * lift
    hh, ww = np.ptp(ys) + 1, np.ptp(xs) + 1
    depth = 2.0 * float(cv2.distanceTransform(mask.astype(np.uint8), cv2.DIST_L2, 5).max())
    return {
        "kind": kind,
        "x": round(px / w, 4),
        "ground": round(1.0 - (ground + 0.5) / h, 4),
        "foot": round(1.0 - (foot + 0.5) / h, 4),
        "width": round(ww / w, 4),
        "flat": 0.45 if ww > 1.25 * hh else 1.0,  # a low wide object: what shows is mostly its top
        "tall": round(float(np.clip(0.6 + 0.9 * (hh / ww - 0.5), 0.6, 1.6)), 4),
        "thick": round(depth / w, 4),
        "reach": round(0.05 * max(hh, ww) / w, 4),
    }
