"""Rebuilds the 13 enemy tanks (art_hd3/enemies, art_hd/enemies, art/enemies) from the generated white-base tank sheet.

Every enemy keeps its old canvas and part boxes (read from its old frames), so layout, tracks and turret placement do not
change. The new hull gets the enemy's colour baked in (multiply on the white base, like the player's recolour shader), the
turret is picked per enemy type, tracks stay grey, the wreck is the sheet's burnt tank. Ram's plough and the shield
bearer's shield are not in the sheet: those pixels are kept from the old hull frame.

usage: python tools/import_enemy_art.py [folder with the generated sheets]
"""
import glob
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import import_new_tank_art as N  # noqa: E402
import sheet_tools as T  # noqa: E402

ROOT = N.ROOT
SETS = (("art_hd3", 1.5, 0.2), ("art_hd", 1.0, 0.2), ("art", 0.5, 0.3))
TURRET = {"Basic": "turret_cannon", "Boss": "turret_quad", "Btr": "turret_twin", "Cloaker": "turret_ricochet_hex", "Engineer": "turret_capped",
          "Fast": "turret_dome", "Heavy": "turret_heavy_hex", "Minelayer": "turret_mine_box", "Mortar": "turret_capped", "Ram": "turret_dome",
          "ShieldBearer": "turret_dome", "Sniper": "turret_cannon", "Splitter": "turret_ricochet_hex"}
EXTRAS_ABOVE = {"Ram": 12, "ShieldBearer": 12}  # rows of the old hull frame (2x) kept as they were: plough, shield


def bbox(image):
    return image.getchannel("A").point(lambda v: 255 if v > 20 else 0).getbbox()


def old_frames(name):
    """The old 2x frames of an enemy by part, with their boxes."""
    folder = os.path.join(ROOT, "art_hd", "enemies", name)
    prefix = os.path.basename(glob.glob(os.path.join(folder, "enemy_*_hull.png"))[0])[:-9]
    return folder, prefix


def tint(image, color):
    """The white-base picture times the enemy colour (ink stays dark), straight alpha."""
    array = np.array(image).astype(np.float32)
    luma = array[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32) / 255.0
    paint = np.clip(np.array(color, np.float32)[None, None, :] * (luma[..., None] / 0.8), 0, 255)
    mix = np.clip((luma[..., None] - 0.12) / 0.15, 0.0, 1.0)  # near-black ink is not painted
    array[..., :3] = array[..., :3] * (1 - mix) + paint * mix
    return Image.fromarray(array.astype(np.uint8), "RGBA")


def place(picture, box, canvas, scale, cover, source_box=None):
    picture = picture.crop(source_box or bbox(picture))
    left, top = int(box[0] * scale), int(box[1] * scale)
    width, height = max(1, int((box[2] - box[0]) * scale)), max(1, int((box[3] - box[1]) * scale))
    out = Image.new("RGBA", (round(canvas[0] * scale), round(canvas[1] * scale)), (0, 0, 0, 0))
    out.alpha_composite(T.resize_inked(picture, (width, height), cover=cover), (left, top))
    return out


def main():
    N.SHEETS = sys.argv[1] if len(sys.argv) > 1 else ROOT
    N.read_parts()
    wreck = N.PARTS["wreck"]
    for name in sorted(os.listdir(os.path.join(ROOT, "art_hd", "enemies"))):
        folder, prefix = old_frames(name)
        old = {part: Image.open(os.path.join(folder, "%s%s.png" % (prefix, part))).convert("RGBA") for part in ("", "_hull", "_turret", "_wreck", "_track_left_1", "_track_right_1")}
        canvas = old["_hull"].size
        hull_box, turret_box = bbox(old["_hull"]), bbox(old["_turret"])
        left_box, right_box, wreck_box = bbox(old["_track_left_1"]), bbox(old["_track_right_1"]), bbox(old["_wreck"])
        hull_array = np.array(old["_hull"]).astype(np.float32)
        solid = hull_array[..., 3] > 200
        color = np.clip(hull_array[solid][:, :3].mean(0) * 1.2, 0, 255)
        if name in EXTRAS_ABOVE:
            hull_box = (hull_box[0] + 8, EXTRAS_ABOVE[name], hull_box[2] - 8, hull_box[3])
        hull_picture = tint(N.PARTS["hull_clean"], color)
        turret_picture = tint(N.PARTS[TURRET[name]], color * 0.92)
        shape = N.fit_shape(wreck, wreck_box)
        for sub, scale, cover in SETS:
            target = os.path.join(ROOT, sub, "enemies", name)
            if not os.path.isdir(target):
                os.makedirs(target, exist_ok=True)
            wanted = set(os.listdir(target)) | ({"%s%s.png" % (prefix, s) for s in ("_hull", "_turret", "_wreck", "")})
            hull = place(hull_picture, hull_box, canvas, scale, cover)
            if name in EXTRAS_ABOVE:
                extra = old["_hull"].resize(hull.size, Image.BOX) if scale != 1.0 else old["_hull"].copy()
                rows = int(EXTRAS_ABOVE[name] * scale)
                keep = extra.copy()
                keep.paste((0, 0, 0, 0), (0, rows, keep.width, keep.height))
                hull = Image.alpha_composite(keep, hull)
            turret = place(turret_picture, turret_box, canvas, scale, cover)
            tracks = {}
            for number, frame in enumerate(N.TRACK_FRAMES, 1):
                track = N.PARTS[frame]
                tracks["_track_left_%d" % number] = place(track, left_box, canvas, scale, cover)
                tracks["_track_right_%d" % number] = place(track.transpose(Image.FLIP_LEFT_RIGHT), right_box, canvas, scale, cover)
            frames = {"_hull": hull, "_turret": turret, "_wreck": place(wreck, shape, canvas, scale, cover)}
            frames.update(tracks)
            for index in range(1, 9):
                frames["_anim_%d" % index] = hull
            whole = Image.new("RGBA", hull.size, (0, 0, 0, 0))
            for part in (tracks["_track_left_1"], tracks["_track_right_1"], hull, turret):
                whole.alpha_composite(part)
            frames[""] = whole
            for part, image in frames.items():
                file = "%s%s.png" % (prefix, part)
                if sub == "art" and file not in wanted:
                    continue
                image.save(os.path.join(target, file))
            print(name, sub, "colour", color.astype(int).tolist())


if __name__ == "__main__":
    main()
