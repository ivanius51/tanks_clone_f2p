"""Live shadow tool for the big decor objects: python tools/decor_shadow_tool.py

Pick a tileset and an object, move a slider and the projected shadow (shadow_project.py: the sprite as a 2.5D height field thrown on the
ground along the light, camera tilted 39 degrees like the walls) is re-baked and redrawn at once, on that tileset's ground, next to a wall
block with the same light. "Save params" writes reference_assets/decor_shadow_params.json (keyed by frame), "Load" reads it again,
"Export to game frames" runs decor_atlas.py + pack_atlases.py which bake the _pj frames the game draws under the sprite.
--headless <dir> renders a few preview pictures instead of opening the window (used for screenshots).
"""
import json
import os
import subprocess
import sys
import threading

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import shadow_project as sp  # noqa: E402

ART = os.path.join(HERE, "..", "art_hd")
CONFIG = os.path.join(HERE, "..", "..", "TanksClone", "Resources", "configs", "levels", "background.json")
TILESETS = ["field", "dirt", "desert", "snow", "city"]
TILE = 64  # one game tile in preview pixels at zoom 1
SHADOW_COLOR = {"snow": (62, 76, 104), "desert": (100, 74, 48)}
SQUASH = 0.8

# key, label, low, high, step
SLIDERS = [
    ("height", "height (x half thickness)", 0.0, 3.0, 0.02),
    ("azimuth", "light azimuth", -180.0, 180.0, 1.0),
    ("elevation", "light elevation", 8.0, 85.0, 1.0),
    ("blur", "cast blur", 0.0, 0.06, 0.001),
    ("cast", "cast opacity", 0.0, 1.0, 0.01),
    ("ao", "contact AO strength", 0.0, 1.0, 0.01),
    ("ao_radius", "contact AO radius", 0.0, 0.12, 0.002),
    ("ao_height", "contact AO height", 0.02, 1.0, 0.01),
    ("sink", "sink", 0.0, 0.15, 0.002),
]


def load_rgba(path):
    return cv2.cvtColor(cv2.imread(path, cv2.IMREAD_UNCHANGED), cv2.COLOR_BGRA2RGBA)


def sprite_path(frame):
    if "/" in frame:
        tileset, name = frame.split("/")
        return os.path.join(ART, "tilesets", tileset, name + ".png")
    return os.path.join(ART, "decor_common", frame + ".png")


def big_items(config, tileset):
    return [(i.get("name") or i["frame"], i["frame"], i["size"]) for i in config[tileset]["items"] if i["group"] == "big"]


def wall_block(zoom):
    """A 2x1 tile wall block at the game's tilt: textured top and front face, RGBA, drawn like the wall reference."""
    top = cv2.imread(os.path.join(HERE, "..", "art_ref", "walls", "brick_top.png"))
    front = cv2.imread(os.path.join(HERE, "..", "art_ref", "walls", "brick_front.png"))
    width = int(2 * TILE * zoom)
    top_h = int(TILE * zoom * np.sin(np.radians(39)) * 1.0)
    front_h = int(TILE * zoom * 0.8 * np.cos(np.radians(39)))
    img = np.zeros((top_h + front_h, width, 4), np.uint8)
    img[:top_h, :, :3] = cv2.cvtColor(cv2.resize(top, (width, top_h)), cv2.COLOR_BGR2RGB)
    img[top_h:, :, :3] = (cv2.cvtColor(cv2.resize(front, (width, front_h)), cv2.COLOR_BGR2RGB) * 0.8).astype(np.uint8)
    img[..., 3] = 255
    return img


def composite(canvas, picture, x, y, tint=None, opacity=1.0):
    """Draws an RGBA picture on an RGB float canvas at (x, y) (top left); a tint turns the picture into a flat shadow colour."""
    h, w = picture.shape[:2]
    x0, y0 = max(0, x), max(0, y)
    x1, y1 = min(canvas.shape[1], x + w), min(canvas.shape[0], y + h)
    if x1 <= x0 or y1 <= y0:
        return
    part = picture[y0 - y:y1 - y, x0 - x:x1 - x]
    alpha = part[..., 3:4].astype(np.float32) / 255.0 * opacity
    color = np.array(tint, np.float32) if tint is not None else part[..., :3].astype(np.float32)
    region = canvas[y0:y1, x0:x1]
    region[:] = region * (1 - alpha) + color * alpha


def draw_overlay(canvas, small, left, bottom):
    """Diagnostic view: yellow line = height of the opaque pixels in the middle, yellow dot = ground centre, cyan dots/red line = where the object touches the ground."""
    h, w = small.shape[:2]
    top = bottom - h
    alpha = small[..., 3] > 96
    cx = left + w // 2
    column = np.nonzero(alpha[:, w // 2])[0]  # the height is measured on opaque pixels: lowest to highest in the middle column
    if column.size:
        cv2.line(canvas, (cx, top + int(column[-1])), (cx, top + int(column[0])), (255, 200, 0), 3)
    weights = np.zeros(alpha.shape, np.float32)
    for column in range(w):
        rows = np.nonzero(alpha[:, column])[0]
        if rows.size:
            lowest = rows[-1]
            band = rows[rows >= lowest - max(2, int(rows.size * 0.3))]
            weights[band, column] = small[band, column, 3] / 255.0
    if weights.sum() > 0:
        ys, xs = np.mgrid[0:h, 0:w]
        gx, gy = (xs * weights).sum() / weights.sum(), (ys * weights).sum() / weights.sum()
        cv2.circle(canvas, (int(left + gx), int(top + gy)), 5, (255, 220, 0), -1)
    points = []
    for column in range(0, w, max(1, w // 8)):
        rows = np.nonzero(alpha[:, column])[0]
        if rows.size:
            points.append((left + column, top + int(rows[-1])))
    for a, b in zip(points, points[1:]):
        cv2.line(canvas, a, b, (255, 60, 60), 2)
    for point in points:
        cv2.circle(canvas, point, 4, (0, 230, 230), -1)


def render_scene(tileset, frame, size, params, zoom=1, with_wall=True, squash=SQUASH, overlay=False):
    """Returns a PIL-ready RGB array: the object with its projected shadow on the ground, and a wall block beside it."""
    sprite = load_rgba(sprite_path(frame))
    h, w = sprite.shape[:2]
    scale = size * TILE * zoom / w
    small = cv2.resize(sprite, (max(1, int(w * scale)), max(1, int(h * scale * squash))), interpolation=cv2.INTER_AREA)
    # bake at the displayed size: the squashed picture is what the game shows, the projection is made on the unsquashed one and squashed with it
    shadow = sp.bake(sprite, params)
    shadow = cv2.resize(shadow, (max(1, int(shadow.shape[1] * scale)), max(1, int(shadow.shape[0] * scale * squash))), interpolation=cv2.INTER_AREA)
    ground = cv2.imread(os.path.join(ART, "tilesets", tileset, "ground_1.png"))
    ground = cv2.cvtColor(ground, cv2.COLOR_BGR2RGB)
    gh, gw = ground.shape[:2]
    margin = int(TILE * zoom * 0.7)
    wall = wall_block(zoom) if with_wall else None
    canvas_w = shadow.shape[1] + margin + (wall.shape[1] + 2 * margin if wall is not None else 0)
    pad_bottom_px = int(round(h * sp.PAD_BOTTOM * scale * squash))
    canvas_h = max(shadow.shape[0] - pad_bottom_px, (wall.shape[0] if wall is not None else 0)) + int(margin * 0.3) + int(pad_bottom_px * 1.3) + int(TILE * zoom * 0.4)
    canvas = np.tile(ground, (canvas_h // gh + 1, canvas_w // gw + 1, 1))[:canvas_h, :canvas_w].astype(np.float32)
    color = SHADOW_COLOR.get(tileset, (24, 14, 8))
    base_y = canvas_h - int(pad_bottom_px * 1.3) - 6  # the foot line, room for the shadow below it
    pad_x = int(round(w * sp.PAD_X * scale))
    # position the shadow frame so that the sprite's base row lands on base_y and its centre on the left half
    sx = margin // 2
    sprite_left = sx + pad_x
    sprite_bottom = base_y
    top_pad = int(round(h * sp.PAD_TOP * scale * squash))
    composite(canvas, shadow, sx, sprite_bottom - (shadow.shape[0] - int(round(h * sp.PAD_BOTTOM * scale * squash))), color, 1.0)
    composite(canvas, small, sprite_left, sprite_bottom - small.shape[0])
    if wall is not None:
        wall_shadow = sp.bake(wall, {"profile": "box", "height": 0.4, "azimuth": params["azimuth"], "elevation": params["elevation"], "blur": params["blur"], "cast": params["cast"], "ao": params["ao"], "ao_radius": 0.02, "ao_height": 0.5})
        wx = sx + shadow.shape[1] + margin
        wall_pad_x = int(round(wall.shape[1] * sp.PAD_X))
        wall_pad_bottom = int(round(wall.shape[0] * sp.PAD_BOTTOM))
        wall_bottom = base_y
        composite(canvas, wall_shadow, wx - wall_pad_x + wall_pad_x - wall_pad_x, wall_bottom - (wall_shadow.shape[0] - wall_pad_bottom), color, 1.0)
        composite(canvas, wall, wx, wall_bottom - wall.shape[0])
    result = np.clip(canvas, 0, 255).astype(np.uint8)
    if overlay:
        draw_overlay(result, small, sprite_left, sprite_bottom)
        contours, _ = cv2.findContours((shadow[..., 3] > 70).astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
        cv2.drawContours(result, contours, -1, (180, 90, 255), 1, offset=(sx, sprite_bottom - (shadow.shape[0] - int(round(h * sp.PAD_BOTTOM * scale * squash)))))
        az = np.radians(params["azimuth"])
        start = (sprite_left + small.shape[1] // 2, sprite_bottom - small.shape[0] // 2)
        end = (int(start[0] + np.cos(az) * 60 * zoom), int(start[1] - np.sin(az) * np.sin(np.radians(params["tilt"])) * 60 * zoom))
        cv2.arrowedLine(result, start, end, (255, 255, 255), 2, tipLength=0.3)
    return result


def load_all():
    path = sp.PARAMS_FILE
    return json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}


def defaults_for(frame, tileset):
    index = int(frame[-2:]) if frame[-2:].isdigit() else 0
    return dict(sp.DEFAULTS, profile=sp.profile_for(index, tileset))


def run_gui():
    import tkinter as tk
    from tkinter import ttk

    from PIL import Image, ImageTk

    config = json.load(open(CONFIG, encoding="utf-8"))["decor"]
    saved = load_all()
    root = tk.Tk()
    root.title("Decor shadow tool")
    state = {"photo": None, "job": None, "frame": None}
    vars_ = {key: tk.DoubleVar() for key, *_ in SLIDERS}
    profile_var = tk.StringVar(value="dome")
    zoom_var = tk.IntVar(value=1)
    wall_var = tk.BooleanVar(value=True)
    overlay_var = tk.BooleanVar(value=False)
    status = tk.StringVar(value="")

    left = ttk.Frame(root)
    left.pack(side="left", fill="y", padx=6, pady=6)
    ttk.Label(left, text="Tileset").pack(anchor="w")
    tileset_box = ttk.Combobox(left, values=TILESETS, state="readonly", width=14)
    tileset_box.set("field")
    tileset_box.pack(anchor="w")
    ttk.Label(left, text="Object").pack(anchor="w", pady=(8, 0))
    objects = tk.Listbox(left, height=24, width=24, exportselection=False)
    objects.pack(fill="y", expand=True)

    middle = ttk.Frame(root)
    middle.pack(side="left", padx=6, pady=6)
    picture = tk.Label(middle)
    picture.pack()
    ttk.Label(middle, textvariable=status).pack(anchor="w")

    right = ttk.Frame(root)
    right.pack(side="left", fill="y", padx=6, pady=6)

    def current_params():
        params = {key: round(float(var.get()), 4) for key, var in vars_.items()}
        params["profile"] = profile_var.get()
        return params

    def redraw(*_):
        state["job"] = None
        if not state["frame"]:
            return
        tileset = tileset_box.get()
        image = render_scene(tileset, state["frame"], state["size"], dict(sp.DEFAULTS, **current_params()), zoom_var.get(), wall_var.get(), overlay=overlay_var.get())
        state["photo"] = ImageTk.PhotoImage(Image.fromarray(image))
        picture.config(image=state["photo"])

    def schedule(*_):
        if state["job"] is None:
            state["job"] = root.after(40, redraw)

    def fill_objects(*_):
        objects.delete(0, "end")
        state["items"] = big_items(config, tileset_box.get())
        for name, frame, _size in state["items"]:
            objects.insert("end", "%s   %s" % (name, frame.split("/")[-1]))
        objects.selection_set(0)
        pick()

    def pick(*_):
        selection = objects.curselection()
        if not selection:
            return
        name, frame, size = state["items"][selection[0]]
        state["frame"], state["size"] = frame, size
        params = dict(defaults_for(frame, tileset_box.get()), **saved.get(frame, {}))
        for key, var in vars_.items():
            var.set(params[key])
        profile_var.set(params["profile"])
        status.set("%s - %s" % (name, frame))
        redraw()

    ttk.Label(right, text="Profile").pack(anchor="w")
    profile_box = ttk.Combobox(right, textvariable=profile_var, values=["dome", "cylinder", "low", "tuft", "billboard"], state="readonly")
    profile_box.pack(anchor="w")
    profile_box.bind("<<ComboboxSelected>>", schedule)
    for key, label, low, high, step in SLIDERS:
        ttk.Label(right, text=label).pack(anchor="w")
        tk.Scale(right, variable=vars_[key], from_=low, to=high, resolution=step, orient="horizontal", length=300, command=schedule).pack()
    zoom_row = ttk.Frame(right)
    zoom_row.pack(anchor="w", pady=4)
    for z in (1, 2, 4):
        ttk.Radiobutton(zoom_row, text="%dx" % z, value=z, variable=zoom_var, command=redraw).pack(side="left")
    ttk.Checkbutton(zoom_row, text="wall", variable=wall_var, command=redraw).pack(side="left", padx=8)
    ttk.Checkbutton(zoom_row, text="overlay", variable=overlay_var, command=redraw).pack(side="left")

    def save_params():
        saved[state["frame"]] = current_params()
        json.dump(saved, open(sp.PARAMS_FILE, "w", encoding="utf-8"), indent="\t", sort_keys=True)
        status.set("saved %s into decor_shadow_params.json" % state["frame"])

    def load_params():
        saved.clear()
        saved.update(load_all())
        pick()

    def export():
        status.set("baking the _pj frames and packing atlases ...")

        def job():
            steps = [["decor_atlas.py"], ["pack_atlases.py"], ["pack_atlases.py", "--hd"]]
            for step in steps:
                subprocess.run([sys.executable, os.path.join(HERE, step[0])] + step[1:], check=True, capture_output=True, cwd=os.path.join(HERE, ".."))
            root.after(0, lambda: status.set("exported: _pj frames baked and packed (run the game / decor_grid to check)"))

        threading.Thread(target=job, daemon=True).start()

    buttons = ttk.Frame(right)
    buttons.pack(pady=6)
    ttk.Button(buttons, text="Save params", command=save_params).pack(side="left")
    ttk.Button(buttons, text="Load", command=load_params).pack(side="left", padx=4)
    ttk.Button(buttons, text="Export to game frames", command=export).pack(side="left")
    tileset_box.bind("<<ComboboxSelected>>", fill_objects)
    objects.bind("<<ListboxSelect>>", pick)
    fill_objects()
    root.mainloop()


def run_headless(folder):
    config = json.load(open(CONFIG, encoding="utf-8"))["decor"]
    os.makedirs(folder, exist_ok=True)
    saved = load_all()
    for tileset, wanted in (("field", ("log", "branch pile")), ("snow", ("snow rock", "snow grass", "fir")), ("desert", ("thorny bush",))):
        for name, frame, size in big_items(config, tileset):
            if name in wanted:
                params = dict(defaults_for(frame, tileset), **saved.get(frame, {}))
                for tag, flag in (("", False), ("_overlay", True)):
                    image = render_scene(tileset, frame, size, params, 2, True, overlay=flag)
                    cv2.imwrite(os.path.join(folder, "tool_%s_%s%s.png" % (tileset, name.replace(" ", "_"), tag)), cv2.cvtColor(image, cv2.COLOR_RGB2BGR))


if __name__ == "__main__":
    if "--headless" in sys.argv:
        run_headless(sys.argv[sys.argv.index("--headless") + 1])
    else:
        run_gui()
