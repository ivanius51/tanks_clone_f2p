"""Builds the HD player tank frames (art_hd/player) from the generated white-base tank art.

Sources: the generated tank sheet (reference_assets/tank Generated_Image_*.png, parts cut out of it by blob) and
"<hatch folder>/1..6.webp" (six turret frames on a magenta background, hatch open to closed).
All resizing is alpha-correct (sheet_tools.resize), so the parts have no light halo.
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
SHEETS = sys.argv[2] if len(sys.argv) > 2 else ROOT  # the folder with the generated sheets
# the blobs of the sheet, in the order the labelling finds them (top to bottom, left to right within a row)
HULLS = {1: "clean", 2: "dirty", 3: "scratched", 8: "cracked", 4: "shot_up", 5: "dented", 6: "camouflage", 7: "scorched", 26: "base_plain"}
TRACKS = {20: "track_01", 21: "track_02", 22: "track_03", 23: "track_04", 18: "track_05", 19: "track_06", 24: "track_07", 25: "track_08"}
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


def fit(picture, box, source_box=None):
    """The picture (cropped to source_box, or to its opaque part) scaled into box on a 48x58 canvas."""
    picture = picture.crop(source_box or picture.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox())
    width, height = box[2] - box[0], box[3] - box[1]
    canvas = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
    canvas.alpha_composite(sheet_tools.resize(picture, (width, height)), (box[0], box[1]))
    return canvas


def load(folder, name):
    return PARTS[name if folder != "hull" else name]


def save(name, image):
    sheet_tools.defringe(image).save(os.path.join(PLAYER, "player_tank_%s.png" % name))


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
    whole = Image.new("RGBA", CANVAS, (0, 0, 0, 0))
    for name in ("track_left_1", "track_right_1", "hull", "turret"):
        whole.alpha_composite(Image.open(os.path.join(PLAYER, "player_tank_%s.png" % name)).convert("RGBA"))
    whole.save(os.path.join(PLAYER, "player_tank.png"))


main()
