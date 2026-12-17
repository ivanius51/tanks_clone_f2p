"""Packs the source frames in art/ into Cocos2d-x sprite atlases (.plist + .png).

Every folder under art/ that holds PNG files becomes one atlas:
    art/common/*.png            -> Resources/textures/common.plist + common.png
    art/enemies/Heavy/*.png     -> Resources/textures/enemies/Heavy.plist + Heavy.png
The frame name is the file name without ".png". art/app/ (the application icon) is skipped.
Tilesets share frame names (every tileset has "wall_brick"), so their frames get the tileset as a prefix:
    art/tilesets/desert/wall_brick.png  -> frame "desert/wall_brick"
Frame names must be unique across all atlases: the sprite frame cache is shared.

Usage: python tools/pack_atlases.py [--hd] [--normals] [--check]
    --normals pack the normal maps (tools/gen_normal_maps.py: art_n/ or, with --hd, art_hd_n/) into <atlas>_n.png beside
              each atlas; same frame names and sizes, so the layout is identical and the plist is shared
    --hd      pack the HD set: art_hd/ -> Resources/textures_hd/ (the SD atlases are left untouched)
    --check   only verify that the atlases are up to date (exit code 1 if not)

Dense HD atlases: an atlas with a folder in art_hd3/ is packed at 3x (DENSITY times the HD pixels). Frame names and
their sizes in the frame list still come from art_hd/ (2x), so every sprite keeps its size on screen; the pixels come
from art_hd3/ (or, for a frame only in art_hd/, its 2x picture enlarged). The list keeps the 2x numbers and the game
stretches its texture coordinates over the larger picture (CocosAtlasResource: AdoptListedSize). Normal maps of a
dense atlas are the 2x ones enlarged.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pngio  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the game project: where the finished resources go
GAME = os.path.join(os.path.dirname(ROOT), "TanksClone")
HD = "--hd" in sys.argv
NORMALS = "--normals" in sys.argv
ART = os.path.join(ROOT, ("art_hd" if HD else "art") + ("_n" if NORMALS else ""))
OUTPUT = os.path.join(GAME, "Resources", "textures_hd" if HD else "textures")
SKIPPED = {"app"}
PREFIXED = {"tilesets"}
REPEATING_PREFIXES = ("ground_", "floor_")
PADDING = 2  # pixels between frames; the frame border is repeated into it against filtering seams
ART_DENSE = os.path.join(ROOT, "art_hd3")
DENSITY = 1.5  # art_hd3 pixels per art_hd pixel


def find_atlas_folders():
    result = []
    for folder, _, files in os.walk(ART):
        relative = os.path.relpath(folder, ART).replace("\\", "/")
        if relative.split("/")[0] in SKIPPED:
            continue
        if any(name.lower().endswith(".png") for name in files):
            result.append((relative, folder))
    return sorted(result)


def shelf_pack(frames, width):
    """Places frames row by row, tallest first. Returns {name: (x, y)} and the used height."""
    placed = {}
    x = y = row_height = 0
    for name, image in sorted(frames.items(), key=lambda item: (-item[1].height, item[0])):
        w, h = image.width + PADDING * 2, image.height + PADDING * 2
        if x + w > width:
            x, y, row_height = 0, y + row_height, 0
        placed[name] = (x + PADDING, y + PADDING)
        x += w
        row_height = max(row_height, h)
    return placed, y + row_height


def next_power_of_two(value):
    result = 1
    while result < value:
        result *= 2
    return result


def round_up(value, step):
    return -(-value // step) * step


def pack(frames, dense=False):
    area = sum((image.width + PADDING * 2) * (image.height + PADDING * 2) for image in frames.values())
    widest = max(image.width for image in frames.values()) + PADDING * 2
    width = max(next_power_of_two(int(area ** 0.5)), next_power_of_two(widest))
    placed, height = shelf_pack(frames, width)
    height = next_power_of_two(height)
    if dense:  # the 2x size the frame list reports must be a whole number
        width, height = round_up(width, 3), round_up(height, 3)

    sheet = pngio.Image(width, height)
    for name, (left, top) in placed.items():
        image = frames[name]
        extrude(sheet, image, left, top, name.split("/")[-1].startswith(REPEATING_PREFIXES))
        sheet.copy_into(image, left, top)
    return sheet, placed


def extrude(sheet, image, left, top, bWrap=False):
    """The border of a repeating tile is filled from the opposite edge, so filtering across a tile joint sees its neighbour."""
    for y in range(-1, image.height + 1):
        for x in range(-1, image.width + 1):
            if bWrap:
                source = image.get(x % image.width, y % image.height)
            else:
                source = image.get(min(max(x, 0), image.width - 1), min(max(y, 0), image.height - 1))
            sheet.set(left + x, top + y, source)


def number(value):
    return ("%.3f" % value).rstrip("0").rstrip(".")


def dense_frame_lines(name, rect, size):
    x, y, w, h = (number(value / DENSITY) for value in rect)
    return [
        "\t\t<key>%s</key>" % name,
        "\t\t<dict>",
        "\t\t\t<key>frame</key><string>{{%s,%s},{%s,%s}}</string>" % (x, y, w, h),
        "\t\t\t<key>offset</key><string>{0,0}</string>",
        "\t\t\t<key>rotated</key><false/>",
        "\t\t\t<key>sourceColorRect</key><string>{{0,0},{%d,%d}}</string>" % size,
        "\t\t\t<key>sourceSize</key><string>{%d,%d}</string>" % size,
        "\t\t</dict>",
    ]


def plist_text(frames, placed, texture_name, size, logical=None):
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">',
        '<plist version="1.0">',
        "<dict>",
        "\t<key>frames</key>",
        "\t<dict>",
    ]
    for name in sorted(frames):
        image = frames[name]
        x, y = placed[name]
        w, h = image.width, image.height
        if logical:
            lines += dense_frame_lines(name, (x, y, w, h), logical[name])
            continue
        lines += [
            "\t\t<key>%s</key>" % name,
            "\t\t<dict>",
            "\t\t\t<key>frame</key><string>{{%d,%d},{%d,%d}}</string>" % (x, y, w, h),
            "\t\t\t<key>offset</key><string>{0,0}</string>",
            "\t\t\t<key>rotated</key><false/>",
            "\t\t\t<key>sourceColorRect</key><string>{{0,0},{%d,%d}}</string>" % (w, h),
            "\t\t\t<key>sourceSize</key><string>{%d,%d}</string>" % (w, h),
            "\t\t</dict>",
        ]
    lines += [
        "\t</dict>",
        "\t<key>metadata</key>",
        "\t<dict>",
        "\t\t<key>format</key><integer>2</integer>",
        "\t\t<key>realTextureFileName</key><string>%s</string>" % texture_name,
        "\t\t<key>size</key><string>{%d,%d}</string>" % size,
        "\t\t<key>textureFileName</key><string>%s</string>" % texture_name,
        "\t</dict>",
        "</dict>",
        "</plist>",
        "",
    ]
    return "\n".join(lines)


def frame_prefix(relative):
    parts = relative.split("/")
    return parts[-1] + "/" if parts[0] in PREFIXED else ""


def dense_folder(relative):
    folder = os.path.join(ART_DENSE, *relative.split("/"))
    return folder if HD and os.path.isdir(folder) else None


def dense_frame(path, dense_path):
    """The 3x picture of a frame: its art_hd3 file, or the 2x one enlarged (alpha-correct), at DENSITY x its 2x size."""
    from PIL import Image
    import numpy as np
    import sheet_tools

    image = Image.open(path).convert("RGBA")
    size = (round(image.width * DENSITY), round(image.height * DENSITY))
    if dense_path and os.path.exists(dense_path):
        dense = Image.open(dense_path).convert("RGBA")
        image = dense if dense.size == size else sheet_tools.resize(dense, size)
    else:
        image = sheet_tools.resize(image, size)
    result = pngio.Image(image.width, image.height)
    result.pixels = [tuple(pixel) for pixel in np.asarray(image).reshape(-1, 4).tolist()]
    return result


def build(relative, folder):
    frames = {}
    logical = {}
    prefix = frame_prefix(relative)
    dense = dense_folder(relative)
    for name in sorted(os.listdir(folder)):
        if name.lower().endswith(".png"):
            path = os.path.join(folder, name)
            if dense:
                frames[prefix + name[:-4]] = dense_frame(path, None if NORMALS else os.path.join(dense, name))
                plain = pngio.load(path)
                logical[prefix + name[:-4]] = (plain.width, plain.height)
            else:
                frames[prefix + name[:-4]] = pngio.load(path)
    sheet, placed = pack(frames, bool(dense))

    target = os.path.join(OUTPUT, *relative.split("/"))
    texture_name = os.path.basename(target) + ".png"
    if NORMALS:
        return target, pngio.encode(sheet), None
    if dense:
        size = (round(sheet.width / DENSITY), round(sheet.height / DENSITY))
        return target, pngio.encode(sheet), plist_text(frames, placed, texture_name, size, logical)
    return target, pngio.encode(sheet), plist_text(frames, placed, texture_name, (sheet.width, sheet.height))


def read_bytes(path):
    if not os.path.exists(path):
        return None
    with open(path, "rb") as file:
        return file.read()


def same_text(old, new):
    """Text equal up to line endings: git checks the plists out with CRLF (core.autocrlf), the packer writes LF."""
    return old is not None and old.replace(b"\r\n", b"\n") == new.replace(b"\r\n", b"\n")


def same_frames(old_png, new_png, plist):
    """Every frame's pixels are equal (colour under full transparency ignored).

    The padding around frames may differ: floor_apply.py writes floor frames straight into the atlas with its own
    wrap-around padding, so a byte or whole-sheet compare reports a fresh atlas as stale.
    """
    if old_png is None:
        return False
    import io
    import re
    from PIL import Image

    def visible(image):
        clear = Image.new("RGBA", image.size, (0, 0, 0, 0))
        return Image.composite(image, clear, image.getchannel("A"))

    old = Image.open(io.BytesIO(old_png)).convert("RGBA")
    new = Image.open(io.BytesIO(new_png)).convert("RGBA")
    if old.size != new.size:
        return False
    for frame in re.findall(r"<key>frame</key><string>\{\{(\d+),(\d+)\},\{(\d+),(\d+)\}\}</string>\s*<key>offset</key><string>[^<]*</string>\s*<key>rotated</key><(true|false)/>", plist):
        x, y, w, h = (int(value) for value in frame[:4])
        box = (x, y, x + h, y + w) if frame[4] == "true" else (x, y, x + w, y + h)
        if visible(old.crop(box)).tobytes() != visible(new.crop(box)).tobytes():
            return False
    return True


def main():
    check_only = "--check" in sys.argv
    stale = []
    owners = {}
    for relative, folder in find_atlas_folders():
        for name in os.listdir(folder):
            if name.lower().endswith(".png"):
                frame = frame_prefix(relative) + name[:-4]
                if frame in owners:
                    print("frame '%s' is in both %s and %s: frame names must be unique" % (frame, owners[frame], relative))
                    return 1
                owners[frame] = relative

    for relative, folder in find_atlas_folders():
        target, png, plist = build(relative, folder)
        suffix = "_n" if NORMALS else ""
        plist_bytes = None if NORMALS else plist.encode("utf-8")
        current_png = read_bytes(target + suffix + ".png")
        plist_same = NORMALS or same_text(read_bytes(target + ".plist"), plist_bytes)
        if plist_same and (current_png == png or (check_only and not NORMALS and same_frames(current_png, png, plist))):
            continue
        if check_only:
            stale.append(relative)
            continue
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target + suffix + ".png", "wb") as file:
            file.write(png)
        if not NORMALS:
            with open(target + ".plist", "wb") as file:
                file.write(plist_bytes)
        print("packed", os.path.relpath(target, ROOT) + (suffix + ".png" if NORMALS else ".plist"))

    if check_only and stale:
        print("out of date atlases (run tools/pack_atlases.py):", ", ".join(stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
