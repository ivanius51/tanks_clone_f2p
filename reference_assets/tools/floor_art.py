"""Floor (ground modifier) tiles for every tileset: road, mud, forest and water. Seamless, so they tile on the map.

Used by gen_placeholder_art.py (32 px) and hd_art.py (64 px). The frame names are listed in
Resources/configs/levels/legend.json (`frame`) and exist in every tileset atlas.

Four look variants for A/B/C/D comparison in the game, picked by the TANKS_FLOOR_STYLE environment variable
(or `tools/floor_style.ps1 -Style b`). A = chunky 16x16 pixels, B = fine 32x32 with dither, C = fine with dark outlines,
D = dense 64x64 texture (closest to the StockCake pixel references). Every tile is drawn on a low-res grid,
wrapped around the edges, and enlarged by nearest-neighbour so SD and HD look the same.
"""
import math
import os
import random

FLOOR_KINDS = ("road", "mud", "forest", "water")
STYLES = {
    #        grid  tones outline dither
    "a": dict(grid=16, tones=3, outline=False, dither=False),
    "b": dict(grid=32, tones=4, outline=False, dither=True),
    "c": dict(grid=32, tones=3, outline=True, dither=False),
    "d": dict(grid=64, tones=5, outline=False, dither=True),
}
DEFAULT_STYLE = "b"  # the style the shipped desert/dirt/field/snow floors were made with

# Material colours; each tileset pulls them a little towards its own ground so a road in the snow looks snowy.
MATERIALS = {
    "road": (128, 124, 120),
    "mud": (112, 74, 44),
    "forest": (46, 130, 40),
    "water": (40, 100, 190),
}
TILESET_PULL = 0.22
BAYER = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def current_style():
    name = os.environ.get("TANKS_FLOOR_STYLE", DEFAULT_STYLE).lower()
    return name if name in STYLES else DEFAULT_STYLE


def _wrap_delta(a, b, g):
    d = (a - b) % g
    return d - g if d > g / 2 else d


def _noise(seed, g, octaves=3):
    rng = random.Random(seed)
    waves = [(rng.randrange(1, 4) * (o + 1), rng.randrange(1, 4) * (o + 1), rng.random() * math.tau, 1.0 / (o + 1)) for o in range(octaves)]
    total = sum(w[3] for w in waves)
    return lambda x, y: 0.5 + 0.5 * sum(w * math.sin(math.tau * (fx * x + fy * y) / g + p) for fx, fy, p, w in waves) / total


def _scatter(rng, g, count, min_dist):
    """Periodic blue-noise-ish points: dart throwing with wrap-around distance."""
    pts = []
    for _ in range(count * 40):
        if len(pts) >= count:
            break
        x, y = rng.random() * g, rng.random() * g
        if all(math.hypot(_wrap_delta(x, px, g), _wrap_delta(y, py, g)) >= min_dist for px, py in pts):
            pts.append((x, y))
    return pts


def _ramp(base, tones, shade):
    """Dark to light colours of one material, plus an extra darkest outline colour at index -1."""
    lo, hi = 0.58, 1.28
    ramp = [shade(base, lo + (hi - lo) * i / max(1, tones - 1)) for i in range(tones)]
    ramp.append(shade(base, 0.32))
    return ramp


def _tone(value, tones, dither, x, y):
    v = max(0.0, min(0.999, value)) * tones
    if dither:
        v += (BAYER[y % 4][x % 4] / 16.0 - 0.5) * 0.6
    return max(0, min(tones - 1, int(v)))


def _road(g, rng, seed, st, detail):
    # Cobbles: jittered periodic Voronoi cells, grout where two cells meet.
    n = max(3, g // 5)
    cell = g / n
    seeds = [((i + 0.5 + (rng.random() - 0.5) * 0.7) * cell, (j + 0.5 + (rng.random() - 0.5) * 0.7) * cell, rng.random()) for i in range(n) for j in range(n)]
    out = [[0.0] * g for _ in range(g)]
    for y in range(g):
        for x in range(g):
            best = sorted((math.hypot(_wrap_delta(x + 0.5, sx, g), _wrap_delta(y + 0.5, sy, g)), tone, sx, sy) for sx, sy, tone in seeds)[:2]
            gap = best[1][0] - best[0][0]
            if gap < (0.55 if g <= 16 else 0.9):
                out[y][x] = -1
            else:
                lit = 0.12 if (x + 0.5 - best[0][2]) + (y + 0.5 - best[0][3]) < 0 else -0.1
                out[y][x] = min(0.99, max(0.05, 0.25 + best[0][1] * 0.55 + lit))
    return out


def _mud(g, rng, seed, st, detail):
    h = _noise(seed, g)
    out = [[0.3 + h(x, y) * 0.3 for x in range(g)] for y in range(g)]
    for cx, cy in _scatter(rng, g, 3, g * 0.3):  # wet puddles
        r = g * (0.1 + rng.random() * 0.06)
        for y in range(g):
            for x in range(g):
                d = math.hypot(_wrap_delta(x + 0.5, cx, g), _wrap_delta(y + 0.5, cy, g))
                if d < r:
                    out[y][x] = 0.05 + 0.1 * d / r
                elif d < r + 1.1:
                    out[y][x] = 0.95
    for _ in range(g // 3):  # light grit
        out[detail.randrange(g)][detail.randrange(g)] = 0.9
    return out


def _forest(g, rng, seed, st, detail):
    # Tree crowns seen from above (like the aerial references): dark gaps, round bright crowns.
    crowns = [(x, y, g * (0.17 + rng.random() * 0.07)) for x, y in _scatter(rng, g, 13, g * 0.17)]
    n = _noise(seed + 5, g)
    out = [[0.0] * g for _ in range(g)]
    for y in range(g):
        for x in range(g):
            best, edge = -1.0, False
            for cx, cy, r in crowns:
                d = math.hypot(_wrap_delta(x + 0.5, cx, g), _wrap_delta(y + 0.5, cy, g))
                if d < r:
                    lit = 1.0 - d / r
                    lit += 0.35 * (-(_wrap_delta(x + 0.5, cx, g) + _wrap_delta(y + 0.5, cy, g)) / (2 * r))
                    if lit > best:
                        best, edge = lit, d > r - 1.0
            out[y][x] = (-1 if edge else 0.25 + 0.55 * best + (n(x, y) - 0.5) * 0.25) if best >= 0 else 0.0
    for _ in range(g // 2):  # leaf speckles: the only thing that differs between variants
        x, y = detail.randrange(g), detail.randrange(g)
        if out[y][x] > 0.3:
            out[y][x] = min(0.99, out[y][x] + 0.25)
    return out


def _water(g, rng, seed, st, detail):
    # Calm pixel water: wavy light ridges on a deep base, a few sparkle pixels.
    n = _noise(seed + 9, g)
    out = [[0.0] * g for _ in range(g)]
    phase = 0.0
    for y in range(g):
        for x in range(g):
            wave = math.sin(math.tau * (y / g * 3 + 0.08 * math.sin(math.tau * x / g * 2 + phase)) + n(x, y) * 3)
            out[y][x] = 0.2 + 0.25 * n(x, y) + (0.45 if wave > 0.86 else 0.0)
    for _ in range(max(2, g // 6)):
        out[detail.randrange(g)][detail.randrange(g)] = 0.99
    return out


KINDS = {"road": _road, "mud": _mud, "forest": _forest, "water": _water}


def draw_floor(kind, variant, size, ground, seed, canvas_class, rgb, shade):
    """One floor tile of `size` px for a tileset whose plain ground colour is `ground`."""
    st = STYLES[current_style()]
    g = st["grid"]
    mat = MATERIALS[kind]
    base = rgb(*[mat[i] + (ground[i] - mat[i]) * TILESET_PULL for i in range(3)])
    # The structure (crowns, cobbles, puddles, waves) is the same for every variant so neighbouring tiles of different
    # variants join without a visible seam; only the fine detail differs.
    rng = random.Random(seed * 977 + sum(map(ord, kind)))
    detail = random.Random(seed * 131 + variant * 17 + sum(map(ord, kind)))
    field = KINDS[kind](g, rng, seed * 31 + len(kind), st, detail)
    tones = st["tones"]
    ramp = _ramp(base, tones, shade)
    c = canvas_class(size, size)
    k = size / g
    for y in range(size):
        for x in range(size):
            gx, gy = min(g - 1, int(x / k)), min(g - 1, int(y / k))
            v = field[gy][gx]
            if v < 0:  # outline / grout
                c.set(x, y, ramp[-1] if st["outline"] or kind == "road" else ramp[0])
            else:
                c.set(x, y, ramp[_tone(v, tones, st["dither"], gx, gy)])
    return c
