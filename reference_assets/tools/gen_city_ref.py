"""Procedural city_water.png and city_road.png for art_ref/ground (used when the image generator is not available).

Murky flooded street water (soft swirls, a faint oil sheen, a few drifting leaves) and light weathered concrete paving slabs
with dark joints. Both wrap at the edges, so they tile. Then run autumn_textures.py to bake the atlas.

    python tools/gen_city_ref.py
"""
import os

import numpy as np
from scipy import ndimage as ndi
from PIL import Image

N = 1024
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
    rng = np.random.default_rng(5)
    # slabs laid in rows of different heights, every row cut into slabs of different widths that add up to exactly N (so it wraps)
    heights = [128, 192, 160, 224, 128, 192]  # sums to 1024
    ident = np.zeros((N, N), int)
    joint = np.ones((N, N))
    gx = np.arange(N)[None, :]
    k = 0
    y0 = 0
    for h in heights:
        count = int(rng.integers(3, 6))
        cuts = np.sort(rng.uniform(0.6, 1.4, count)); cuts = np.cumsum(cuts / cuts.sum() * N)
        cuts = np.round(cuts).astype(int); cuts[-1] = N
        shift = int(rng.integers(0, N))
        x0 = 0
        for c in cuts:
            xs = (np.arange(x0, c) + shift) % N
            ident[y0:y0 + h, xs] = k
            k += 1
            x0 = c
        row = np.ones((h, N))
        edge = np.zeros(N)
        for c in cuts:
            edge[(c + shift) % N] = 1
        dist = np.minimum.reduce([np.abs(((np.arange(N) - ((c + shift) % N) + N // 2) % N) - N // 2) for c in cuts])
        row *= np.clip(dist[None, :] / 2.0, 0, 1)
        yy = np.minimum(np.arange(h), h - 1 - np.arange(h))[:, None]
        row = np.minimum(row, np.clip(yy / 2.0, 0, 1))
        joint[y0:y0 + h] = row
        y0 += h
    shade = rng.uniform(-14, 14, k)[ident]
    base = 152 + shade + noise(rng, 70) * 5
    grit = noise(rng, 1.4) * 5 + noise(rng, 6) * 3
    stain = np.clip(noise(rng, 35) - 0.6, 0, None) * 14
    crack_n = 1.0 - np.abs(warp(noise(rng, 18), rng, 25, 40))
    cracks = np.clip((crack_n - 0.975) / 0.025, 0, 1) * np.clip(noise(rng, 120) + 0.3, 0, 1)
    v = base + grit - stain
    v = v * (0.5 + 0.5 * joint)
    img = np.dstack([v, v, v * 1.02])
    return np.clip(img, 0, 255).astype(np.uint8)


if __name__ == "__main__":
    Image.fromarray(water()).save(os.path.join(OUT, "city_water.png"))
    Image.fromarray(road()).save(os.path.join(OUT, "city_road.png"))
    print("saved city_water.png, city_road.png")
