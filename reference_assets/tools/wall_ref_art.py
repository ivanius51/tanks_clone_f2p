"""Reference textures for the wall materials, in the look of the game's merged walls.

Kinds: brick, holes (hollow brick: same bond on top with varied holes, wavy keyed sides), concrete, aac (white
aerated blocks), wood (ray-traced palisade). The bond, colours and plaster patches follow the in-game walls
(game_<tileset>.png, captured with `TanksClone.exe --showcase <dir> --part=walls`).

Writes 512x512 pictures (4x4 tiles, 128 px a tile) to reference_assets/art_ref/walls/:
  <kind>_top.png, <kind>_front.png             clean cap and front face
  <kind>_top_worn.png, <kind>_front_worn.png   with plaster patches / spalling, cracks and dirt at the foot
  <kind>_view.png                              a 2x1 block at the game's 39 degree tilt, from the worn textures
and walls_sheet.png with all of them side by side.
Weathering uses art_hd/common/damage_cracks_*.png and assets_src/west_textures/stone 2.png.

These are references for the painters (MergeMaterialPainter, the GPU wall merge, the wall_* tiles); nothing loads them.
Usage: python reference_assets/tools/wall_ref_art.py [kinds...]   (kinds given: only those are redrawn)
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "art_ref", "walls")
SUN = np.array([-0.45, -0.35, 0.82])
SUN /= np.linalg.norm(SUN)
COURSE = 0.16     # brick course height in tiles
JOINT = 0.022
SS = 2            # supersampling

# The block being traced; render() sets these per picture.
W, D, H = 2.0, 1.0, 0.8


def rnd(a, b):
    return np.mod(np.sin(a * 127.1 + b * 311.7) * 43758.5453, 1.0)


def box_hit(o, d):
    lo, hi = np.array([0, 0, 0.0]), np.array([W, D, H])
    with np.errstate(divide="ignore"):
        inv = 1.0 / np.where(np.abs(d) < 1e-9, 1e-9, d)
    t0, t1 = (lo - o) * inv, (hi - o) * inv
    near, far = np.minimum(t0, t1), np.maximum(t0, t1)
    tn, tf = near.max(-1), far.min(-1)
    axis = near.argmax(-1)
    n = np.zeros(d.shape)
    for i in range(3):
        m = axis == i
        n[m, i] = -np.sign(d[m, i])
    return np.where((tn < tf) & (tn > 0), tn, np.inf), n


def ground(o, d):
    with np.errstate(divide="ignore", invalid="ignore"):
        t = -o[..., 2] / d[..., 2]
    t = np.where(np.isfinite(t) & (t > 0), t, 0)
    p = o + d * t[..., None]
    col = np.zeros(d.shape) + np.array([46, 56, 38.0])
    col += (rnd(np.floor(p[..., 0] * 40), np.floor(p[..., 1] * 40))[..., None] - 0.5) * 14
    ts, _ = box_hit(p + SUN * 1e-3, np.broadcast_to(SUN, d.shape))
    col[np.isfinite(ts)] *= 0.55
    return col


def lit(col, n):
    k = 0.42 + 0.75 * np.clip((n * SUN).sum(-1), 0, 1)
    return col * k[..., None]


def logs():
    r = np.random.RandomState(7)
    cols, rows = int(round(W * 4)), int(round(D * 4))
    sx, sy = W / cols, D / rows
    out = []
    for j in range(rows):
        for i in range(cols):
            out.append(((i + 0.5) * sx, (j + 0.5) * sy, sx * 0.5 * r.uniform(0.86, 1.0), H * r.uniform(0.93, 1.0), r.uniform(0.82, 1.14)))
    for j in range(1, rows):
        for i in range(1, cols):
            out.append((i * sx, j * sy, sx * r.uniform(0.17, 0.26), H * r.uniform(0.82, 0.94), r.uniform(0.75, 1.0)))
    for i in range(1, cols):
        out.append((i * sx, sy * 0.28, sx * r.uniform(0.16, 0.24), H * r.uniform(0.78, 0.9), r.uniform(0.6, 0.8)))
    return out


def wood(o, d):
    best = np.full(d.shape[:-1], np.inf)
    col = np.zeros(d.shape)
    nor = np.zeros(d.shape)
    rope_z = H * 0.45
    for k, (cx, cy, rad, h, tone) in enumerate(logs()):
        with np.errstate(divide="ignore", invalid="ignore"):
            tc = (h - o[..., 2]) / d[..., 2]
        p = o + d * np.nan_to_num(tc, posinf=0, neginf=0)[..., None]
        dx, dy = p[..., 0] - cx, p[..., 1] - cy
        dist = np.sqrt(dx * dx + dy * dy)
        m = (dist < rad) & (tc > 0) & (tc < best)
        if m.any():
            ang = np.arctan2(dy, dx)
            ring = np.where(np.mod(dist / 0.022 + np.sin(ang * 3 + k) * 0.25, 1.0) < 0.28, 0.8, 1.0)
            split = np.where((np.abs(np.sin((ang - k * 2.1) / 2)) < 0.035) & (dist > 0.015), 0.55, 1.0)
            c = np.array([214, 158, 94.0]) * (tone * ring * split)[..., None]
            c[dist > rad * 0.84] = np.array([104, 66, 38.0]) * tone
            best[m] = tc[m]
            col[m] = c[m]
            nn = np.stack([dx / rad * 0.45 * (dist / rad) ** 3, dy / rad * 0.45 * (dist / rad) ** 3, np.ones_like(dx)], -1)
            nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
            nor[m] = nn[m]
        for radius, z0, z1, rope in ((rad, 0.0, h, False), (rad * 1.07, rope_z - 0.032, rope_z + 0.032, True)):
            if rope and cy - rad > D / 4:
                continue
            ox, oy = o[..., 0] - cx, o[..., 1] - cy
            A = d[..., 0] ** 2 + d[..., 1] ** 2
            if not (A > 1e-6).any():
                continue
            B = 2 * (ox * d[..., 0] + oy * d[..., 1])
            C = ox * ox + oy * oy - radius ** 2
            disc = B * B - 4 * A * C
            ts = (-B - np.sqrt(np.maximum(disc, 0))) / (2 * A + 1e-12)
            p = o + d * ts[..., None]
            m = (disc > 0) & (ts > 0) & (ts < best) & (p[..., 2] >= z0) & (p[..., 2] <= z1) & (A > 1e-6)
            if not m.any():
                continue
            ang = np.arctan2(p[..., 1] - cy, p[..., 0] - cx)
            nn = np.stack([np.cos(ang), np.sin(ang), np.zeros_like(ang)], -1)
            if rope:
                twist = np.where(np.mod((ang * rad + p[..., 2]) / 0.03, 1.0) < 0.4, 0.68, 1.0)
                c = np.array([198, 170, 116.0]) * twist[..., None]
            else:
                groove = rnd(np.floor((ang + 4) * 14), k + 0.0)
                c = np.array([132, 86, 50.0]) * (tone * (0.72 + 0.5 * groove))[..., None]
                c += (rnd(np.floor((ang + 4) * 30), np.floor(p[..., 2] * 25))[..., None] - 0.5) * 18
            best[m] = ts[m]
            col[m] = c[m]
            nor[m] = nn[m]
    shade = lit(col, nor)
    z = (o + d * np.where(np.isfinite(best), best, 0)[..., None])[..., 2]
    shade *= np.clip(0.62 + z / H * 0.45, 0, 1)[..., None]
    return best, shade


# ---------------------------------------------------------------- flat textures (brick, holed brick, concrete, AAC)
TEX = 512          # a texture is 4x4 tiles
TILE = TEX // 4
RNG_SEED = 11
HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.dirname(HERE)


def noise(cells, seed, size=TEX):
    """Smooth value noise in 0..1 that wraps around the texture edges."""
    r = np.random.RandomState(seed).rand(cells, cells)
    big = np.pad(r, 2, mode="wrap")
    img = Image.fromarray((big * 255).astype(np.uint8)).resize(((cells + 4) * size // cells,) * 2, Image.BICUBIC)
    a = np.asarray(img, dtype=float) / 255.0
    o = 2 * size // cells
    return a[o:o + size, o:o + size]


def grain(seed):
    """Fine per-pixel grain, -0.5..0.5."""
    return np.random.RandomState(seed).rand(TEX, TEX) - 0.5


def stone_grain():
    """Luminance detail from a photo texture in assets_src (concrete/plaster feel), -0.5..0.5."""
    path = os.path.join(ASSETS, "assets_src", "west_textures", "stone 2.png")
    try:
        im = Image.open(path).convert("L").resize((TEX, TEX), Image.LANCZOS)
    except OSError:
        return np.zeros((TEX, TEX))
    a = np.asarray(im, dtype=float) / 255.0
    return a - a.mean()


def coords():
    y, x = np.mgrid[0:TEX, 0:TEX].astype(float)
    return x / TILE, y / TILE   # in tiles


def bond(x, y, row, length, joint_px, offset=0.5):
    """Running bond: brick id, joint mask, position inside the brick (0..1, 0..1)."""
    r = np.floor(y / row)
    u = x / length + np.mod(r, 2) * offset
    b = np.floor(u)
    fu, fv = u - b, y / row - r
    jw, jh = joint_px / (length * TILE), joint_px / (row * TILE)
    joint = (fu < jw) | (fv < jh)
    return b + r * 97.0, r, joint, fu, fv


def brick_base(x, y, seed, front):
    row, length = 0.2, 0.4                     # the game's bond: 5 courses a tile, bricks two courses long
    ident, r, joint, fu, fv = bond(x, y, row, length, 2.6)
    tone = rnd(ident, 3.0 + seed)
    col = np.zeros((TEX, TEX, 3)) + np.array([176, 74, 52.0])
    col *= (0.82 + tone * 0.3)[..., None]
    col[..., 0] += (rnd(ident, 7.0) - 0.5) * 18          # some bricks redder, some browner
    col += (grain(seed) * 26)[..., None]
    col += (noise(16, seed + 1) - 0.5)[..., None] * 18
    # bevel: lit top edge, shaded bottom edge of each brick
    col[fv < 0.16] *= 1.1
    col[fv > 0.86] *= 0.84
    col[joint] = np.array([206, 196, 182.0]) + (grain(seed + 2)[joint] * 30)[..., None]
    return col, ident, joint, fu, fv


def holes_mask(ident, fu, fv, seed):
    """Per brick a different hole layout: 3 round, 2 ovals, 4 squares or a 2x5 grid of small ones."""
    kind = np.floor(rnd(ident, 19.0 + seed) * 4)
    size = 0.75 + rnd(ident, 23.0) * 0.5
    m = np.zeros(fu.shape, bool)
    # (count along, count across, radius along, radius across, square)
    layouts = [(3, 1, 0.09, 0.22, False), (2, 1, 0.16, 0.26, False), (4, 1, 0.07, 0.2, True), (5, 2, 0.045, 0.12, False)]
    for k, (na, nc, ra, rc, square) in enumerate(layouts):
        sel = kind == k
        if not sel.any():
            continue
        cu = (np.floor(fu * na) + 0.5) / na
        cv = (np.floor(fv * nc) + 0.5) / nc
        du, dv = (fu - cu) / (ra * size), (fv - cv) / (rc * size)
        inside = (np.maximum(np.abs(du), np.abs(dv)) < 1) if square else (du * du + dv * dv < 1)
        m |= sel & inside & (fu > 0.06) & (fu < 0.94) & (fv > 0.12) & (fv < 0.88)
    return m


def brick(holes, front, seed=RNG_SEED):
    x, y = coords()
    col, ident, joint, fu, fv = brick_base(x, y, seed, front)
    if holes and not front:
        m = holes_mask(ident, fu, fv, seed) & ~joint
        depth = np.clip(0.3 + fv * 0.5, 0.3, 0.8)          # deeper (darker) toward the far wall of the hole
        col[m] *= depth[m][:, None] * 0.6
    if holes and front:
        # the side of a hollow brick: shallow lengthwise waves that key it into the mortar
        wave = np.sin(fv * np.pi * 2 * 4 + np.sin(fu * np.pi * 2) * 0.6)
        col[~joint] *= (1.0 + wave[~joint] * 0.16)[:, None]
    return col


def concrete(front, seed=RNG_SEED + 5):
    x, y = coords()
    col = np.zeros((TEX, TEX, 3)) + np.array([176, 176, 170.0])
    col += (noise(6, seed) - 0.5)[..., None] * 34
    col += (noise(24, seed + 1) - 0.5)[..., None] * 16
    col += (stone_grain() * 60)[..., None]
    col += (grain(seed) * 10)[..., None]
    pores = (np.random.RandomState(seed + 2).rand(TEX, TEX) < 0.004)
    pores = np.asarray(Image.fromarray((pores * 255).astype(np.uint8)).filter(__import__("PIL.ImageFilter", fromlist=["x"]).MaxFilter(3))) > 0
    col[pores] *= 0.6
    if front:
        # formwork: a seam every tile and faint board grain
        seam = np.mod(y, 1.0) < 2.0 / TILE
        col[seam] *= 0.78
        col *= (1.0 + (noise(64, seed + 3)[:, :1] - 0.5) * 0.06)[..., None]
    else:
        seam = (np.mod(x, 2.0) < 2.0 / TILE) | (np.mod(y, 2.0) < 2.0 / TILE)   # slab joints every 2 tiles
        col[seam] *= 0.72
    return col


def aac(front, seed=RNG_SEED + 9):
    x, y = coords()
    row, length = (0.25, 0.625) if front else (0.3, 0.625)
    ident, r, joint, fu, fv = bond(x, y, row, length, 1.6)
    col = np.zeros((TEX, TEX, 3)) + np.array([232, 229, 220.0])
    col *= (0.95 + rnd(ident, 5.0) * 0.07)[..., None]
    col += (grain(seed) * 22)[..., None]                    # fine foam pores
    pores = np.random.RandomState(seed + 1).rand(TEX, TEX) < 0.02
    col[pores] *= 0.86
    col += (noise(20, seed + 2) - 0.5)[..., None] * 10
    # chipped corners: a few blocks lose a small triangle at a corner
    chip = (rnd(ident, 31.0) < 0.35) & (fu + fv < 0.07 + rnd(ident, 37.0) * 0.05)
    col[chip] = np.array([196, 192, 184.0])
    col[joint] = np.array([206, 204, 198.0])
    return col


# ---------------------------------------------------------------- weathering
def cracks_layer(seed, count, scale):
    """Dark crack strokes stamped from the game's damage_cracks sprites."""
    out = np.ones((TEX, TEX))
    r = np.random.RandomState(seed)
    sprites = []
    for i in (1, 2, 3):
        try:
            sprites.append(Image.open(os.path.join(ASSETS, "art_hd", "common", "damage_cracks_%d.png" % i)).convert("RGBA"))
        except OSError:
            pass
    if not sprites:
        return out
    for _ in range(count):
        s = sprites[r.randint(len(sprites))].rotate(r.uniform(0, 360), expand=True)
        size = int(TILE * scale * r.uniform(0.7, 1.3))
        a = np.asarray(s.resize((size, size), Image.LANCZOS), dtype=float)[..., 3] / 255.0
        x0, y0 = r.randint(0, TEX), r.randint(0, TEX)
        ys, xs = (np.arange(size) + y0) % TEX, (np.arange(size) + x0) % TEX
        out[np.ix_(ys, xs)] *= 1.0 - a * 0.7
    return out


def weather(col, kind, front, seed=RNG_SEED + 20):
    x, y = coords()
    col = col.copy()
    if kind in ("brick", "holes"):
        # plaster left in patches, with a darker broken rim (as the game paints it)
        n = noise(10, seed) * 0.7 + noise(30, seed + 1) * 0.3
        patch = n > 0.62
        rim = (n > 0.58) & ~patch
        plaster = np.array([214, 208, 196.0]) + (grain(seed)[..., None] * 18)
        col[patch] = plaster[patch]
        col[rim] *= 0.7
    if kind == "concrete":
        # spalled spots with rust from the rebar
        n = noise(12, seed + 2)
        spall = n > 0.74
        col[spall] *= 0.72
        rebar = spall & (np.abs(np.mod(x + y * 0.05, 0.5) - 0.25) < 0.02)
        col[rebar] = np.array([150, 74, 40.0])
    if kind == "aac":
        n = noise(14, seed + 3)
        col[n > 0.75] *= 0.9                     # grey water stains
    col *= cracks_layer(seed + 4, 10 if kind != "aac" else 6, 1.2)[..., None]
    if front:
        dirt = np.clip((np.mod(y, 4.0) / 4.0 - 0.75) * 4, 0, 1) * (0.5 + noise(20, seed + 5) * 0.5)
        col = col * (1 - dirt[..., None] * 0.35) + np.array([88, 72, 54.0]) * dirt[..., None] * 0.35
    return col


def to_image(col):
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))


MASONRY = {
    "brick": lambda front: brick(False, front),
    "holes": lambda front: brick(True, front),
    "concrete": concrete,
    "aac": aac,
}


def view_from_textures(top, front, tilt=39.0, px=130):
    """A 2x1 block, 0.8 high, at the game's tilt, painted from the flat textures."""
    global W, D, H
    W, D, H = 2.0, 1.0, 0.8
    t = np.radians(tilt)
    v = np.array([0, np.sin(t), -np.cos(t)])
    up = np.array([0, np.cos(t), np.sin(t)])
    sw, sh = 2.7, 2.1
    nx, ny = int(sw * px) * SS, int(sh * px) * SS
    xs = (np.arange(nx) + 0.5) / (px * SS) - sw / 2
    ys = sh / 2 - (np.arange(ny) + 0.5) / (px * SS)
    X, Y = np.meshgrid(xs, ys)
    plane = np.array([W / 2, D / 2, H / 2]) + np.array([1.0, 0, 0]) * X[..., None] + up * Y[..., None]
    o = plane - v * 6
    d = np.broadcast_to(v, plane.shape).copy()
    bg = ground(o, d)
    th, n = box_hit(o, d)
    hit = np.isfinite(th)
    p = o + d * np.where(hit, th, 0)[..., None]
    T, F = np.asarray(top, dtype=float), np.asarray(front, dtype=float)
    is_top = n[..., 2] > 0.5
    u = np.where(is_top, p[..., 0], np.where(np.abs(n[..., 0]) > 0.5, p[..., 1], p[..., 0]))
    w = np.where(is_top, D - p[..., 1], H - p[..., 2])
    iu = (np.mod(u, 4.0) * TILE).astype(int) % TEX
    iw = (np.mod(w, 4.0) * TILE).astype(int) % TEX
    col = np.where(is_top[..., None], T[iw, iu], F[iw, iu])
    img = np.where(hit[..., None], lit(col, n), bg)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((nx // SS, ny // SS), Image.LANCZOS)


def wood_flat(face):
    global W, D, H
    W, D, H = 4.0, 4.0, 4.0 if face == "front" else 0.8
    n = TEX * SS
    s = (np.arange(n) + 0.5) / n * 4.0
    A, B = np.meshgrid(s, s)
    if face == "top":
        o = np.stack([A, D - B, np.full_like(A, H + 5)], -1)
        d = np.broadcast_to(np.array([0, 0, -1.0]), o.shape).copy()
        d[..., 0] += 1e-4
    else:
        o = np.stack([A, np.full_like(A, -5.0), H - B], -1)
        d = np.broadcast_to(np.array([0, 1.0, 0]), o.shape)
    t, col = wood(o, d)
    img = np.where(np.isfinite(t)[..., None], col, np.array([44, 28, 18.0]))
    return to_image(img).resize((TEX, TEX), Image.LANCZOS)


def wood_view(tilt=39.0, px=130):
    global W, D, H
    W, D, H = 2.0, 1.0, 0.8
    t = np.radians(tilt)
    v = np.array([0, np.sin(t), -np.cos(t)])
    up = np.array([0, np.cos(t), np.sin(t)])
    sw, sh = 2.7, 2.1
    nx, ny = int(sw * px) * SS, int(sh * px) * SS
    xs = (np.arange(nx) + 0.5) / (px * SS) - sw / 2
    ys = sh / 2 - (np.arange(ny) + 0.5) / (px * SS)
    X, Y = np.meshgrid(xs, ys)
    plane = np.array([W / 2, D / 2, H / 2]) + np.array([1.0, 0, 0]) * X[..., None] + up * Y[..., None]
    o = plane - v * 6
    d = np.broadcast_to(v, plane.shape).copy()
    bg = ground(o, d)
    th, col = wood(o, d)
    img = np.where(np.isfinite(th)[..., None], col, bg)
    return to_image(img).resize((nx // SS, ny // SS), Image.LANCZOS)


def main():
    import sys
    os.makedirs(OUT, exist_ok=True)
    only = sys.argv[1:]
    labels = {"brick": "Brick", "holes": "Brick, holes", "concrete": "Concrete", "aac": "AAC block", "wood": "Wood palisade"}
    rows = {}
    for kind in ["brick", "holes", "concrete", "aac", "wood"]:
        if only and kind not in only:
            names = ["top", "front", "top_worn", "front_worn", "view"]
            if all(os.path.exists(os.path.join(OUT, "%s_%s.png" % (kind, n))) for n in names):
                rows[kind] = [Image.open(os.path.join(OUT, "%s_%s.png" % (kind, n))) for n in names]
                continue
        if kind == "wood":
            top, front = wood_flat("top"), wood_flat("front")
            pics = [top, front, top, front, wood_view()]
        else:
            ct, cf = MASONRY[kind](False), MASONRY[kind](True)
            top, front = to_image(ct), to_image(cf)
            top_w, front_w = to_image(weather(ct, kind, False)), to_image(weather(cf, kind, True))
            pics = [top, front, top_w, front_w, view_from_textures(top_w, front_w)]
        for name, pic in zip(["top", "front", "top_worn", "front_worn", "view"], pics):
            pic.save(os.path.join(OUT, "%s_%s.png" % (kind, name)))
        rows[kind] = pics
        print("wrote", kind)
    cell = 220
    vw = rows["brick"][4].width * cell // rows["brick"][4].height
    sheet = Image.new("RGB", (170 + 4 * (cell + 8) + vw, 40 + len(rows) * (cell + 8)), (22, 24, 30))
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 18)
    except OSError:
        font = ImageFont.load_default()
    for c, title in enumerate(("top", "front", "top worn", "front worn", "39 deg view (worn)")):
        draw.text((170 + c * (cell + 8), 8), title, font=font, fill=(255, 215, 90))
    for r, kind in enumerate(rows):
        yy = 40 + r * (cell + 8)
        draw.text((10, yy + cell // 2 - 12), labels[kind], font=font, fill=(235, 235, 240))
        for c, pic in enumerate(rows[kind]):
            size = (vw, cell) if c == 4 else (cell, cell)
            sheet.paste(pic.convert("RGB").resize(size, Image.LANCZOS), (170 + c * (cell + 8), yy))
    sheet.save(os.path.join(OUT, "walls_sheet.png"))
    print("wrote sheet")


if __name__ == "__main__":
    main()
