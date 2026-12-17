"""Builds the player tank frames at 3x (art_hd3/player), HD 2x (art_hd/player) and SD (art/player) from the generated white-base tank art.

Sources: the generated tank sheet (reference_assets/tank Generated_Image_*.png, parts cut out of it by blob) and
"<hatch folder>/1..6.webp" (six turret frames on a magenta background, hatch open to closed).
All resizing is alpha-correct and keeps the black outline (sheet_tools.resize_inked): no light halo, no grey border.
Every part is fitted to the bounding box the old frame of the same name had, so the game's layout (tracks at the sides,
turret over the hull) does not change. Hatch frames share ONE transform, so they stay aligned with each other.

usage: python tools/import_new_tank_art.py <hatch folder> [folder with the generated sheets]
"""
import os
import sys

import glob

import numpy as np
from PIL import Image

import sheet_tools

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLAYER = os.path.join(ROOT, "art_hd", "player")
PLAYER_SD = os.path.join(ROOT, "art", "player")
PLAYER_DENSE = os.path.join(ROOT, "art_hd3", "player")  # 3x: packed into the dense HD atlas (pack_atlases.py)
# (folder, size against the 2x HD canvas, ink cover threshold): every set is cut from the source, so outlines stay black
SETS = ((PLAYER_DENSE, 1.5, 0.2), (PLAYER, 1.0, 0.2), (PLAYER_SD, 0.5, 0.3))
SHEETS = sys.argv[2] if len(sys.argv) > 2 else ROOT  # the folder with the generated sheets
# the blobs of the sheet, in the order the labelling finds them (top to bottom, left to right within a row)
HULLS = {1: "clean", 2: "dirty", 3: "scratched", 8: "cracked", 4: "shot_up", 5: "dented", 6: "camouflage", 7: "scorched", 26: "base_plain"}
TRACKS = {20: "track_01", 21: "track_02", 22: "track_03", 23: "track_04", 18: "track_05", 19: "track_06", 24: "track_07", 25: "track_08"}
WRECK = 27  # the burnt-out tank, with its smoke
TURRETS = {28: "turret_dome", 29: "turret_cannon", 33: "turret_quad", 31: "turret_heavy_hex", 32: "turret_twin", 35: "turret_mine_box", 30: "turret_ricochet_hex", 34: "turret_capped"}
PARTS = {}
CANVAS = (48, 58)
BOXES = {  # the old frames' bounding boxes (left, top, right, bottom)
    "hull": (10, 12, 38, 56),
    "track_left": (0, 8, 12, 58),
    "track_right": (36, 8, 48, 58),
    "turret": (11, 0, 38, 54),
    "turret_cannon": (11, 0, 38, 54),
    "turret_flak": (11, 8, 38, 54),
    "turret_heavy_cannon": (9, 0, 40, 57),
    "turret_machine_gun": (13, 6, 36, 51),
    "turret_mine": (11, 22, 38, 51),
    "turret_ricochet": (11, 0, 38, 54),
    "turret_shotgun": (11, 14, 38, 54),
    "wreck": (0, 8, 48, 58),
}
WEAPON_SOURCE = {  # old frame name -> the new turret picture
    "turret_flak": "turret_quad",
    "turret_heavy_cannon": "turret_heavy_hex",
    "turret_machine_gun": "turret_twin",
    "turret_mine": "turret_mine_box",
    "turret_ricochet": "turret_ricochet_hex",
    "turret_shotgun": "turret_capped",
}
TRACK_FRAMES = ["track_01", "track_02", "track_07", "track_08"]


def key_magenta(path):
    """The picture with its magenta background turned into transparency."""
    rgb = np.array(Image.open(path).convert("RGB")).astype(np.float32)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    magenta = np.minimum(r, b) - g
    alpha = 1.0 - np.clip((magenta - 40.0) / 140.0, 0.0, 1.0)
    safe = np.maximum(alpha, 0.04)[..., None]
    spill = (1.0 - alpha)[..., None] * np.array([255.0, 0.0, 255.0])
    color = np.clip((rgb - spill) / safe, 0, 255)
    return Image.fromarray(np.dstack([color, alpha * 255.0]).astype(np.uint8), "RGBA")


def read_parts():
    """Cuts every part of the sheet into PARTS, by name."""
    sheet = Image.open(glob.glob(os.path.join(SHEETS, "tank Generated_Image_*.png"))[0]).convert("RGBA")
    labels, _, objects = sheet_tools.components(sheet)
    for table in (HULLS, TRACKS, TURRETS):
        for index, name in table.items():
            PARTS[name if table is not HULLS else "hull_" + name] = sheet_tools.cut(sheet, labels, objects, index)
    PARTS["wreck"] = sheet_tools.cut(sheet, labels, objects, WRECK)


def fit_shape(picture, box):
    """The box shrunk to the picture's shape (centred, bottom-aligned), so the picture is not stretched."""
    picture = sheet_tools.trim(picture)
    width, height = box[2] - box[0], box[3] - box[1]
    scale = min(width / picture.width, height / picture.height)
    w, h = round(picture.width * scale), round(picture.height * scale)
    left = box[0] + (width - w) // 2
    return (left, box[3] - h, left + w, box[3])


def fit(picture, box, source_box=None):
    """One frame per SETS entry: the picture (cropped to source_box, or to its opaque part) scaled into the box (given on
    the 2x 48x58 canvas) on that set's canvas."""
    picture = picture.crop(source_box or picture.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())
    frames = []
    for _, scale, cover in SETS:
        left, top = int(box[0] * scale), int(box[1] * scale)
        width, height = max(1, int((box[2] - box[0]) * scale)), max(1, int((box[3] - box[1]) * scale))
        canvas = Image.new("RGBA", (round(CANVAS[0] * scale), round(CANVAS[1] * scale)), (0, 0, 0, 0))
        canvas.alpha_composite(sheet_tools.resize_inked(picture, (width, height), cover=cover), (left, top))
        frames.append(canvas)
    return frames


def load(folder, name):
    return PARTS[name if folder != "hull" else name]


def save(name, frames):
    for (folder, _, _), image in zip(SETS, frames):
        os.makedirs(folder, exist_ok=True)
        image.save(os.path.join(folder, "player_tank_%s.png" % name))


def main():
    hatch_folder = sys.argv[1]
    read_parts()
    hull = fit(load("hull", "hull_clean"), BOXES["hull"])
    save("hull", hull)
    for index in range(1, 9):
        save("anim_%d" % index, hull)
    for index, name in enumerate(TRACK_FRAMES, 1):
        track = load("tracks", name)
        save("track_left_%d" % index, fit(track, BOXES["track_left"]))
        save("track_right_%d" % index, fit(track.transpose(Image.FLIP_LEFT_RIGHT), BOXES["track_right"]))
    save("wreck", fit(load("wreck", "wreck"), fit_shape(load("wreck", "wreck"), BOXES["wreck"])))
    for name, source in WEAPON_SOURCE.items():
        save(name, fit(load("turret", source), BOXES[name]))
    # The hatch frames: one box for all six (the union of their opaque parts), so nothing moves between frames.
    frames = [key_magenta(os.path.join(hatch_folder, "%d.webp" % number)) for number in range(1, 7)]
    boxes = [frame.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox() for frame in frames]
    union = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
    print("hatch frames cropped to", union)
    for number, frame in enumerate(frames, 1):
        save("turret_hatch_%d" % number, fit(frame, BOXES["turret"], union))
    # the player's default weapon is the cannon: it wears the same dome, so the hatch pictures fit it
    save("turret", fit(frames[-1], BOXES["turret"], union))
    save("turret_cannon", fit(frames[-1], BOXES["turret_cannon"], union))
    # The whole tank: tracks, hull, turret
    for folder, _, _ in SETS:
        whole = None
        for name in ("track_left_1", "track_right_1", "hull", "turret"):
            part = Image.open(os.path.join(folder, "player_tank_%s.png" % name)).convert("RGBA")
            whole = whole or Image.new("RGBA", part.size, (0, 0, 0, 0))
            whole.alpha_composite(part)
        whole.save(os.path.join(folder, "player_tank.png"))


if __name__ == "__main__":
    main()
