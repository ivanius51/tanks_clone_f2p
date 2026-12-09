"""UI to tune the grounding (shadows) of the big decor objects, with a live preview.

Run: python tools/decor_shadow_tool.py
Pick an object by name on the left, move the sliders, "Save" writes reference_assets/decor_shadow_overrides.json
(keyed by object name, so every tileset using that name follows) and regenerates configs/levels/background.json.
The preview is a Python approximation of DecorLayer.cpp; check the final look in the game (--part=decor_grid).
"""
import json
import math
import os
import subprocess
import sys
import tkinter as tk
from tkinter import ttk

import cv2
import numpy as np
from PIL import Image, ImageTk

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "art_hd")
CONFIG = os.path.join(HERE, "..", "..", "TanksClone", "Resources", "configs", "levels", "background.json")
OVERRIDES = os.path.join(HERE, "..", "decor_shadow_overrides.json")
PREVIEW_WIDTH = 420  # sprite width on screen, pixels

# key, label, min, max, default
PARAMS = [
    ("cast_scale", "cast shadow strength", 0.0, 3.0, 1.0),
    ("cast_squash", "cast shadow height", 0.1, 1.5, 0.5),
    ("cast_shift", "cast shadow shift (- = left)", -0.5, 0.5, 0.0),
    ("cast_lift", "cast shadow lift (up into object)", -0.2, 0.5, 0.0),
    ("cast_rotation", "cast shadow rotation (deg, counterclockwise)", -45.0, 45.0, 0.0),
    ("contact_scale", "contact strength", 0.0, 4.0, 1.0),
    ("contact_width", "contact width", 0.6, 1.8, 1.04),
    ("contact_squash", "contact height", 0.3, 4.0, 1.0),
    ("contact_lift", "contact lift (up into object)", -0.1, 0.4, 0.0),
    ("bed", "soft dark bed under the object", 0.0, 1.0, 0.0),
    ("sink", "sink into the ground", 0.0, 0.2, 0.0),
]


def sprite_path(frame):
    if "/" in frame:
        tileset, name = frame.split("/")
        return os.path.join(ART, "tilesets", tileset, name + ".png")
    return os.path.join(ART, "decor_common", frame + ".png")


def load_rgba(path):
    return cv2.cvtColor(cv2.imread(path, cv2.IMREAD_UNCHANGED), cv2.COLOR_BGRA2RGBA)


def warp(image, scale_x, scale_y, skew_deg, rotation_deg, pivot, target):
    """Cocos node transform about `pivot` (x, y in image pixels, y down), placed so the pivot lands on `target`."""
    shear = math.tan(math.radians(skew_deg))
    scale = np.array([[scale_x, 0, 0], [0, scale_y, 0], [0, 0, 1]], dtype=np.float64)
    skew = np.array([[1, -shear, 0], [0, 1, 0], [0, 0, 1]], dtype=np.float64)  # y is down here: top moves right for positive skew
    angle = math.radians(rotation_deg)  # counterclockwise on screen
    rotate = np.array([[math.cos(angle), math.sin(angle), 0], [-math.sin(angle), math.cos(angle), 0], [0, 0, 1]], dtype=np.float64)
    move = np.array([[1, 0, target[0]], [0, 1, target[1]], [0, 0, 1]], dtype=np.float64)
    back = np.array([[1, 0, -pivot[0]], [0, 1, -pivot[1]], [0, 0, 1]], dtype=np.float64)
    matrix = move @ rotate @ skew @ scale @ back
    return matrix[:2]


def blend(canvas, layer_alpha, color, opacity):
    alpha = (layer_alpha.astype(np.float32) / 255.0 * min(1.0, opacity))[..., None]
    canvas[..., :3] = canvas[..., :3] * (1 - alpha) + np.array(color, dtype=np.float32) * alpha


def render(frame, tileset, grounding, item, ground_image):
    sprite = load_rgba(sprite_path(frame))
    h, w = sprite.shape[:2]
    scale = PREVIEW_WIDTH / w
    margin = 120
    size = (int(w * scale) + 2 * margin, int(h * scale) + 2 * margin)
    canvas = cv2.resize(np.tile(ground_image, (4, 4, 1)), size).astype(np.float32)[..., :3]
    foot = (size[0] / 2, margin + h * scale - h * scale * item.get("sink", 0.0))
    squash = grounding.get("squash", 0.8)
    color = grounding.get("shadow_color", [24, 14, 8])
    if "shadow_color" in item:
        color = item["shadow_color"]
    base = sprite_path(frame)[:-4]
    sh = cv2.imread(base + "_sh.png", cv2.IMREAD_UNCHANGED)
    sc = cv2.imread(base + "_sc.png", cv2.IMREAD_UNCHANGED)
    if sh is None or sc is None:
        sh = sc = cv2.cvtColor(sprite, cv2.COLOR_RGBA2BGRA)
    sh_alpha = sh[..., 3]
    sc_alpha = sc[..., 3]
    pad = (sh.shape[1] - w) / 2.0

    def layer(alpha, contact, scale_x, scale_y, skew, offset_y, offset_x, rotation, opacity):
        bottom = pad * (0.22 if contact else 1.0)
        pivot = (alpha.shape[1] / 2.0, alpha.shape[0] - bottom)
        target = (foot[0] + offset_x * scale, foot[1] - offset_y * scale)
        matrix = warp(alpha, scale_x * scale, scale_y * scale, skew, rotation, pivot, target)
        moved = cv2.warpAffine(alpha, matrix, size, flags=cv2.INTER_LINEAR, borderValue=0)
        blend(canvas, moved, color, opacity)

    cast_squash = item.get("cast_squash", grounding.get("cast_squash", 0.5))
    layer(sh_alpha, False, 1.0, cast_squash * squash, grounding.get("cast_skew", 18.0),
          h * squash * (item.get("cast_lift", 0.0) - 0.07), item.get("cast_shift", 0.0) * w, item.get("cast_rotation", 0.0),
          grounding.get("cast", 0.2) * item.get("cast_scale", 1.0) * 1.5 * 1.4)
    for step, weight in enumerate((0.5, 0.3, 0.18, 0.1)):
        layer(sc_alpha, True, item.get("contact_width", 1.04), squash * item.get("contact_squash", 1.0), 0.0,
              h * squash * (0.06 + item.get("contact_lift", 0.0) - 0.035 * step), 0.0, 0.0,
              grounding.get("contact", 0.45) * item.get("contact_scale", 1.0) * weight * 1.4)
    if item.get("bed", 0) > 0:
        ellipse = np.zeros((64, 64), np.uint8)
        cv2.ellipse(ellipse, (32, 32), (20, 20), 0, 0, 360, 255, -1)
        ellipse = cv2.GaussianBlur(ellipse, (0, 0), 6)
        bed_width = w * scale * 1.15
        mat = np.array([[bed_width / 64, 0, foot[0] - bed_width / 2], [0, bed_width * 0.3 / 64, foot[1] - bed_width * 0.3 / 2 - bed_width * 0.03]], dtype=np.float64)
        blend(canvas, cv2.warpAffine(ellipse, mat, size, borderValue=0), color, item["bed"])
    sprite_scaled = cv2.resize(sprite, (int(w * scale), int(h * scale)), interpolation=cv2.INTER_AREA)
    alpha = (sprite_scaled[..., 3:4].astype(np.float32) / 255.0)
    x0, y0 = margin, int(foot[1] - sprite_scaled.shape[0])
    region = canvas[y0:y0 + sprite_scaled.shape[0], x0:x0 + sprite_scaled.shape[1]]
    region[:] = region * (1 - alpha) + sprite_scaled[..., :3] * alpha
    return Image.fromarray(np.clip(canvas, 0, 255).astype(np.uint8))


class Tool(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Decor shadow tool")
        self.config_data = json.load(open(CONFIG, encoding="utf-8"))["decor"]
        self.overrides = json.load(open(OVERRIDES, encoding="utf-8")) if os.path.exists(OVERRIDES) else {}
        self.names = sorted({it["name"] for ts in self.config_data.values() for it in ts["items"] if it.get("name")})
        self.vars = {}
        self.photo = None

        left = ttk.Frame(self)
        left.pack(side="left", fill="y", padx=6, pady=6)
        ttk.Label(left, text="Object").pack(anchor="w")
        self.listbox = tk.Listbox(left, height=28, exportselection=False)
        self.listbox.pack(fill="y", expand=True)
        for name in self.names:
            self.listbox.insert("end", name)
        self.listbox.bind("<<ListboxSelect>>", lambda _e: self.select())
        ttk.Label(left, text="Tileset").pack(anchor="w", pady=(8, 0))
        self.tileset = ttk.Combobox(left, values=["field", "dirt", "desert", "snow", "city"], state="readonly", width=12)
        self.tileset.set("field")
        self.tileset.pack(anchor="w")
        self.tileset.bind("<<ComboboxSelected>>", lambda _e: self.select())
        ttk.Label(left, text="Variant").pack(anchor="w", pady=(8, 0))
        self.variant = ttk.Combobox(left, values=[], state="readonly", width=22)
        self.variant.pack(anchor="w")
        self.variant.bind("<<ComboboxSelected>>", lambda _e: self.refresh())

        middle = ttk.Frame(self)
        middle.pack(side="left", padx=6, pady=6)
        self.canvas = tk.Label(middle)
        self.canvas.pack()
        buttons = ttk.Frame(middle)
        buttons.pack(fill="x", pady=6)
        ttk.Button(buttons, text="Save + regenerate JSON", command=self.save).pack(side="left")
        ttk.Button(buttons, text="Reset object to defaults", command=self.reset).pack(side="left", padx=6)
        self.status = ttk.Label(middle, text="")
        self.status.pack(anchor="w")

        right = ttk.Frame(self)
        right.pack(side="left", fill="y", padx=6, pady=6)
        for key, label, low, high, _default in PARAMS:
            ttk.Label(right, text=label).pack(anchor="w")
            var = tk.DoubleVar(value=0.0)
            self.vars[key] = var
            row = ttk.Frame(right)
            row.pack(fill="x")
            scale = tk.Scale(row, variable=var, from_=low, to=high, resolution=0.01, orient="horizontal", length=300, command=lambda _v: self.refresh())
            scale.pack(side="left")
        self.listbox.selection_set(0)
        self.select()

    def items_of(self, name):
        found = []
        for tileset, data in self.config_data.items():
            for item in data["items"]:
                if item.get("name") == name:
                    found.append((tileset, item))
        return found

    def select(self):
        selection = self.listbox.curselection()
        if not selection:
            return
        self.name = self.names[selection[0]]
        found = self.items_of(self.name)
        # variants: every frame of this name used by the chosen tileset (own frame and the shared one)
        variants = [it["frame"] for ts, it in found if ts == self.tileset.get()]
        if not variants:
            variants = [found[0][1]["frame"]]
            self.tileset.set(found[0][0])
        self.variant["values"] = variants
        self.variant.set(variants[0])
        item = found[0][1]
        for key, _label, _low, _high, default in PARAMS:
            self.vars[key].set(item.get(key, default if key != "cast_squash" else self.grounding()["cast_squash"]))
        self.refresh()

    def grounding(self):
        return self.config_data[self.tileset.get()]["grounding"]

    def current_item(self):
        return {key: var.get() for key, var in self.vars.items()}

    def refresh(self):
        try:
            ground = load_rgba(os.path.join(ART, "tilesets", self.tileset.get(), "ground_1.png"))[..., :3]
            image = render(self.variant.get(), self.tileset.get(), self.grounding(), self.current_item(), ground)
        except Exception as error:  # a missing sprite should not kill the tool
            self.status.config(text="preview failed: %s" % error)
            return
        self.photo = ImageTk.PhotoImage(image)
        self.canvas.config(image=self.photo)
        self.status.config(text="%s - %s (preview approximates the game)" % (self.name, self.variant.get()))

    def save(self):
        self.overrides[self.name] = {key: round(float(var.get()), 3) for key, var in self.vars.items()}  # every key: a 0 must beat the default of the generator
        json.dump(self.overrides, open(OVERRIDES, "w", encoding="utf-8"), indent="\t", sort_keys=True)
        subprocess.run([sys.executable, os.path.join(HERE, "decor_config.py")], check=True, capture_output=True)
        self.config_data = json.load(open(CONFIG, encoding="utf-8"))["decor"]
        self.status.config(text="saved %s into decor_shadow_overrides.json and regenerated background.json" % self.name)

    def reset(self):
        self.overrides.pop(self.name, None)
        json.dump(self.overrides, open(OVERRIDES, "w", encoding="utf-8"), indent="\t", sort_keys=True)
        subprocess.run([sys.executable, os.path.join(HERE, "decor_config.py")], check=True, capture_output=True)
        self.config_data = json.load(open(CONFIG, encoding="utf-8"))["decor"]
        self.select()


if __name__ == "__main__":
    Tool().mainloop()
