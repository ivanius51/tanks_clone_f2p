"""Cuts sprites out of a painted sheet on a magenta matte, without pink noise or pink rims.

Per sprite: crop its cell, find the matte colour from the cell border, find the solid pixels (far from the matte), then for every pixel
in the band between matte and solid: BEFORE the matte is removed its colour is replaced by the colour of the nearest solid pixel (the
texture itself), and only then the alpha is taken from how much of the matte the original pixel held.

Usage: py -3 tools/cut_sheet.py SHEET.jpg OUT_DIR [--cols 5 --rows 4] [--cell COL,ROW ...]
"""
import argparse
import os

import numpy as np
from PIL import Image
from scipy import ndimage as ndi


SPILL_FREE = 5.0    # pink above green that is still left alone
SPILL_GAIN = 1.0
RIM_BAND = 9.0  # px from the sprite edge where strong pink is cut away


def matte_colour(cell):
    """The matte colour of a cell: median of its border pixels (the sprite never touches the cell border)."""
    border = np.concatenate([cell[:6].reshape(-1, 3), cell[-6:].reshape(-1, 3), cell[:, :6].reshape(-1, 3), cell[:, -6:].reshape(-1, 3)])
    return np.median(border, axis=0)


def cut(cell, solid_dist=70.0, matte_dist=28.0):
    """RGBA sprite from one cell (float array HxWx3 in 0..255)."""
    bg = matte_colour(cell)
    dist = np.linalg.norm(cell - bg, axis=2)
    fg = dist > matte_dist
    fg = ndi.binary_opening(fg, iterations=1)
    # keep the components touching the sprite body: everything larger than a few specks
    labels, count = ndi.label(ndi.binary_dilation(fg, iterations=6))
    if count == 0:
        return np.dstack([cell, np.zeros(cell.shape[:2])])
    sizes = ndi.sum(fg, labels, range(1, count + 1))
    keep = np.isin(labels, [i + 1 for i, s in enumerate(sizes) if s > 0.02 * sizes.max()])
    region = ndi.binary_fill_holes(keep & ndi.binary_dilation(fg, iterations=6))
    # clean pixels: far from the matte and with no pink in them. The matte is magenta (blue and red high, green low), so a pixel mixed with it has
    # blue above green; the straw, leaf and stone colours of the sprites have blue at or under green.
    clean = (dist > 45) & (cell[..., 2] <= cell[..., 1] - 16) & (cell[..., 0] >= cell[..., 1] - 6) & ((cell[..., 1] - cell[..., 2]) > 0.4 * np.maximum(cell[..., 0] - cell[..., 2], 1.0)) & region
    # the interior of a thick sprite keeps its own colours (flowers, red stones): only the rim band is rebuilt from them
    saturated_pink = (np.minimum(cell[..., 0], cell[..., 2]) - cell[..., 1]) > 95  # the matte's own glow, not a pale pink petal
    interior = ndi.binary_erosion(region & (dist > solid_dist) & ~saturated_pink, iterations=4) & ~saturated_pink
    solid = clean | interior
    if solid.sum() == 0:
        solid = (dist > solid_dist) & region
    # texture colour for every pixel: itself when solid, else the nearest solid pixel
    idx = ndi.distance_transform_edt(~solid, return_distances=False, return_indices=True)
    texture = cell[idx[0], idx[1]]
    # a soft average of the clean pixels around instead of a hard nearest one: no flat polygons in the filled rim
    weight = ndi.gaussian_filter(solid.astype(np.float32), 2.5)
    soft = np.dstack([ndi.gaussian_filter(cell[..., c] * solid, 2.5) for c in range(3)]) / np.maximum(weight, 1e-4)[..., None]
    texture = np.where((weight > 0.02)[..., None], soft, texture)
    colour = np.where(solid[..., None], cell, texture)
    # despill: whatever pink is left (red AND blue above green) is pulled back, inside the sprite too; a red or a blue colour alone is untouched
    excess = np.clip(np.minimum(colour[..., 0], colour[..., 2]) - colour[..., 1] - SPILL_FREE, 0, 255)
    colour = colour.copy()
    colour[..., 0] -= excess * SPILL_GAIN
    colour[..., 2] -= excess * SPILL_GAIN
    # alpha: share of the texture in the original pixel, from the segment matte -> texture
    seg = texture - bg
    seg_len = np.maximum((seg * seg).sum(axis=2), 1e-3)
    alpha = np.clip(((cell - bg) * seg).sum(axis=2) / seg_len, 0.0, 1.0)
    alpha = np.where(solid, 1.0, alpha)
    # a rim pixel that still reads pink is the matte's glow, not the object: it goes transparent instead of being recoloured
    glow = np.clip((np.minimum(cell[..., 0], cell[..., 2]) - cell[..., 1] - 10.0) / 50.0, 0.0, 1.0)
    alpha = np.where(solid, alpha, alpha * (1.0 - glow))
    # the same for saturated pink inside the rim band of the sprite (seed tips, fringes): only the strong pink, a pale petal stays
    to_edge = ndi.distance_transform_edt(alpha > 0.5)
    strong = np.clip((np.minimum(cell[..., 0], cell[..., 2]) - cell[..., 1] - 40.0) / 40.0, 0.0, 1.0)
    alpha = np.where(to_edge < RIM_BAND, alpha * (1.0 - strong), alpha)
    alpha = np.where(region | ndi.binary_dilation(region, iterations=3), alpha, 0.0)
    alpha = np.clip((alpha - 0.12) / 0.78, 0.0, 1.0)  # drops the faint JPEG halo of the matte
    return np.dstack([colour, alpha * 255.0])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("sheet")
    ap.add_argument("out")
    ap.add_argument("--cols", type=int, default=5)
    ap.add_argument("--rows", type=int, default=4)
    ap.add_argument("--cell", nargs="*", help="COL,ROW pairs (1-based); default all")
    o = ap.parse_args()
    sheet = np.asarray(Image.open(o.sheet).convert("RGB"), dtype=np.float32)
    h, w = sheet.shape[:2]
    cw, ch = w / o.cols, h / o.rows
    os.makedirs(o.out, exist_ok=True)
    cells = [tuple(int(v) for v in c.split(",")) for c in o.cell] if o.cell else [(c, r) for r in range(1, o.rows + 1) for c in range(1, o.cols + 1)]
    for col, row in cells:
        x0, y0 = int((col - 1) * cw), int((row - 1) * ch)
        cell = sheet[y0:y0 + int(ch), x0:x0 + int(cw)]
        rgba = cut(cell).astype(np.uint8)
        ys, xs = np.nonzero(rgba[..., 3] > 8)
        if len(xs) == 0:
            continue
        rgba = rgba[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        Image.fromarray(rgba, "RGBA").save(os.path.join(o.out, "cell_c%d_r%d.png" % (col, row)))
        print("cell c%d r%d -> %dx%d" % (col, row, rgba.shape[1], rgba.shape[0]))


if __name__ == "__main__":
    main()
