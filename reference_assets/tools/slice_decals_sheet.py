"""Cuts a generated decal sheet (sprites with a caption under each) into one transparent PNG per sprite.

usage: python slice_decals_sheet.py <sheet.png> <out folder>
The captions are found as the thin bands under each sprite band; the names below follow the sheet's rows, left to right.
"""
import os
import sys

import numpy as np
from PIL import Image

NAMES = [
    "bonus_ammo bonus_coin bonus_rapid_fire bonus_repair bonus_shield bonus_star bonus_speed bonus_air_strike",
    "crate_air_strike supply_crate ammo_crate fuel_barrel fuel_barrel_damaged fuel_barrel_hazmat land_mine",
    "damage_cracks_1 damage_cracks_2 damage_cracks_3 damage_cracks_heavy damage_dirt_1 damage_dirt_2 damage_scratches_1 damage_scratches_2",
    "damage_shot_up_1 damage_shot_up_2 damage_shot_up_heavy damage_blast_hole_1 damage_blast_hole_2 damage_dents_1 damage_dents_2 damage_camouflage",
    "mark_tracks_1 mark_tracks_2 mark_tracks_skid mark_wheels mark_rubble_trail",
    "smoke_wisp_1 smoke_wisp_2 smoke_wisp_3 smoke_soot dust_puff_1 dust_puff_2 dust_puff_3 smoke_puff",
    "sand_spray pebble_shards brick_shards metal_shards sparks_1 sparks_2 sparks_3 fire_ember lamp lamp_glow_white lamp_glow_yellow",
]


def bands(mask):
    rows = mask.sum(1) > 0
    out, start = [], None
    for y, v in enumerate(rows):
        if v and start is None:
            start = y
        if not v and start is not None:
            out.append((start, y))
            start = None
    return out


def clusters(mask, gap):
    cols = np.where(mask.sum(0) > 0)[0]
    out = []
    start = prev = cols[0]
    for x in cols[1:]:
        if x - prev > gap:
            out.append((start, prev + 1))
            start = x
        prev = x
    out.append((start, prev + 1))
    return out


def slice_rows(sheet):
    """The pictures of the sheet by name: {name: RGBA image, trimmed}."""
    result = {}
    alpha = np.array(sheet)[:, :, 3] > 20
    found = bands(alpha)
    for index, names in enumerate(NAMES):
        names = names.split()
        top, bottom = found[index * 2]
        label_top, label_bottom = found[index * 2 + 1]
        labels = []
        for gap in (22, 18, 15, 12, 10, 8):
            labels = clusters(alpha[label_top:label_bottom], gap)
            if len(labels) == len(names):
                break
        if len(labels) != len(names):
            print("row", index + 1, "has", len(labels), "captions, expected", len(names))
            continue
        centers = [(a + b) // 2 for a, b in labels]
        edges = [0] + [(centers[i] + centers[i + 1]) // 2 for i in range(len(centers) - 1)] + [sheet.width]
        for k, name in enumerate(names):
            box = sheet.crop((edges[k], top, edges[k + 1], bottom))
            result[name] = box.crop(box.getbbox())
    return result


def main():
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    for name, box in slice_rows(Image.open(sys.argv[1]).convert("RGBA")).items():
        box.save(os.path.join(out, name + ".png"))
        print(name, box.size)


if __name__ == "__main__":
    main()
