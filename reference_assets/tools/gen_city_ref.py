"""Procedural city_water.png and city_road.png for art_ref/ground (used when the image generator is not available).

Murky flooded street water (soft swirls, a faint oil sheen, a few drifting leaves) and light weathered concrete paving slabs
with dark joints. Both wrap at the edges, so they tile. Then run autumn_textures.py to bake the atlas.

    python tools/gen_city_ref.py
"""
import os

import numpy as np
from scipy import ndimage as ndi
from PIL import Image

N = 1016  # = the atlas slot (1024) without its two 4 px wrap borders, so the baker takes it 1:1 (no resampling, no blur)
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art_ref", "ground")


def noise(rng, sigma, aniso=(1.0, 1.0)):
    """Unit-variance noise that wraps at the edges; sigma in pixels of feature length."""
    f = np.fft.fftfreq(N)
    fx, fy = np.meshgrid(f, f)
    spec = np.exp(-((fx * sigma * aniso[0]) ** 2 + (fy * sigma * aniso[1]) ** 2) * 2 * np.pi ** 2)
    a = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * spec).real
    return a / a.std()


def warp(a, rng, amount, sigma):
    """Domain warp: the soft swirls of water."""
    dx = noise(rng, sigma) * amount
    dy = noise(rng, sigma) * amount
    yy, xx = np.mgrid[0:N, 0:N]
    return a[((yy + dy).astype(int)) % N, ((xx + dx).astype(int)) % N]


def water():
    rng = np.random.default_rng(11)
    base = np.array([58.0, 76.0, 80.0])
    big = noise(rng, 90)
    swirl = warp(noise(rng, 14), rng, 40, 60)
    fine = noise(rng, 4)
    ridge = 1.0 - np.abs(warp(noise(rng, 22), rng, 30, 50))  # thin bright ridges where the ripples catch the sky
    ridge = ndi.gaussian_filter(np.clip((ridge - 0.6) / 0.4, 0, 1) ** 2.0, 3.0, mode='wrap') * 1.3
    sheen = noise(rng, 50)
    img = np.ones((N, N, 3)) * base
    img += (big * 5 + swirl * 6 + fine * 2)[..., None] * np.array([0.9, 1.0, 1.0])
    img += ridge[..., None] * np.array([34.0, 40.0, 40.0])
    img += np.clip(sheen, 0, None)[..., None] * np.array([5.0, 1.0, 7.0])  # a faint oil rainbow
    # a few leaves and bits of litter, wrapped
    for _ in range(5):
        cx, cy, ang = rng.integers(0, N, 2).tolist() + [rng.uniform(0, np.pi)]
        yy, xx = np.mgrid[-24:25, -24:25]
        u = xx * np.cos(ang) + yy * np.sin(ang)
        v = -xx * np.sin(ang) + yy * np.cos(ang)
        leaf = (u / 15.0) ** 2 + (v / 7.0) ** 2 < 1
        colour = np.array(rng.choice([[120, 92, 44], [90, 104, 48], [104, 70, 40]]), dtype=float)
        for j in range(49):
            for i in range(49):
                if leaf[j, i]:
                    img[(cy + j - 24) % N, (cx + i - 24) % N] = img[(cy + j - 24) % N, (cx + i - 24) % N] * 0.45 + colour * 0.55 * (0.85 + 0.3 * (v[j, i] / 7 + 1) / 2)
    return np.clip(img, 0, 255).astype(np.uint8)


def road():
    """Interlocking concrete pavers (the usual city 'zig-zag' bricks): rows offset by half a paver, the corners of every paver cut out
    where the neighbouring row's paver reaches in."""
    rng = np.random.default_rng(5)
    rows, per_row = 30, 20
    H, W = N / rows, N / per_row
    amp = 0.17 * H  # depth of the interlock
    yy, xx = np.mgrid[0:N, 0:N].astype(float)
    offsets = np.array([(r % 2) * W / 2 for r in range(rows)])

    def middle(x, r):  # the paver of row r reaches out at its two ends (+1) and has a waist in the middle (-1), with chamfered steps
        local = (x - offsets[r % rows]) % W
        return np.clip((np.abs(local - W / 2) - 0.21 * W) / (0.05 * W), -1.0, 1.0)

    r0 = np.floor(yy / H).astype(int)
    take_next = yy + amp * middle(xx, (r0 + 1) % rows) >= (r0 + 1) * H
    row = np.where(take_next, r0 + 1, r0)
    stay = yy + amp * middle(xx, row % rows) >= row * H
    row = np.where(stay, row, row - 1)
    rowm = row % rows
    local = (xx - offsets[rowm]) % W
    col = np.floor((xx - offsets[rowm]) / W).astype(int) % per_row
    ident = rowm * per_row + col
    # joints: where the neighbour pixel belongs to another paver
    joint = np.ones((N, N))
    for dy, dx in ((1, 0), (0, 1), (-1, 0), (0, -1), (2, 0), (0, 2), (-2, 0), (0, -2)):
        joint = np.minimum(joint, (np.roll(ident, (dy, dx), (0, 1)) == ident).astype(float) * 0.0 + (np.roll(ident, (dy, dx), (0, 1)) == ident))
    joint = ndi.gaussian_filter(joint, 0.5, mode="wrap")
    shade = rng.uniform(-9, 9, rows * per_row)[ident]
    base = 128 + shade + noise(rng, 60) * 4
    grit = noise(rng, 1.3) * 4.5 + noise(rng, 5) * 2.5
    wear = noise(rng, 18) * 3
    v = base + grit + wear
    # a rounded edge: lighter on the upper-left side, darker lower-right
    dist = ndi.distance_transform_edt(ident == np.roll(ident, 1, 0)) * 0 + 0
    lit = np.clip(np.roll(joint, (4, 4), (0, 1)) - joint, 0, 1) * 6 - np.clip(np.roll(joint, (-4, -4), (0, 1)) - joint, 0, 1) * 4
    v = (v + lit) * (0.58 + 0.42 * joint)
    img = np.dstack([v, v, v * 1.03])
    return np.clip(img, 0, 255).astype(np.uint8)


if __name__ == "__main__":
    Image.fromarray(water()).save(os.path.join(OUT, "city_water.png"))
    Image.fromarray(road()).save(os.path.join(OUT, "city_road.png"))
    print("saved city_water.png, city_road.png")
