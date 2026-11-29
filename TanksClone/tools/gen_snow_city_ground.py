"""Generates the seamless ground tiles of the snow and city tilesets (ground_1..4) into art_hd/ (64 px) and art/ (32 px).

Snow: wind-carved waves, fine grain, snow-covered stones. City: grey asphalt and concrete with brown road-dirt patches,
soot, cracks and rubble (satellite look of a ruined town). The noise is periodic, so the tiles repeat without a seam;
details stay away from the border.

    python tools/gen_snow_city_ground.py
"""

import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZE = 64
SD_SIZE = 32
VARIANTS = 16
STONE_EVERY = 4  # snow: only every fourth variant carries stones, the rest is plain snow
MARGIN = 7
SHARED_SEED = 4242  # the whole ground (shapes, grain, sparkle) is the same in every variant; only stones, cracks and rubble differ, so any two variants join without a step


def periodic_noise(rng, sigma_u, sigma_v, angle):
    """Unit-variance noise that wraps at the tile edges; sigma_u/sigma_v are the feature lengths along/across the angle."""
    white = rng.standard_normal((SIZE, SIZE))
    freq = np.fft.fftfreq(SIZE)
    fx, fy = np.meshgrid(freq, freq)
    u = fx * np.cos(angle) + fy * np.sin(angle)
    v = -fx * np.sin(angle) + fy * np.cos(angle)
    kernel = np.exp(-0.5 * ((u * sigma_u * 2 * np.pi) ** 2 + (v * sigma_v * 2 * np.pi) ** 2))
    out = np.real(np.fft.ifft2(np.fft.fft2(white) * kernel))
    return (out - out.mean()) / (out.std() + 1e-9)


def mix(a, b, t):
    return a + (b - a) * t[..., None]


def to_image(pixels):
    return Image.fromarray(np.clip(pixels, 0, 255).astype(np.uint8), "RGB")


def disc(pixels, cx, cy, rx, ry, color, strength=1.0):
    ys, xs = np.mgrid[0:SIZE, 0:SIZE]
    mask = ((xs - cx) / rx) ** 2 + ((ys - cy) / ry) ** 2 <= 1.0
    pixels[mask] = pixels[mask] * (1 - strength) + np.array(color) * strength


def relief(pixels, cx, cy, radius, height):
    """A soft mound (height > 0) or hole (height < 0), lit from the top left."""
    y, x = np.mgrid[0:SIZE, 0:SIZE]
    d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2)
    h = np.where(d < radius, height * (1 - (d / radius) ** 2) ** 2, 0.0)
    gy, gx = np.gradient(h)
    shading = gx * -0.7 + gy * -0.7
    factor = np.where(d < radius * 1.1, np.clip(1 + shading * 0.9, 0.75, 1.25), 1.0)
    pixels *= factor[..., np.newaxis]


def scatter_relief(pixels, rng, count, min_radius, max_radius, max_height):
    for _ in range(count):
        radius = float(rng.uniform(min_radius, max_radius))
        low, high = MARGIN + radius, SIZE - MARGIN - radius
        cx, cy = rng.uniform(low, high, 2)
        relief(pixels, cx, cy, radius, float(rng.uniform(0.5, 1.0) * max_height * rng.choice([-1, 1])))


def snow_tile(seed, index):
    shared = np.random.default_rng(SHARED_SEED)
    rng = np.random.default_rng(seed)
    angle = -0.6
    height = periodic_noise(shared, 14, 3.5, angle) + 0.5 * periodic_noise(shared, 7, 2.2, angle)
    warp = periodic_noise(shared, 10, 10, 0.0)
    height = height + 0.35 * warp
    light = np.roll(height, 1, axis=0) - np.roll(height, -1, axis=0) + np.roll(height, 1, axis=1) - np.roll(height, -1, axis=1)
    shade = np.clip(light * 0.6, -1.5, 1.5)
    base = np.full((SIZE, SIZE, 3), (206.0, 215.0, 226.0))
    lit = mix(base, np.full_like(base, (240.0, 244.0, 250.0)), np.clip(shade, 0, 1))
    pixels = mix(lit, np.full_like(base, (150.0, 168.0, 194.0)), np.clip(-shade, 0, 1) * 0.8)
    pixels += (periodic_noise(shared, 1.0, 1.0, 0.0) * 3.5)[..., None]
    sparkle = shared.random((SIZE, SIZE)) > 0.985
    pixels[sparkle] += 14
    scatter_relief(pixels, rng, int(rng.choice([0, 0, 1, 2])), 9.0, 14.0, 1.6)
    bHasStones = index % STONE_EVERY == 0
    boulders = ([(float(rng.uniform(5.5, 8.0)), 1) for _ in range(int(rng.choice([0, 1])))] + [(float(rng.uniform(3.2, 5.0)), 0) for _ in range(int(rng.choice([1, 2, 3])))]) if bHasStones else []
    for radius, big in boulders:
        margin = MARGIN + radius + 3
        cx, cy = rng.integers(int(margin), int(SIZE - margin), 2)
        disc(pixels, cx + radius * 0.5, cy + radius * 0.55, radius * 1.25, radius * 0.8, (132, 150, 178), 0.7)
        disc(pixels, cx, cy, radius, radius * 0.8, (104, 108, 118))
        disc(pixels, cx - radius * 0.2, cy - radius * 0.3, radius * 0.85, radius * 0.5, (228, 234, 244), 0.85)
    return to_image(pixels)


def crack(pixels, rng):
    x, y = rng.integers(MARGIN + 6, SIZE - MARGIN - 6, 2)
    heading = rng.uniform(0, 2 * np.pi)
    for _ in range(int(rng.integers(6, 11))):
        heading += rng.normal(0, 0.5)
        x += np.cos(heading)
        y += np.sin(heading)
        if MARGIN <= x < SIZE - MARGIN and MARGIN <= y < SIZE - MARGIN:
            pixels[int(y), int(x)] = (36, 36, 40)


def city_tile(seed, index):
    shared = np.random.default_rng(SHARED_SEED)
    rng = np.random.default_rng(seed)
    blend = np.clip(periodic_noise(shared, 6, 6, 0.0) * 0.5 + 0.5, 0, 1)
    pixels = mix(np.full((SIZE, SIZE, 3), (72.0, 74.0, 80.0)), np.full((SIZE, SIZE, 3), (112.0, 112.0, 114.0)), blend)
    brown_mask = np.clip((periodic_noise(shared, 9, 6, 0.6) - 0.55) * 2.0, 0, 1)
    pixels = mix(pixels, np.full((SIZE, SIZE, 3), (104.0, 90.0, 78.0)), brown_mask * 0.7)
    soot = np.clip((periodic_noise(shared, 5, 5, 0.0) - 0.9) * 2.0, 0, 1)
    pixels = mix(pixels, np.full((SIZE, SIZE, 3), (44.0, 44.0, 48.0)), soot * 0.5)
    pixels += (periodic_noise(shared, 0.9, 0.9, 0.0) * 3.5)[..., None]
    scatter_relief(pixels, rng, int(rng.choice([0, 0, 1, 2])), 8.0, 13.0, 2.0)
    for _ in range(int(rng.choice([0, 1, 2, 3]))):
        crack(pixels, rng)
    for _ in range(int(rng.choice([0, 0, 1]))):
        side = int(rng.integers(7, 11))
        x, y = rng.integers(MARGIN + 2, SIZE - MARGIN - side - 3, 2)
        pixels[y + 2:y + side + 2, x + 2:x + side + 2] = (46, 46, 50)
        pixels[y:y + side, x:x + side] = (128, 124, 118)
        pixels[y:y + 2, x:x + side] = (158, 154, 146)
    for _ in range(int(rng.choice([2, 4, 6, 9]))):
        x, y = rng.integers(MARGIN, SIZE - MARGIN - 2, 2)
        width, height = rng.integers(1, 4, 2)
        pixels[y + 1:y + 1 + height, x + 1:x + 1 + width] = (50, 48, 50)
        pixels[y:y + height, x:x + width] = (150, 144, 134) if rng.random() > 0.4 else (122, 108, 94)
    return to_image(pixels)


def save(tile, folder, index, size):
    target = os.path.join(ROOT, folder, "tilesets", NAME, "ground_%d.png" % index)
    (tile if size == SIZE else tile.resize((size, size), Image.BOX)).convert("RGBA").save(target)


NAME = ""


def main():
    global NAME
    for NAME, make in (("snow", snow_tile), ("city", city_tile)):
        for index in range(1, VARIANTS + 1):
            tile = make(1000 * (index + 3) + len(NAME), index)
            save(tile, "art_hd", index, SIZE)
            save(tile, "art", index, SD_SIZE)


if __name__ == "__main__":
    main()
