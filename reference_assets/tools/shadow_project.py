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
