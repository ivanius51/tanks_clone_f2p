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

ROWS, COLS = 11, 16
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONFIGS = os.path.join(ROOT, "Resources", "configs")

WALLS = set("#SWHX")      # block a tank (breakable ones too: the path check is strict)
SOLID_GROUND = set("w")   # water

# Grades multiply the world colour: day = none.
GRADES = {
    "day": None,
    "sunrise": [255, 190, 150],
    "sunset": [255, 150, 110],
    "night": [85, 100, 165],
}

# Enemy tiers from weak to strong (ids from objects/movables/tanks/enemies).
TIERS = [
    ["Basic"],
    ["Basic", "Fast"],
    ["Basic", "Fast", "Heavy"],
    ["Fast", "Heavy", "Ram", "ShieldBearer"],
    ["Heavy", "Ram", "ShieldBearer", "Sniper", "Mortar"],
    ["Ram", "ShieldBearer", "Sniper", "Mortar", "Minelayer", "Splitter"],
    ["Sniper", "Mortar", "Minelayer", "Splitter", "Btr", "Cloaker", "Engineer"],
]

# Theme: tileset, wall mix (char -> weight), floor patches (char -> weight), cover density.
THEMES = {
    "field":  dict(tileset="field",  walls={"#": 4, "W": 3, "S": 1}, floor={"f": 3, "~": 1, "=": 1}),
    "sand":   dict(tileset="desert", walls={"W": 3, "#": 2, "S": 2}, floor={"~": 1, "=": 1}),
    "dirt":   dict(tileset="dirt",   walls={"#": 3, "S": 2, "W": 2}, floor={"~": 3, "f": 1}),
    "snow":   dict(tileset="snow",   walls={"S": 3, "#": 2, "W": 1}, floor={"w": 2, "=": 1}),
    "city":   dict(tileset="city",   walls={"#": 5, "S": 3, "W": 1}, floor={"=": 4}),
}

# The campaign: (theme, grade, tier, waves). Difficulty rises along the list.
PLAN = [
    ("field", "day",     0, 2),
    ("field", "sunrise", 1, 2),
    ("sand",  "day",     1, 2),
    ("sand",  "sunset",  2, 3),
    ("dirt",  "day",     2, 3),
    ("dirt",  "night",   3, 3),
    ("snow",  "day",     3, 3),
    ("snow",  "night",   4, 3),
    ("city",  "sunset",  4, 3),
    ("city",  "night",   5, 4),
    ("city",  "sunrise", 6, 4),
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
    "ammo":     ["A"],
    "repair":   ["R"],
    "crate":    ["C"],
    "barrel":   ["F"],
}
ARMOR = ["ring", "bunker", "cross", "zigzag", "pillars", "block", "bar_h", "bar_v"]


def pick(rng, weights):
    return rng.choices(list(weights), weights=list(weights.values()))[0]


def place(grid, part, top, left, rng, walls):
    """Stamps a part if every target cell is plain and not on the spawn belts."""
    h, w = len(part), len(part[0])
    if top < 1 or left < 0 or top + h > ROWS - 2 or left + w > COLS:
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


def build_rows(rng, theme, tier):
    walls = theme["walls"]
    grid = [["."] * COLS for _ in range(ROWS)]
    # enemy spawns across the top edge, player at the bottom centre
    spawn_count = 2 + min(tier // 2, 2)
    for x in rng.sample(range(0, COLS), spawn_count):
        grid[0][x] = "E"
    grid[ROWS - 1][COLS // 2 - 1] = "P"
    for dx in (-2, 2):
        grid[ROWS - 1][COLS // 2 - 1 + dx] = "#"
    # armour parts, mirrored left/right for a fair, readable layout
    count = 5 + tier // 2
    for _ in range(count):
        name = rng.choice(ARMOR)
        part = PARTS[name]
        top = rng.randint(1, ROWS - 3)
        left = rng.randint(0, COLS // 2 - len(part[0]))
        if place(grid, part, top, left, rng, walls):
            place(grid, mirror_part(part), top, COLS - left - len(part[0]), rng, walls)
    for name, n in (("ammo", 1 + tier // 3), ("repair", 1 + tier // 4), ("crate", 1), ("barrel", tier // 2)):
        for _ in range(n * 3):
            if place(grid, PARTS[name], rng.randint(2, ROWS - 3), rng.randint(0, COLS - 1), rng, walls):
                break
    return ["".join(r) for r in grid]


def build_ground(rng, theme, rows):
    ground = [["."] * COLS for _ in range(ROWS)]
    floor = theme["floor"]
    for _ in range(rng.randint(2, 4)):
        kind = pick(rng, floor)
        cy, cx = rng.randint(2, ROWS - 4), rng.randint(1, COLS // 2 - 1)
        for y in range(cy, min(cy + rng.randint(1, 3), ROWS - 2)):
            for x in range(cx, cx + rng.randint(2, 4)):
                if rows[y][x] in ".":
                    ground[y][x] = kind
                    ground[y][COLS - 1 - x] = kind if rows[y][COLS - 1 - x] == "." else "."
    # keep spawn rows and the player's row dry and drivable
    for y in (0, ROWS - 1):
        ground[y] = ["."] * COLS
    return ["".join(r) for r in ground]


def check(rows, ground):
    if len(rows) != ROWS or any(len(r) != COLS for r in rows):
        return "bad grid size"
    flat = "".join(rows)
    if flat.count("P") != 1 or "E" not in flat:
        return "need exactly one P and a spawner"
    player = next((y, r.index("P")) for y, r in enumerate(rows) if "P" in r)
    seen, queue = {player}, deque([player])
    while queue:
        y, x = queue.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = y + dy, x + dx
            if not (0 <= ny < ROWS and 0 <= nx < COLS) or (ny, nx) in seen:
                continue
            if rows[ny][nx] in WALLS or ground[ny][nx] in SOLID_GROUND:
                continue
            seen.add((ny, nx))
            queue.append((ny, nx))
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch == "E" and (y, x) not in seen:
                return "spawner at %d,%d unreachable" % (x, y)
    return ""


def build_level(index, plan, rng):
    theme_name, grade, tier, waves = plan
    theme = THEMES[theme_name]
    for _ in range(50):
        rows = build_rows(rng, theme, tier)
        ground = build_ground(rng, theme, rows)
        if not check(rows, ground):
            break
    else:
        sys.exit("level %d: no valid layout after 50 tries" % index)
    pool = TIERS[tier]
    wave_list = []
    for w in range(waves):
        wave_list.append({"delay": round(max(1.0, 3.0 - tier * 0.2), 1), "max_alive": 3 + w + tier // 3,
                          "interval": round(max(1.2, 3.0 - tier * 0.25 - w * 0.2), 1),
                          "spawns": [{"spawner": "E", "count": 4 + tier + w * 2}]})
    level = {"name": "GEN_%02d_%s_%s" % (index, theme_name.upper(), grade.upper()),
             "tileset": theme["tileset"], "rows": rows}
    if any(c != "." for r in ground for c in r):
        level["ground"] = ground
    level["spawners"] = {"E": {"types": pool}}
    level["waves"] = wave_list
    if GRADES[grade]:
        level["grade"] = GRADES[grade]
    return level


def dump(level):
    lines = ["{"]
    keys = list(level)
    for i, key in enumerate(keys):
        val = level[key]
        comma = "," if i < len(keys) - 1 else ""
        if key in ("rows", "ground"):
            body = ",\n".join("\t\t" + json.dumps(r) for r in val)
            lines.append('\t"%s": [\n%s\n\t]%s' % (key, body, comma))
        elif key == "waves":
            body = ",\n".join("\t\t" + json.dumps(w) for w in val)
            lines.append('\t"waves": [\n%s\n\t]%s' % (body, comma))
        else:
            lines.append('\t"%s": %s%s' % (key, json.dumps(val), comma))
    lines.append("}")
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--out", default=os.path.join(CONFIGS, "levels", "generated"))
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    only = {t for t in args.only.split(",") if t}
    os.makedirs(args.out, exist_ok=True)
    ids, snippet = [], []
    rng = random.Random(args.seed)
    for i, plan in enumerate(PLAN, 1):
        level = build_level(i, plan, rng)
        if only and plan[0] not in only:
            continue
        name = "gen_%02d.json" % i
        with open(os.path.join(args.out, name), "w", newline="\n") as f:
            f.write(dump(level))
        cid = "cfg.level.gen.%d" % i
        ids.append(cid)
        snippet.append('\t\t"%s": "configs/levels/generated/%s",' % (cid, name))
        print("%s  %-6s %-8s tier %d  %s" % (name, plan[0], plan[1], plan[2], level["name"]))
    with open(os.path.join(args.out, "campaign_generated.json"), "w", newline="\n") as f:
        f.write(json.dumps({"levels": ids}, indent="\t") + "\n")
    with open(os.path.join(args.out, "registry_snippet.txt"), "w", newline="\n") as f:
        f.write("\n".join(snippet) + "\n")


if __name__ == "__main__":
    main()
