"""Removes the details (tufts, pebbles, scratches) that touch the border of a ground tile, so no detail is cut by a tile joint.

    python tools/clear_tile_borders.py [--band-share 0.09] [--threshold 14] [files...]
Default files: art/tilesets/*/ground_*.png and art_hd/tilesets/*/ground_*.png. Rewrites them in place.
"""

import argparse
import glob
import os

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def background(pixels):
    size = pixels.shape[0]
    radius = max(2, size // 8) | 1
    wrapped = np.pad(pixels, ((radius, radius), (radius, radius), (0, 0)), mode="wrap")
    smooth = np.stack([ndimage.median_filter(wrapped[:, :, c], size=radius) for c in range(3)], axis=-1)
    return smooth[radius:-radius, radius:-radius]


def clear(path, band_share, threshold):
    image = Image.open(path).convert("RGBA")
    pixels = np.asarray(image).astype(np.int32)
    ground = background(pixels[:, :, :3])
    size = pixels.shape[0]
    detail = np.abs(pixels[:, :, :3] - ground).max(axis=2) > threshold
    detail = ndimage.binary_dilation(detail, iterations=1)
    labels, count = ndimage.label(detail)
    band = max(1, int(round(size * band_share)))
    edge = np.zeros(detail.shape, bool)
    edge[:band, :] = edge[-band:, :] = edge[:, :band] = edge[:, -band:] = True
    touching = np.unique(labels[edge & detail])
    remove = np.isin(labels, touching[touching > 0])
    pixels[remove, :3] = ground[remove]
    Image.fromarray(pixels.astype(np.uint8), "RGBA").save(path)
    return int(remove.sum())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--band-share", type=float, default=0.09)
    parser.add_argument("--threshold", type=int, default=14)
    parser.add_argument("files", nargs="*")
    args = parser.parse_args()
    files = args.files or sorted(glob.glob(os.path.join(ROOT, "art*", "tilesets", "*", "ground_*.png")))
    files = [f for f in files if os.sep + "art_n" not in f and "_n" + os.sep not in f and "art_hd_n" not in f]
    for path in files:
        print(os.path.relpath(path, ROOT), clear(path, args.band_share, args.threshold), "px")


if __name__ == "__main__":
    main()
