#!/usr/bin/env python3
"""Generates a themed campaign: level JSONs from reusable map parts.

Usage: python tools/gen_campaign.py [--seed N] [--out DIR] [--only THEME,...]
Writes <out>/gen_<NN>.json (default Resources/configs/levels/generated), a campaign list
<out>/campaign_generated.json and registry_snippet.txt (cfg ids for resources/configs.json).
Every level is checked: 11x16 grid, one P, spawners, legend characters only,
a free path from P to every spawner (walls and water block).
"""
import argparse
import json
import os
import random
import sys
from collections import deque

SIZES = [(11,16),(14,20),(18,26),(24,34)]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the game project: where the finished resources go
GAME = os.path.join(os.path.dirname(ROOT), "TanksClone")
CONFIGS = os.path.join(GAME, "Resources", "configs")



def load_legend():
    """Reads which characters block a tank from the game's own legend, so the check never drifts from the game."""
    with open(os.path.join(CONFIGS, "levels", "legend.json"), encoding="utf-8") as f:
        legend = json.load(f)
    tiles, walls, solid_ground, props = set(), set(), set(), set()
    for entry in legend["tiles"]:
        chars = set(entry["tile"])
        tiles |= chars
        # breakable walls and props count as blocking: the guaranteed path never relies on shooting
        if entry["role"] == "wall" or entry.get("pass") in ("blocked", "breakable"):
            walls |= chars
    ground = set()
    for entry in legend["ground"]:
        ground.add(entry["tile"])
        if entry.get("blocks_movement"):
            solid_ground.add(entry["tile"])
    return tiles, ground, walls, solid_ground


LEGEND_TILES, LEGEND_GROUND, WALLS, SOLID_GROUND = load_legend()

# Grades multiply the world colour: day = none.
GRADES = {
    "day": None,
    "sunrise": [255, 190, 150],
    "sunset": [255, 150, 110],
    "night": [85, 100, 165],
    "spring": [235, 255, 225],
    "summer": [255, 240, 200],
    "autumn": [255, 200, 150],
    "winter": [190, 215, 255],
    "storm": [150, 160, 185],
}

# Sun position: azimuth counterclockwise from +X toward the light, elevation above the ground.
LIGHTS = {
    "spring": {"azimuth_deg": 60, "elevation_deg": 45},
    "summer": {"azimuth_deg": 100, "elevation_deg": 85},
    "autumn": {"azimuth_deg": 190, "elevation_deg": 22},
    "winter": {"azimuth_deg": 10, "elevation_deg": 14},
    "storm": {"azimuth_deg": 270, "elevation_deg": 30, "shadow_opacity": 0.25},
}

# Enemy tiers from weak to strong (ids from objects/movables/tanks/enemies).
BUILDS = [
    [{"types":["Basic"]}, {"types":["Basic","Fast"]}],
    [{"types":["Basic","Fast"]}, {"types":["Fast"], "total_scale":1.3}, {"types":["Basic","Minelayer"], "weights":{"Basic":4,"Minelayer":1}}],
    [{"types":["Basic","Fast","Heavy"]}, {"types":["Minelayer"], "total_scale":0.5}, {"types":["Heavy","Basic"], "weights":{"Heavy":1,"Basic":3}}],
    [{"types":["Fast","Heavy","Ram","ShieldBearer"]}, {"types":["Sniper"], "total_scale":0.4}, {"types":["Ram","Fast"], "total_scale":1.2}],
    [{"types":["Heavy","Ram","ShieldBearer","Sniper","Mortar"]}, {"types":["Mortar","ShieldBearer"], "total_scale":0.7}, {"types":["Minelayer","Splitter","Fast"]}],
    [{"types":["Ram","ShieldBearer","Sniper","Mortar","Minelayer","Splitter"]}, {"types":["Heavy","Btr"], "total_scale":0.6}, {"types":["Cloaker","Sniper","Engineer"]}],
    [{"types":["Heavy","Btr","Boss"], "weights":{"Heavy":4,"Btr":3,"Boss":1}, "total_scale":0.5}, {"types":["Sniper","Mortar","Cloaker","Engineer","Splitter"]}, {"types":["Heavy","ShieldBearer","Btr"], "total_scale":0.5}],
]

# Theme: tileset, wall mix (char -> weight), floor patches (char -> weight), cover density.
THEMES = {
    "field":  dict(tileset="field",  walls={"#": 4, "W": 3, "S": 1}, floor={"f": 3, "~": 1, "=": 1}),
    "sand":   dict(tileset="desert", walls={"W": 3, "#": 2, "S": 2}, floor={"~": 1, "=": 1}),
    "dirt":   dict(tileset="dirt",   walls={"#": 3, "S": 2, "W": 2}, floor={"~": 3, "f": 1}),
    "snow":   dict(tileset="snow",   walls={"S": 3, "#": 2, "W": 1}, floor={"w": 2, "=": 1}),
    "city":   dict(tileset="city",   walls={"#": 5, "S": 3, "W": 1}, floor={"=": 4}),
}

# The campaign: (theme, grade, tier, waves, size index). Difficulty rises along the list.
PLAN = [
    ("field", "day",     0, 2, 0),
    ("field", "sunrise", 1, 2, 0),
    ("sand",  "day",     1, 2, 0),
    ("sand",  "sunset",  2, 3, 1),
    ("dirt",  "day",     2, 3, 1),
    ("dirt",  "night",   3, 3, 2),
    ("snow",  "day",     3, 3, 2),
    ("snow",  "night",   4, 3, 3),
    ("city",  "sunset",  4, 3, 3),
    ("city",  "night",   5, 4, 3),
    ("city",  "sunrise", 6, 4, 3),
    ("field", "spring",  2, 3, 1),
    ("sand",  "summer",  3, 3, 2),
    ("dirt",  "autumn",  4, 3, 2),
    ("snow",  "winter",  5, 3, 3),
    ("city",  "storm",   6, 4, 3),
]

# Map parts, drawn as small blocks. '?' = a wall char picked from the theme.
PARTS = {
    "block":    ["??", "??"],
    "bar_h":    ["????"],
    "bar_v":    ["?", "?", "?"],
    "ring":     ["?????", "?...?", "?.A.?", "?...?", "??.??"],
    "bunker":   ["?????", "?...?", "??.??"],
    "cross":    [".?.", "???", ".?."],
    "zigzag":   ["??..", ".???", "...?"],
    "pillars":  ["?.?", "...", "?.?"],
    "wall_long": ["????????"],
    "wall_gap":  ["???.???"],
    "l_corner":  ["???", "?..", "?.."],
    "u_shape":   ["?...?", "?...?", "?????"],
    "diamond":   [".?.", "?.?", ".?."],
    "maze":      ["?.???", "?.?..", "?.?.?", "...?.", "???.?"],
    "plaza":     ["?...?", ".....", ".A.R.", ".....", "?...?"],
    "barricade": ["?.?.?.?"],
    "fort":      ["?????????", "?.......?", "?.??.??.?", "?.......?", "???...???"],
    "ammo":     ["A"],
    "repair":   ["R"],
    "crate":    ["C"],
    "barrel":   ["F"],
}
ARMOR = ["ring", "bunker", "cross", "zigzag", "pillars", "block", "bar_h", "bar_v",
         "wall_long", "wall_gap", "l_corner", "u_shape", "diamond", "maze", "barricade", "fort"]
BIG_PARTS = ["fort", "maze", "plaza", "u_shape", "wall_long"]

def pick(rng, weights):
    return rng.choices(list(weights), weights=list(weights.values()))[0]

def place(grid, part, top, left, rng, walls):
    """Stamps a part if every target cell is plain and not on the spawn belts."""
    h, w = len(part), len(part[0])
    if top < 1 or left < 0 or top + h > len(grid) - 2 or left + w > len(grid[0]):
        return False
    for y in range(h):
        for x in range(w):
            if part[y][x] != "." and grid[top + y][left + x] != ".":
                return False
    for y in range(h):
        for x in range(w):
            ch = part[y][x]
            if ch == ".":
                continue
            grid[top + y][left + x] = pick(rng, walls) if ch == "?" else ch
    return True

def mirror_part(part):
    return [row[::-1] for row in part]

def build_rows(rng, theme, tier, rows, cols):
    walls = theme["walls"]
    grid = [["."] * cols for _ in range(rows)]
    spawn_count = 2 + tier // 2 + (cols // 16 - 1)
    spawn_count = min(spawn_count, 6)
    for x in rng.sample(range(0, cols), spawn_count):
        grid[0][x] = "E"
    player_col = cols // 2 - 1
    grid[rows - 1][player_col] = "P"
    for dx in (-2, 2):
        grid[rows - 1][player_col + dx] = "#"
    count = (5 + tier // 2) * rows * cols // 176
    for _ in range(count):
        name = rng.choice(ARMOR)
        part = PARTS[name]
        top = rng.randint(1, rows - 3)
        left = rng.randint(0, cols // 2 - len(part[0]))
        if place(grid, part, top, left, rng, walls):
            place(grid, mirror_part(part), top, cols - left - len(part[0]), rng, walls)
    if rows * cols > 300:
        for _ in range(rows * cols // 150):
            part = PARTS[rng.choice(BIG_PARTS)]
            top = rng.randint(1, max(1, rows - len(part) - 2))
            left = rng.randint(0, max(0, cols // 2 - len(part[0])))
            if place(grid, part, top, left, rng, walls):
                place(grid, mirror_part(part), top, cols - left - len(part[0]), rng, walls)
    for name, n in (("ammo", 1 + tier // 3), ("repair", 1 + tier // 4), ("crate", 1), ("barrel", tier // 2)):
        for _ in range(n * max(1, rows * cols // 176)):
            if place(grid, PARTS[name], rng.randint(2, rows - 3), rng.randint(0, cols - 1), rng, walls):
                break
    return ["".join(r) for r in grid]

def build_ground(rng, theme, map_rows, rows, cols):
    ground = [["."] * cols for _ in range(rows)]
    floor = theme["floor"]
    patches = rng.randint(2, 4) * max(1, rows * cols // 176)
    for _ in range(patches):
        kind = pick(rng, floor)
        cy = rng.randint(2, max(2, rows - 4))
        cx = rng.randint(1, cols // 2 - 1)
        for y in range(cy, min(cy + rng.randint(1, 3), rows - 2)):
            for x in range(cx, cx + rng.randint(2, 4)):
                if map_rows[y][x] == ".":
                    ground[y][x] = kind
                    ground[y][cols - 1 - x] = kind if map_rows[y][cols - 1 - x] == "." else "."
    for y in (0, rows - 1):
        ground[y] = ["."] * cols
    return ["".join(r) for r in ground]

MIN_CONNECTED_SHARE = 0.9
REACH_TARGETS = "ERACF"


def reachable_cells(rows, ground, start):
    seen, queue = {start}, deque([start])
    while queue:
        y, x = queue.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if not (0 <= ny < len(rows) and 0 <= nx < len(rows[0])) or (ny, nx) in seen:
                continue
            if rows[ny][nx] in WALLS or ground[ny][nx] in SOLID_GROUND:
                continue
            seen.add((ny, nx))
            queue.append((ny, nx))
    return seen


def check(rows, ground):
    """Returns "" when the level is playable, else the reason."""
    if len(rows) != len(ground) or any(len(r) != len(rows[0]) or len(g) != len(rows[0]) for r, g in zip(rows, ground)):
        return "bad grid size"
    flat = "".join(rows)
    if flat.count("P") != 1 or "E" not in flat:
        return "need exactly one P and a spawner"
    unknown = set(flat) - LEGEND_TILES
    if unknown:
        return "tile not in legend: %s" % "".join(sorted(unknown))
    unknown = set("".join(ground)) - LEGEND_GROUND - {"."}
    if unknown:
        return "ground not in legend: %s" % "".join(sorted(unknown))
    player = next((y, r.index("P")) for y, r in enumerate(rows) if "P" in r)
    seen = reachable_cells(rows, ground, player)
    open_cells = 0
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch in WALLS or ground[y][x] in SOLID_GROUND:
                continue
            open_cells += 1
            if ch in REACH_TARGETS and (y, x) not in seen:
                return "%s at %d,%d unreachable" % (ch, x, y)
    if len(seen) < MIN_CONNECTED_SHARE * open_cells:
        return "sealed pockets: only %d of %d open cells connected" % (len(seen), open_cells)
    return ""


def build_level(index, plan, rng):
    theme_name, grade, tier, waves, size_idx = plan
    rows, cols = SIZES[size_idx]
    theme = THEMES[theme_name]
    for _ in range(50):
        rows_data = build_rows(rng, theme, tier, rows, cols)
        ground_data = build_ground(rng, theme, rows_data, rows, cols)
        if not check(rows_data, ground_data):
            break
    else:
        sys.exit("level %d: no valid layout after 50 tries" % index)
    build_index = rng.randrange(len(BUILDS[tier]))
    build = BUILDS[tier][build_index]
    types = [t for t in build["types"] for _ in range(build.get("weights", {}).get(t, 1))]
    scale_by_size = max(1, rows * cols // 176) ** 0.5
    total_scale = build.get("total_scale", 1.0)
    wave_list = []
    for w in range(waves):
        spawn_count = max(1, round((4 + tier + w * 2) * scale_by_size * total_scale))
        wave_list.append({"delay": round(max(1.0, 3.0 - tier * 0.2), 1), "max_alive": 3 + w + tier // 3 + (rows * cols // 300), "interval": round(max(1.2, 3.0 - tier * 0.25 - w * 0.2), 1), "spawns": [{"spawner": "E", "count": spawn_count}]})
    level = {"name": "GEN_%02d_%s_%s" % (index, theme_name.upper(), grade.upper()), "tileset": theme["tileset"], "rows": rows_data}
    if any(c != "." for r in ground_data for c in r):
        level["ground"] = ground_data
    level["spawners"] = {"E": {"enemies": types}}
    level["waves"] = wave_list
    if GRADES[grade]:
        level["grade"] = GRADES[grade]
    if grade in LIGHTS:
        level["light"] = LIGHTS[grade]
    level["gen_build"] = build_index
    return level

KNOWN_KEYS = ["name", "tileset", "rows", "ground", "spawners", "waves"]


def fmt(value):
    """One-line JSON in the editor's style: spaces inside braces, none inside brackets."""
    if isinstance(value, dict):
        return "{ " + ", ".join('"%s": %s' % (k, fmt(v)) for k, v in value.items()) + " }"
    if isinstance(value, list):
        return "[" + ", ".join(fmt(v) for v in value) + "]"
    return json.dumps(value)


def dump(level):
    """Writes a level exactly as the editor would save it (a unit test compares them)."""
    keys = [k for k in KNOWN_KEYS if k in level] + sorted(k for k in level if k not in KNOWN_KEYS)
    lines = ["{"]
    for i, key in enumerate(keys):
        val = level[key]
        comma = "," if i < len(keys) - 1 else ""
        if key in ("rows", "ground", "waves"):
            body = ",\n".join("\t\t" + fmt(r) for r in val)
            lines.append('\t"%s": [\n%s\n\t]%s' % (key, body, comma))
        else:
            lines.append('\t"%s": %s%s' % (key, fmt(val), comma))
    lines.append("}")
    return "\n".join(lines) + "\n"


STRINGS_DIR = os.path.join(CONFIGS, "strings")
THEME_TITLES = {"field": "Fields", "sand": "Sands", "dirt": "Dirt Roads", "snow": "Snow", "city": "City"}
GRADE_TITLES = {"day": "Day", "sunrise": "Sunrise", "sunset": "Sunset", "night": "Night", "spring": "Spring", "summer": "Summer", "autumn": "Autumn", "winter": "Winter", "storm": "Storm"}


def write_strings(levels):
    """Adds a name string for every generated level to each language file (English text until translated)."""
    lines = ['	"%s": "Level G%d: %s, %s",' % (lv["name"], i, THEME_TITLES[pl[0]], GRADE_TITLES[pl[1]])
             for i, (lv, pl) in enumerate(levels, 1)]
    for name in sorted(os.listdir(STRINGS_DIR)):
        if not name.endswith(".json") or name == "languages.json":
            continue
        path = os.path.join(STRINGS_DIR, name)
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read()
        nl = "\r\n" if "\r\n" in text else "\n"
        kept = [ln for ln in text.split(nl) if not ln.lstrip().startswith('"GEN_')]
        end = max(i for i, ln in enumerate(kept) if ln.strip() == "}")
        prev = end - 1
        while not kept[prev].strip():
            prev -= 1
        if not kept[prev].rstrip().endswith(","):
            kept[prev] = kept[prev].rstrip() + ","
        lines[-1] = lines[-1].rstrip(",")
        kept[end:end] = lines
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(nl.join(kept))
        lines[-1] += ","


CAMPAIGN_FILE = os.path.join(CONFIGS, "levels", "campaign.json")
GENERATED_PREFIX = "cfg.level.gen."


def update_campaign(generated_ids):
    """Keeps the hand-made campaign entries and replaces the generated tail."""
    with open(CAMPAIGN_FILE, encoding="utf-8") as f:
        levels = [lv for lv in json.load(f)["levels"] if not lv.startswith(GENERATED_PREFIX)]
    with open(CAMPAIGN_FILE, "w", newline="\n") as f:
        f.write(json.dumps({"levels": levels + generated_ids}, indent="\t") + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--out", default=os.path.join(CONFIGS, "levels", "generated"))
    ap.add_argument("--only", default="")
    ap.add_argument("--strings", action="store_true", help="also write level names into configs/strings/*.json")
    args = ap.parse_args()
    only = {t for t in args.only.split(",") if t}
    os.makedirs(args.out, exist_ok=True)
    ids, snippet, made = [], [], []
    rng = random.Random(args.seed)
    for i, plan in enumerate(PLAN, 1):
        level = build_level(i, plan, rng)
        if only and plan[0] not in only:
            continue
        made.append((level, plan))
        name = "gen_%02d.json" % i
        with open(os.path.join(args.out, name), "w", newline="\n") as f:
            f.write(dump(level))
        cid = "cfg.level.gen.%d" % i
        ids.append(cid)
        snippet.append('\t\t"%s": "configs/levels/generated/%s",' % (cid, name))
        print("%s  %-6s %-8s tier %d  %dx%d  build %d  %s" % (name, plan[0], plan[1], plan[2], len(level["rows"]), len(level["rows"][0]), level["gen_build"], level["name"]))
    if args.strings:
        write_strings(made)
    update_campaign(ids)
    with open(os.path.join(args.out, "registry_snippet.txt"), "w", newline="\n") as f:
        f.write("\n".join(snippet) + "\n")


if __name__ == "__main__":
    main()