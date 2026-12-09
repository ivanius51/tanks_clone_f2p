"""Measures how much darker the ground is under a pile's hull than open ground: python tools/measure_bed.py [frame tileset]"""
import sys

import cv2
import numpy as np

sys.path.insert(0, __file__.rsplit("/", 1)[0] if "/" in __file__ else ".")
import decor_shadow_tool as t  # noqa: E402
import shadow_project as sp  # noqa: E402

OPACITY = 215 / 255.0  # DecorLayer draws the baked shadow at this opacity


def measure(frame, tileset, params):
    sprite = t.load_rgba(t.sprite_path(frame))
    h, w = sprite.shape[:2]
    shadow = sp.bake(sprite, dict(sp.DEFAULTS, **params))
    ground = cv2.cvtColor(cv2.imread(t.ART + "/tilesets/%s/ground_1.png" % tileset), cv2.COLOR_BGR2RGB)
    canvas = np.tile(ground, (shadow.shape[0] // ground.shape[0] + 1, shadow.shape[1] // ground.shape[1] + 1, 1))[:shadow.shape[0], :shadow.shape[1]].astype(np.float32)
    color = np.array(t.SHADOW_COLOR.get(tileset, (24, 14, 8)), np.float32)
    alpha = shadow[..., 3:4].astype(np.float32) / 255.0 * OPACITY
    dark = canvas * (1 - alpha) + color * alpha
    lum = lambda a: a @ np.array([0.299, 0.587, 0.114], np.float32)
    mask = np.zeros(shadow.shape[:2], np.uint8)
    ox, oy = (shadow.shape[1] - w) // 2, int(round(h * sp.PAD_TOP))
    mask[oy:oy + h, ox:ox + w] = (sprite[..., 3] > 96)
    size = int(w * 0.14) | 1
    hull = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (size, size))) > 0
    ring = cv2.dilate(hull.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (9, 9))) > 0
    far = ~cv2.dilate(hull.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (int(w * 0.5) | 1,) * 2)).astype(bool)
    open_lum = lum(canvas)[far].mean() if far.any() else lum(canvas).mean()
    return 1 - lum(dark)[hull].mean() / lum(canvas)[hull].mean(), 1 - lum(dark)[ring & ~hull].mean() / lum(canvas)[ring & ~hull].mean(), lum(dark)[hull].mean(), lum(canvas)[hull].mean()


if __name__ == "__main__":
    saved = sp.load_params()
    for frame, tileset in (("c_dirt_big10", "field"), ("field/decor_big10", "field"), ("snow/decor_big10", "snow"), ("desert/decor_big10", "desert")):
        params = dict({"profile": "low"}, **saved.get(frame, {}))
        under, ring, lum_under, lum_open = measure(frame, tileset, params)
        print("%-20s %-7s ground under hull %.0f vs open %.0f = %.0f%% darker; rim just past the twigs %.0f%% darker" % (frame, tileset, lum_under, lum_open, under * 100, ring * 100))
