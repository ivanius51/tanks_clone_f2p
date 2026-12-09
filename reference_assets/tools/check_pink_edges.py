"""Lists decor frames whose edge pixels are pink/magenta while their inside is not: the matte colour of the cut sheet bleeding into the rim.
Usage: py -3 check_pink_edges.py [--hd]   (reads art_hd, or art without the flag)"""
import glob
import os
import sys

import cv2
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def pink(rgb):
    b, g, r = (rgb[..., i].astype(np.int16) for i in range(3))
    return (r - g > 12) & (b - g > 4) & (b > r * 0.55)


def measure(path):
    image = cv2.imread(path, cv2.IMREAD_UNCHANGED)
    if image is None or image.shape[2] != 4:
        return None
    alpha = image[..., 3]
    solid = cv2.erode((alpha > 200).astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)
    edge = (alpha > 40) & ~solid
    if edge.sum() < 20 or solid.sum() < 20:
        return None
    p = pink(image[..., :3])
    return float(p[edge].mean()), float(p[solid].mean())


def main():
    folder = "art_hd" if "--hd" in sys.argv or True else "art"
    paths = glob.glob(os.path.join(ROOT, folder, "decor_common", "*.png")) + glob.glob(os.path.join(ROOT, folder, "tilesets", "*", "decor_*.png"))
    bad = []
    for path in sorted(paths):
        name = os.path.basename(path)
        if name.endswith(("_sh.png", "_sc.png", "patch00.png", "patch01.png", "patch02.png", "lush.png", "bare.png")) or "decor_patch" in name or "decor_lush" in name or "decor_bare" in name:
            continue
        result = measure(path)
        if result and result[0] > 0.12 and result[1] < 0.06:
            bad.append((os.path.relpath(path, os.path.join(ROOT, folder)), result))
    for name, (edge, inside) in bad:
        print("%-44s edge pink %.2f  inside pink %.2f" % (name, edge, inside))
    print(len(bad), "frames with a pink rim")


main()
