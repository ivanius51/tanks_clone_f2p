"""Writes a normal map for every tank and wall sprite, for the sprite light shader (ROADMAP "Fake 3D", step 20).

The art is drawn in code, so the shape is known: a sprite's alpha is its silhouette. The height is a soft dome of that
silhouette (two blurs: a wide one for the body, a narrow one for the rim) plus a little of the sprite's own brightness
(panel lines and hatches read as relief). The normal is the slope of that height.

  art_hd/<atlas>/<name>.png  ->  art_hd_n/<atlas>/<name>.png      (HD set)
  art/<atlas>/<name>.png     ->  art_n/<atlas>/<name>.png         (SD set)

A normal map has the same size as its sprite: RGB = (nx, ny, nz) * 0.5 + 0.5, alpha = the sprite's alpha.
`pack_atlases.py --normals [--hd]` packs them into <atlas>_n.png beside each atlas, with the identical frame layout.
Tanks (player, enemies) and wall tiles get a relief; the other frames of those atlases (floors) get a flat map, so an
atlas and its normal atlas have the same frames and the same layout.

Usage: python tools/gen_normal_maps.py [--hd] [--check]
"""

import os
import sys

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HD = "--hd" in sys.argv
SOURCE = os.path.join(ROOT, "art_hd" if HD else "art")
TARGET = os.path.join(ROOT, "art_hd_n" if HD else "art_n")
ATLASES = ("player", "enemies", "tilesets")
WALL_PREFIX = "wall_"
BODY_BLUR_SHARE = 0.06   # of the sprite's longer side
RIM_BLUR_SHARE = 0.015
BODY_WEIGHT = 0.6
RIM_WEIGHT = 0.4
DETAIL_WEIGHT = 0.12
SLOPE_STRENGTH = 4.0     # in sprite widths: how steep the dome reads
ALPHA_FLOOR = 8
FLAT_NORMAL = (128, 128, 255)


def wanted(relative_folder, name):
    top = relative_folder.split("/")[0]
    if top not in ATLASES or not name.lower().endswith(".png"):
        return False
    return True


def is_relief(relative_folder, name):
    return relative_folder.split("/")[0] != "tilesets" or name.startswith(WALL_PREFIX)


def flat_map(image):
    alpha = np.asarray(image.convert("RGBA").getchannel("A"))
    colors = np.empty(alpha.shape + (3,), dtype=np.uint8)
    colors[:] = FLAT_NORMAL
    return Image.fromarray(np.dstack([colors, alpha]), "RGBA")


def height_of(image):
    rgba = image.convert("RGBA")
    longer = max(rgba.size)
    alpha = rgba.getchannel("A")
    body = np.asarray(alpha.filter(ImageFilter.GaussianBlur(max(1.0, longer * BODY_BLUR_SHARE))), dtype=np.float32) / 255.0
    rim = np.asarray(alpha.filter(ImageFilter.GaussianBlur(max(0.5, longer * RIM_BLUR_SHARE))), dtype=np.float32) / 255.0
    brightness = np.asarray(rgba.convert("L"), dtype=np.float32) / 255.0
    solid = (np.asarray(alpha, dtype=np.float32) / 255.0) > 0.0
    detail = (brightness - brightness[solid].mean()) if solid.any() else 0.0
    return (body * BODY_WEIGHT + rim * RIM_WEIGHT + detail * DETAIL_WEIGHT * solid), np.asarray(alpha)


def normal_map(image):
    height, alpha = height_of(image)
    scale = SLOPE_STRENGTH * height.shape[1] / 64.0
    gradient_y, gradient_x = np.gradient(height * scale)
    length = np.sqrt(gradient_x ** 2 + gradient_y ** 2 + 1.0)
    normal = np.stack([-gradient_x / length, -gradient_y / length, 1.0 / length], axis=-1)
    colors = np.clip((normal * 0.5 + 0.5) * 255.0 + 0.5, 0, 255).astype(np.uint8)
    flat = alpha < ALPHA_FLOOR
    colors[flat] = FLAT_NORMAL
    return Image.fromarray(np.dstack([colors, alpha]), "RGBA")


def encoded(image):
    from io import BytesIO
    buffer = BytesIO()
    image.save(buffer, "PNG")
    return buffer.getvalue()


def main():
    stale = []
    for folder, _, files in os.walk(SOURCE):
        relative = os.path.relpath(folder, SOURCE).replace("\\", "/")
        for name in sorted(files):
            if not wanted(relative, name):
                continue
            output = os.path.join(TARGET, *relative.split("/"), name)
            image = Image.open(os.path.join(folder, name))
            data = encoded(normal_map(image) if is_relief(relative, name) else flat_map(image))
            if os.path.exists(output):
                with open(output, "rb") as file:
                    if file.read() == data:
                        continue
            if "--check" in sys.argv:
                stale.append(os.path.relpath(output, ROOT))
                continue
            os.makedirs(os.path.dirname(output), exist_ok=True)
            with open(output, "wb") as file:
                file.write(data)
    if stale:
        print("out of date normal maps (run tools/gen_normal_maps.py):", ", ".join(stale[:5]), "...")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
