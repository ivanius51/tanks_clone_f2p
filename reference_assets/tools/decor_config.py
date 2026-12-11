"""Writes the "decor" section of configs/levels/background.json: which decor sprites each tileset uses, how often, how big.

Frames come from decor_atlas.py: neutral ones in the shared atlas (c_<set>_<kind><NN>, tinted per tileset) and the seasonal ones
in the tileset atlas (<tileset>/decor_<kind><NN>). Edit the tables below and run: py -3 decor_config.py
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from decor_atlas import COMMON, SETS  # noqa: E402
from ground_from_ref import SETS as CLASSES  # noqa: E402

CONFIG = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "TanksClone", "Resources", "configs", "levels", "background.json")

MOOD = {"dirt": 0.14, "field": 0.14, "desert": 0.10, "snow": 0.07, "city": 0.12}
TINT = {"dirt": [225, 205, 185], "field": [230, 240, 225], "desert": [255, 235, 200], "snow": [235, 245, 255], "city": [255, 255, 255]}
DENSITY = {  # ground clusters per open cell, wall feet chance, big per open cell, big spacing in cells
    "dirt": (0.35, 0.9, 0.3, 3), "field": (0.4, 1.0, 0.3, 3), "desert": (0.35, 0.5, 0.3, 3),
    "snow": (0.4, 0.5, 0.3, 3), "city": (0.4, 0.6, 0.3, 3),
}
# small kind -> (size in tiles, weight, upright, also at wall feet)
SMALL = {
    "flatgrass": (0.34, 6, False, False),  # rosettes seen from above: lie on the ground like a decal, turned freely
    "leaf": (0.15, 1, False, False), "twig": (0.20, 1, False, False), "nut": (0.10, 1, False, False), "shroom": (0.13, 1, True, False),
    "grass": (0.34, 20, True, True), "flower": (0.085, 9, True, True), "stone": (0.12, 5, False, False), "mud": (0.45, 0, False, False),
    "decal": (0.42, 0, False, False), "cone": (0.14, 1, False, False), "bone": (0.18, 1, False, False), "cactus": (0.30, 2, True, False),
    "icicle": (0.20, 1, False, False), "scrap": (0.16, 1, False, False), "glass": (0.12, 1, False, False), "bark": (0.2, 1, False, False),
}
# the shared atlas: indices that suit every tileset, with a size in tiles and a weight (low outside the city)
OUTDOOR_SMALL = {("dirt", 7): (0.36, 2), ("dirt", 8): (0.36, 2), ("dirt", 9): (0.32, 1), ("dirt", 10): (0.30, 3), ("dirt", 11): (0.30, 3), ("dirt", 12): (0.30, 2), ("dirt", 19): (0.32, 1)}
OUTDOOR_BIG = {("dirt", 0): (1.0, 2), ("dirt", 2): (1.15, 2), ("dirt", 3): (1.2, 1), ("dirt", 9): (1.3, 1), ("dirt", 10): (1.1, 1), ("dirt", 11): (0.9, 1)}
CITY_SMALL = {i: 0.3 for i in (0, 1, 2, 3, 7, 8, 9, 14, 15, 16, 19)}
CITY_SMALL.update({4: 0.15, 5: 0.15, 6: 0.17, 17: 0.2, 18: 0.28})
CITY_BIG = {0: 1.0, 1: 1.2, 2: 1.1, 3: 1.2, 6: 1.1, 7: 1.2, 9: 0.9, 10: 1.0, 11: 1.1}
CITY_ELSEWHERE_SMALL = (14, 15, 16)
CITY_ELSEWHERE_BIG = (6, 7)
# seasonal big objects: (size, weight, upright) by tileset and cut index; everything not listed is a rock or a pile (free turning)
BIG_UPRIGHT = {"dirt": (4, 5, 6, 7, 8), "field": (4, 5, 6, 7, 8), "desert": (4, 5, 6, 7, 8), "snow": (4, 5, 6, 7), "city": (4, 5)}
BIG_SCALE = 0.67  # big objects were about 2.4 tanks wide on the map; a tank is 0.75 tile
BIG_SIZE = 1.4 * BIG_SCALE
SMALL_SCALE = 0.45  # sizes in the tables are for the tile-baked look; the world sprites are drawn larger


CONTACT = {"field": 0.45, "dirt": 0.45, "city": 0.45, "desert": 0.42, "snow": 0.5}  # opacity of the contact shadow: lighter on sand and snow
LOG_SHADOW = {"cast_squash": 0.9, "cast_shift": -0.1, "cast_rotation": 10.0, "cast_scale": 1.4, "contact_scale": 2.2, "contact_width": 1.1, "contact_squash": 2.2, "contact_lift": 0.06, "sink": 0.03}
PILE_SHADOW = {"cast_squash": 0.6, "cast_shift": -0.05, "cast_lift": 0.12, "cast_scale": 1.3, "contact_scale": 2.0, "contact_width": 1.35, "contact_squash": 2.4, "contact_lift": 0.12, "bed": 0.4}
AIRY_SHADOW = {"contact_scale": 0.5, "cast_scale": 0.9, "bed": 0.2, "shadow_color": [110, 84, 58]}
# how strongly the ground patches (smudges) show and the tint they get: on snow they read as dirty smoke at full strength
PATCH_OPACITY = {"snow": 0.38, "desert": 0.55}
PATCH_COLOR = {"snow": [170, 190, 225]}
SHADOW_COLOR = {"snow": [62, 76, 104], "desert": [100, 74, 48]}  # cool slate on snow, muted taupe on sand; dark brown elsewhere


# readable names of the big objects, written into the JSON as "name" (checked against the --part=decor_grid sheets)
NAME_BY_FRAME = {
    "c_dirt_big00": "rock", "c_dirt_big02": "rocks", "c_dirt_big03": "rock slab", "c_dirt_big09": "log", "c_dirt_big10": "branch pile", "c_dirt_big11": "brick pile",
    "c_city_big00": "concrete chunk", "c_city_big01": "concrete rubble", "c_city_big02": "concrete slab", "c_city_big03": "broken concrete",
    "c_city_big06": "plank stack", "c_city_big07": "beam", "c_city_big09": "brick scrap", "c_city_big10": "wire tangle", "c_city_big11": "stone curb",
    "field/decor_big00": "grey boulder", "field/decor_big01": "mossy boulder", "field/decor_big02": "rocks", "field/decor_big03": "rock slab",
    "field/decor_big04": "bush", "field/decor_big05": "flowering bush", "field/decor_big06": "round bush", "field/decor_big07": "tall grass", "field/decor_big08": "fern",
    "dirt/decor_big01": "mossy boulder", "dirt/decor_big04": "orange bush", "dirt/decor_big05": "red bush", "dirt/decor_big06": "yellow bush", "dirt/decor_big07": "dry grass", "dirt/decor_big08": "fern",
    "desert/decor_big00": "sandstone boulder", "desert/decor_big01": "layered rock", "desert/decor_big02": "sandstone rocks", "desert/decor_big03": "sandstone slab",
    "desert/decor_big04": "thorny bush", "desert/decor_big05": "tumbleweed", "desert/decor_big06": "agave", "desert/decor_big07": "dry grass", "desert/decor_big08": "cactus",
    "snow/decor_big00": "snow rock", "snow/decor_big01": "ice block", "snow/decor_big02": "snowy rocks", "snow/decor_big03": "snow slab",
    "snow/decor_big04": "snowy bush", "snow/decor_big05": "bare bush", "snow/decor_big06": "fir", "snow/decor_big07": "snow grass", "snow/decor_big08": "snow mound",
    "city/decor_big04": "weedy bush", "city/decor_big05": "grass clump", "city/decor_big08": "brick pile",
}
for _tileset in ("field", "dirt", "desert", "snow", "city"):
    for _index, _name in ((9, "log"), (10, "branch pile"), (11, "brick pile")):
        NAME_BY_FRAME.setdefault("%s/decor_big%02d" % (_tileset, _index), _name)

# hand tuned grounding per object name, edited by decor_shadow_tool.py; wins over the defaults below
OVERRIDES_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "decor_shadow_overrides.json")


META_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "decor_shadow_meta.json")
SHADOW_META = json.load(open(META_FILE, encoding="utf-8")) if os.path.exists(META_FILE) else {}


def load_overrides():
    return json.load(open(OVERRIDES_FILE, encoding="utf-8")) if os.path.exists(OVERRIDES_FILE) else {}


def grounding_extra(tileset, index, common=False):
    """Per-shape grounding of a big object: logs and piles of twigs need other shadows than a boulder."""
    if index == 9 and (not common or tileset == "dirt"):
        return LOG_SHADOW
    if index == 10 and (not common or tileset == "dirt"):
        return PILE_SHADOW
    if not common and tileset == "desert" and index in (4, 5):
        return AIRY_SHADOW
    if not common and tileset == "snow" and index in (0, 7):
        return {"contact_scale": 1.3}
    return {}
  # a log lies along a diagonal: its shadow is the same shape, shifted down-right, not a flat strip
FLAT_GRASS = {("field", 14): "flatgrass", ("city", 12): "flatgrass", ("city", 11): "flatgrass"}
UNDER = {"field": "field/decor_small00"}  # grass a flower head grows from


def entry(frame, group, size, weight, upright, tinted, under=None, **extra):
    result = {"frame": frame, "group": group, "size": round(size, 2), "weight": weight, "upright": upright, "tinted": tinted}
    if under:
        result["under"] = under
        result["lift"] = 0.06  # a flower head stands up on its stalk instead of lying on the leaves
    if group == "big" and frame in SHADOW_META:
        # where the object stands, measured from its sprite by decor_atlas.py: the game projects the live shadow from it
        meta = SHADOW_META[frame]
        result["shadow"] = {key: meta[key] for key in sorted(meta)}
    if group == "big" and frame in NAME_BY_FRAME:
        result["name"] = NAME_BY_FRAME[frame]
        extra = dict(extra, **load_overrides().get(NAME_BY_FRAME[frame], {}))
    result.update({key: value for key, value in extra.items() if value})
    return result


def build(tileset):
    items = []
    for (src, index), (size, weight) in OUTDOOR_SMALL.items():
        items.append(entry("c_%s_small%02d" % (src, index), "ground", size * SMALL_SCALE, weight, False, True))
    for (src, index), (size, weight) in OUTDOOR_BIG.items():
        items.append(entry("c_%s_big%02d" % (src, index), "big", size * BIG_SCALE, weight, False, True, prep="%s/decor_bare" % tileset, **grounding_extra(src, index, True)))
    for index, size in CITY_SMALL.items():
        if tileset == "city" or index in CITY_ELSEWHERE_SMALL:
            items.append(entry("c_city_small%02d" % index, "ground", size * SMALL_SCALE, 3 if tileset == "city" else 1, False, True))
    for index, size in CITY_BIG.items():
        if tileset == "city" or index in CITY_ELSEWHERE_BIG:
            items.append(entry("c_city_big%02d" % index, "big", size, 2 if tileset == "city" else 1, False, True, prep="%s/decor_bare" % tileset))
    table = CLASSES[tileset][0]
    for index in range(20):
        if (tileset, "small", index) in COMMON or index not in table:
            continue
        kind = FLAT_GRASS.get((tileset, index), table[index][0])
        size, weight, upright, feet = SMALL[kind]
        frame = "%s/decor_small%02d" % (tileset, index)
        under = UNDER.get(tileset) if kind == "flower" else None
        lush = "%s/decor_lush" % tileset if kind in ("grass", "flatgrass", "flower") else None
        items.append(entry(frame, "ground", size, weight, upright, False, under, prep=lush, companion=kind == "flower"))
        if feet:
            items.append(entry(frame, "feet", size * 0.9, weight, upright, False, under))
    for index in range(12):
        if (tileset, "big", index) in COMMON:
            continue
        items.append(entry("%s/decor_big%02d" % (tileset, index), "big", BIG_SIZE, 2, index in BIG_UPRIGHT[tileset], False, prep="%s/decor_bare" % tileset, **grounding_extra(tileset, index)))
    for index in range(3):
        items.append(entry("%s/decor_patch%02d" % (tileset, index), "patch", 2.2, 1, False, False))
    items.append(entry("%s/decor_lush" % tileset, "prep", 1.0, 1, False, False))
    items.append(entry("%s/decor_bare" % tileset, "prep", 1.9, 1, False, False))
    dropped = set(load_overrides().get("_drop", []))  # frames the review page marked as drop
    items = [item for item in items if item["weight"] > 0 and item["frame"] not in dropped]
    ground, feet, big, spacing = DENSITY[tileset]
    return {"tint": TINT[tileset], "ground_per_cell": ground, "feet_per_wall": feet, "big_per_cell": big, "patch_per_cell": 0.03, "mood_amount": MOOD[tileset], "big_spacing": spacing, "grounding": {"squash": 0.8, "shadow_color": SHADOW_COLOR.get(tileset, [24, 14, 8]), "contact": CONTACT[tileset], "contact_height": 0.2, "cast": 0.20, "cast_squash": 0.5, "cast_skew": 18.0, "small_darken": 0.13, "patch_opacity": PATCH_OPACITY.get(tileset, 0.67), "patch_color": PATCH_COLOR.get(tileset, [255, 255, 255])}, "items": items}


def collapse(match):
    return "[" + ", ".join(v.strip() for v in match.group(1).split(",") if v.strip()) + "]"


def main():
    data = json.load(open(CONFIG, encoding="utf-8"))
    data["decor"] = {tileset: build(tileset) for tileset in SETS}
    text = json.dumps(data, indent="\t")
    # one line per decor item keeps the file readable
    import re
    text = re.sub(r"\{\s+\"frame\": (.*?),\s+\"group\": (.*?),\s+\"size\": (.*?),\s+\"weight\": (.*?),\s+\"upright\": (.*?),\s+\"tinted\": (.*?)\s+\}",
                  r'{ "frame": \1, "group": \2, "size": \3, "weight": \4, "upright": \5, "tinted": \6 }', text)
    text = re.sub(r"\"tint\": \[\s+(\d+),\s+(\d+),\s+(\d+)\s+\]", r'"tint": [\1, \2, \3]', text)
    text = re.sub(r"\[\s*([\d.,\s]+?)\s*\]", collapse, text)
    open(CONFIG, "w", encoding="utf-8", newline="\n").write(text + "\n")
    print({tileset: len(data["decor"][tileset]["items"]) for tileset in SETS})


main()
