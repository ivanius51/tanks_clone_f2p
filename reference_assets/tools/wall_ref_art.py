"""Reference textures for the wall materials, ray-traced in the look of the wall mockups (bricks across, bricks with
holes, wood palisade, plus stone).

Writes 512x512 pictures to reference_assets/art_ref/walls/:
  <kind>_top.png    the cap seen straight from above, 4x4 tiles (128 px a tile)
  <kind>_front.png  the front face seen straight on, 4 tiles wide and 4 tiles high
  <kind>_view.png   one 2x1 block at the game's 39 degree tilt, for judging the look
and walls_sheet.png with all the views side by side.

These are references for the painters (MergeMaterialPainter, the GPU wall merge, the wall_* tiles); nothing loads them.
Usage: python reference_assets/tools/wall_ref_art.py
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


def masonry(o, d, kind):
    """Bricks (across / with holes) or stone blocks."""
    t, n = box_hit(o, d)
    hit = np.isfinite(t)
    p = o + d * np.where(hit, t, 0)[..., None]
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    top = n[..., 2] > 0.5
    side = ~top & (np.abs(n[..., 0]) > 0.5)
    a = np.where(side, y, x)
    depth_down = H - z
    course = np.floor(depth_down / COURSE)
    zz = np.mod(depth_down, COURSE)
    col = np.zeros(d.shape)

    if kind == "stone":
        # top: big irregular slabs (jittered grid cells), sides: courses of blocks of random length
        cell = 0.5
        gx, gy = np.floor(x / cell), np.floor(y / cell)
        jitter = (rnd(gx, gy) - 0.5) * 0.12
        u_top, v_top = x + jitter, y + (rnd(gy, gx) - 0.5) * 0.12
        j_top = (np.mod(u_top, cell) < JOINT * 1.6) | (np.mod(v_top, cell) < JOINT * 1.6)
        id_top = rnd(np.floor(u_top / cell), np.floor(v_top / cell))
        rows = np.floor(depth_down / (COURSE * 1.6))
        zr = np.mod(depth_down, COURSE * 1.6)
        length = 0.32 + rnd(rows, 9.0) * 0.3
        u = a + rnd(rows, 3.0)
        j_side = (np.mod(u, length) < JOINT * 1.6) | (zr < JOINT * 1.6)
        id_side = rnd(np.floor(u / length), rows + 5)
        j = np.where(top, j_top, j_side)
        ident = np.where(top, id_top, id_side)
        base = np.array([128, 126, 120.0])
        col[:] = base
        col *= (0.78 + ident * 0.34)[..., None]
        col += (rnd(np.floor(x * 70), np.floor((y + z) * 70))[..., None] - 0.5) * 30
        col += (rnd(np.floor(x * 14), np.floor((y + z) * 14))[..., None] - 0.5) * 16
        col[j] = np.array([70, 68, 64.0])
        bevel = np.where(top, (np.mod(v_top, cell) < JOINT * 1.6 + 0.02), zr < JOINT * 1.6 + 0.02) & ~j
        col[bevel] *= 1.12
        return t, lit(col, n)

    holes = kind == "holes"
    if holes:
        along, deep = 0.5, 0.5
        off_top = np.floor(y / deep) % 2 * 0.25
    else:
        along, deep = 0.25, 0.5
        off_top = 0 * y
    u_top = x + off_top
    j_top = (np.mod(u_top, along) < JOINT) | (np.mod(y, deep) < JOINT)
    id_top = rnd(np.floor(u_top / along), np.floor(y / deep))
    first = course == 0
    length = np.where(first, np.where(side, deep, along), 0.5)
    off = np.where(first, 0.0, np.mod(course, 2) * 0.25)
    u = a + off
    j_side = (np.mod(u, length) < JOINT) | (zz < JOINT)
    id_side = np.where(first, rnd(np.floor(u / length), 0.0), rnd(np.floor(u / length), course + 3))
    j = np.where(top, j_top, j_side)
    ident = np.where(top, id_top, id_side)
    col[:] = np.array([178, 78, 48.0])
    col *= (0.8 + ident * 0.35)[..., None]
    col += (rnd(np.floor(x * 90), np.floor((y + z) * 90))[..., None] - 0.5) * 22
    col[j] = np.array([178, 168, 150.0])
    if holes:
        cx = (np.mod(u_top, along) / along * 3) % 1 - 0.5
        cy = np.mod(y, deep) / deep - 0.5
        hole = top & ((cx * along / 3) ** 2 + (cy * deep) ** 2 < 0.055 ** 2)
        rim = np.where(cy > 0.0, 0.62, 0.34)
        col[hole] *= rim[hole][:, None]
    bevel = np.where(top, np.mod(y, deep) < JOINT + 0.018, zz < JOINT + 0.018) & ~j
    col[bevel] *= 1.14
    return t, lit(col, n)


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


def trace(kind, o, d):
    return wood(o, d) if kind == "wood" else masonry(o, d, kind)


def flat(kind, face):
    """Straight-on picture of one face of a 4x4-tile block, exactly filling 512x512."""
    global W, D, H
    W, D, H = 4.0, 4.0, 4.0 if face == "front" else 0.8
    n = 512 * SS
    s = (np.arange(n) + 0.5) / n * 4.0
    A, B = np.meshgrid(s, s)
    if face == "top":
        o = np.stack([A, D - B, np.full_like(A, H + 5)], -1)
        d = np.broadcast_to(np.array([0, 0, -1.0]), o.shape).copy()
        d[..., 0] += 1e-4  # keeps the wood's side test away from an exact zero
    else:
        o = np.stack([A, np.full_like(A, -5.0), H - B], -1)
        d = np.broadcast_to(np.array([0, 1.0, 0]), o.shape)
    t, col = trace(kind, o, d)
    # gaps between logs (and above the shorter ones) read as the dark inside of the palisade, not black
    img = np.where(np.isfinite(t)[..., None], col, np.array([44, 28, 18.0]))
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((512, 512), Image.LANCZOS)


def view(kind, tilt=39.0, px=130):
    """One 2x1 block at the game's tilt, on grass with its shadow."""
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
    th, col = trace(kind, o, d)
    img = np.where(np.isfinite(th)[..., None], col, bg)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((nx // SS, ny // SS), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    kinds = [("brick", "Bricks across"), ("holes", "Bricks with holes"), ("wood", "Wood palisade"), ("stone", "Stone blocks")]
    pictures = {}
    for kind, _ in kinds:
        for face in ("top", "front"):
            pictures[(kind, face)] = flat(kind, face)
            pictures[(kind, face)].save(os.path.join(OUT, "%s_%s.png" % (kind, face)))
        pictures[(kind, "view")] = view(kind)
        pictures[(kind, "view")].save(os.path.join(OUT, "%s_view.png" % kind))
        print("wrote", kind)
    cell, vw = 256, pictures[(kinds[0][0], "view")].width * 256 // pictures[(kinds[0][0], "view")].height
    sheet = Image.new("RGB", (190 + cell * 2 + vw + 30, 40 + cell * len(kinds)), (22, 24, 30))
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 20)
    except OSError:
        font = ImageFont.load_default()
    for c, title in enumerate(("top 512", "front 512", "39 deg view")):
        draw.text((190 + c * (cell + 10), 8), title, font=font, fill=(255, 215, 90))
    for r, (kind, label) in enumerate(kinds):
        draw.text((10, 40 + r * cell + cell // 2 - 12), label, font=font, fill=(235, 235, 240))
        sheet.paste(pictures[(kind, "top")].resize((cell, cell)), (190, 40 + r * cell))
        sheet.paste(pictures[(kind, "front")].resize((cell, cell)), (190 + cell + 10, 40 + r * cell))
        sheet.paste(pictures[(kind, "view")].resize((vw, cell)), (190 + 2 * (cell + 10), 40 + r * cell))
    sheet.save(os.path.join(OUT, "walls_sheet.png"))
    print("wrote", os.path.join(OUT, "walls_sheet.png"))


if __name__ == "__main__":
    main()
