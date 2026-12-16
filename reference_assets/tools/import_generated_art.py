"""Builds the HD (and SD) common frames from the generated sheets in reference_assets/.

  decals Generated_Image_*.png      captioned sprites  -> bonuses, crate, barrel, lamp, damage overlays, smoke, dust
  animations Generated_Image_*.png  frame rows         -> explosion (boom1..10), muzzle flashes, hit effects
  particles Generated_Image_*.png   6x10 grid          -> mine smoke (the black smoke row)

Every picture is fitted (alpha-correct) into the size of the frame it replaces, so no config changes. Frames that no
sheet row covers (bullets, tracks marks, spawn marker, sparkles, small explosion) are left as they were.
The SD frame is the HD frame halved (box filter), for the names that have an SD frame.
Everything is cut a second time at 3x into art_hd3/common, the dense HD atlas (see pack_atlases.py).

usage: python tools/import_generated_art.py [folder with the sheets]
"""
import glob
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage as ndi

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sheet_tools as T  # noqa: E402
import slice_decals_sheet  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEETS = sys.argv[1] if len(sys.argv) > 1 else ROOT
HD = os.path.join(ROOT, "art_hd", "common")
SD = os.path.join(ROOT, "art", "common")
DENSE = os.path.join(ROOT, "art_hd3", "common")
SCALE = 1.0  # 1.5 while the 3x set is cut
written = []


def sheet(prefix):
    return Image.open(glob.glob(os.path.join(SHEETS, prefix + " Generated_Image_*.png"))[0]).convert("RGBA")


def save(name, image):
    """Writes the HD frame and, when the SD atlas has the name, the halved SD frame (or, at 3x, the dense frame only)."""
    if SCALE != 1.0:
        os.makedirs(DENSE, exist_ok=True)
        image.save(os.path.join(DENSE, name + ".png"))
        return
    image.save(os.path.join(HD, name + ".png"))
    sd_path = os.path.join(SD, name + ".png")
    if os.path.exists(sd_path):
        size = Image.open(sd_path).size
        T.resize(image, size).save(sd_path)
    written.append(name)


def size_of(name):
    width, height = Image.open(os.path.join(HD, name + ".png")).size
    return round(width * SCALE), round(height * SCALE)


def fit_bottom(image, width, height):
    """Scaled to fit, centred sideways and standing on the bottom edge (a muzzle flash grows up from the barrel)."""
    image = T.trim(image)
    scale = min(width / image.width, height / image.height)
    size = (max(1, round(image.width * scale)), max(1, round(image.height * scale)))
    canvas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    canvas.alpha_composite(T.resize(image, size), ((width - size[0]) // 2, height - size[1]))
    return canvas


def strip_stub(image):
    """Drops the grey barrel tip at the foot of a generated muzzle flash: the game draws the real weapon."""
    array = np.array(image).astype(np.float32)
    height = array.shape[0]
    rgb = array[..., :3] / 255.0
    luma = rgb @ np.array([0.299, 0.587, 0.114], np.float32)
    chroma = rgb.max(-1) - rgb.min(-1)
    stub = (luma < 0.5) & (chroma < 0.28)
    stub[: int(height * 0.6)] = False
    array[stub, 3] = 0
    return T.trim(Image.fromarray(array.astype(np.uint8), "RGBA"))


def column_segments(mask, y0, y1, gap):
    columns = np.where(mask[y0:y1].sum(0) > 0)[0]
    out, start, previous = [], columns[0], columns[0]
    for x in columns[1:]:
        if x - previous > gap:
            out.append((start, previous + 1))
            start = x
        previous = x
    out.append((start, previous + 1))
    return out


def frames_in_row(image, y0, y1, gap, minimum=6):
    mask = np.array(image.getchannel("A")) > T.OPAQUE
    pieces = []
    for x0, x1 in column_segments(mask, y0, y1, gap):
        if x1 - x0 >= minimum:
            pieces.append(T.trim(image.crop((x0, y0, x1, y1))))
    return pieces


def blend(a, b, t):
    """Premultiplied cross-fade of two same-size frames."""
    fa, fb = np.array(a).astype(np.float32), np.array(b).astype(np.float32)
    pa = fa[..., :3] * fa[..., 3:] / 255.0
    pb = fb[..., :3] * fb[..., 3:] / 255.0
    alpha = fa[..., 3:] * (1 - t) + fb[..., 3:] * t
    color = (pa * (1 - t) + pb * t) / np.maximum(alpha / 255.0, 0.004)
    return Image.fromarray(np.dstack([np.clip(color, 0, 255), alpha]).astype(np.uint8), "RGBA")


def decals():
    image = sheet("decals")
    cut = {}
    out = os.path.join(ROOT, "new_art", "decals")
    labels_rows = slice_decals_sheet.slice_rows(image)
    cut.update(labels_rows)
    for name in ("bonus_ammo", "bonus_coin", "bonus_rapid_fire", "bonus_repair", "bonus_shield"):
        save(name, T.fit(cut[name], *size_of(name)))
    save("crate", T.fit(cut["supply_crate"], *size_of("crate")))
    save("fuel_barrel", T.fit(cut["fuel_barrel"], *size_of("fuel_barrel")))
    save("lamp", T.fit(cut["lamp"], *size_of("lamp")))
    save("lamp_glow", T.fit(cut["lamp_glow_white"], *size_of("lamp_glow")))
    # Damage overlays go over a hull: only the dark crack lines are kept (the sheet's pale glow would paint light patches).
    for index, name in enumerate(("damage_cracks_1", "damage_cracks_2", "damage_cracks_3"), 1):
        save(name, T.fit(dark_only(cut[name]), *size_of(name)))
    save("damage_dirt", T.fit(cut["damage_dirt_2"], *size_of("damage_dirt")))
    save("damage_hole", T.fit(biggest_blob(cut["damage_shot_up_2"]), *size_of("damage_hole")))
    save("smoke_soot", T.fit(cut["smoke_soot"], *size_of("smoke_soot")))
    save("smoke_puff", T.fit(cut["smoke_puff"], *size_of("smoke_puff")))
    save("smoke_wisp", T.fit(cut["smoke_wisp_1"], *size_of("smoke_wisp")))
    for index in (1, 2, 3):
        save("dust_puff_%d" % index, T.fit(cut["dust_puff_%d" % index], *size_of("dust_puff_%d" % index)))


def dark_only(image):
    """Keeps the dark pixels (the cracks) and drops the light glow around them."""
    array = np.array(image).astype(np.float32)
    luma = array[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32) / 255.0
    array[..., 3] *= np.clip((0.62 - luma) / 0.3, 0.0, 1.0)
    return Image.fromarray(array.astype(np.uint8), "RGBA")


def biggest_blob(image):
    mask = np.array(image.getchannel("A")) > T.OPAQUE
    labels, count = ndi.label(ndi.binary_dilation(mask, iterations=2))
    sizes = ndi.sum(mask, labels, range(1, count + 1))
    index = int(np.argmax(sizes)) + 1
    box = ndi.find_objects(labels)[index - 1]
    return T.trim(image.crop((box[1].start, box[0].start, box[1].stop, box[0].stop)))


def animations():
    image = sheet("animations")
    # the explosion: six pictures stretched over the ten frames by cross-fading neighbours
    big = [T.fit(f, round(64 * SCALE), round(64 * SCALE)) for f in frames_in_row(image, 70, 206, 6)]
    count = len(big)
    for index in range(10):
        position = index * (count - 1) / 9.0
        low = int(position)
        high = min(count - 1, low + 1)
        save("boom%d" % (index + 1), blend(big[low], big[high], position - low))
    muzzles = frames_in_row(image, 444, 536, 1, 20)
    print("muzzle pictures", len(muzzles))
    groups = [muzzles[0:4], muzzles[4:8], muzzles[8:11], muzzles[11:14], muzzles[14:17], muzzles[17:20]]
    targets = {"cannon": 0, "mg": 1, "flak": 2, "shotgun": 2, "ricochet": 3, "mortar": 4, "flash": 5}
    for name, group in targets.items():
        pictures = groups[group]
        chosen = [pictures[0], pictures[1], pictures[-1]] if len(pictures) > 3 else pictures
        for index, picture in enumerate(chosen, 1):
            width, height = size_of("muzzle_%s_%d" % (name, index))
            save("muzzle_%s_%d" % (name, index), fit_bottom(strip_stub(picture), width, height))
    # hit effects: five groups of four frames, each frame in an equal slot of its group
    for name, (x0, x1) in (("armor", (14, 148)), ("brick", (214, 408)), ("stone", (416, 612)), ("wood", (618, 814)), ("edge", (820, 1016))):
        slot = (x1 - x0) / 4.0
        pictures = [T.trim(image.crop((round(x0 + slot * k), 664, round(x0 + slot * (k + 1)), 712))) for k in range(4)]
        for index, picture in enumerate((pictures[0], pictures[1], pictures[3]), 1):
            save("hit_%s_%d" % (name, index), T.fit(picture, *size_of("hit_%s_%d" % (name, index))))


def particles():
    image = sheet("particles")
    mask = np.array(image.getchannel("A")) > T.OPAQUE
    rows = [r for r in rows_of(mask) if r[1] - r[0] > 40]
    grid = []
    for y0, y1 in rows:
        grid.append(frames_in_row(image, y0, y1, 10, 20))
    print("particle rows", [len(r) for r in grid])
    for index in (1, 2, 3, 4):
        save("mine_smoke_%d" % index, T.fit(grid[1][index], *size_of("mine_smoke_%d" % index)))


def rows_of(mask):
    rows = mask.sum(1) > 0
    out, start = [], None
    for y, value in enumerate(rows):
        if value and start is None:
            start = y
        if not value and start is not None:
            out.append((start, y))
            start = None
    return out


for SCALE in (1.5, 1.0):
    decals()
    animations()
    particles()
print("written", len(written), "frames")
