"""Writes the size of every sprite frame of the atlases (Resources/textures/**/*.plist) to configs/platform/frame_sizes.json.

A run with no atlases loaded (the --sim runner, headless tests) gives each object the size its sprite has, so collisions and
muzzle points match the real game. The sizes are those of the standard (SD) texture set, in pixels.

Usage: python tools/gen_frame_sizes.py          writes the file
       python tools/gen_frame_sizes.py --check  fails when the file is not up to date (run by verify.ps1)
"""
import json
import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parent.parent / "Resources"
OUTPUT = ROOT / "configs" / "platform" / "frame_sizes.json"
SIZE = re.compile(r"\{\{\s*-?\d+\s*,\s*-?\d+\s*\}\s*,\s*\{\s*(\d+)\s*,\s*(\d+)\s*\}\}")


def read_plist_frames(path):
    """{frame name: (width, height)} of one atlas, as the engine's sprite frame cache reports a frame's rectangle."""
    root = ET.parse(path).getroot()
    top = root.find("dict")
    items = list(top)
    frames = None
    for index in range(0, len(items) - 1, 2):
        if items[index].text == "frames":
            frames = items[index + 1]
    result = {}
    if frames is None:
        return result
    entries = list(frames)
    for index in range(0, len(entries) - 1, 2):
        name = entries[index].text
        fields = list(entries[index + 1])
        values = {fields[i].text: fields[i + 1] for i in range(0, len(fields) - 1, 2)}
        frame = values.get("frame")
        if frame is None or frame.text is None:
            continue
        match = SIZE.match(frame.text)
        if match:
            width, height = int(match.group(1)), int(match.group(2))
            rotated = values.get("rotated")
            if rotated is not None and rotated.tag == "true":
                width, height = height, width
            result[name] = (width, height)
    return result


def build():
    sizes = {}
    clashes = []
    for path in sorted((ROOT / "textures").rglob("*.plist")):
        for name, size in read_plist_frames(path).items():
            if name in sizes and sizes[name] != size:
                clashes.append(f"{name}: {sizes[name]} and {size} ({path.name})")
            sizes.setdefault(name, size)
    return sizes, clashes


def render(sizes):
    lines = ['{', '\t"frames": {']
    names = sorted(sizes)
    for index, name in enumerate(names):
        comma = "," if index + 1 < len(names) else ""
        lines.append(f'\t\t{json.dumps(name)}: [{sizes[name][0]}, {sizes[name][1]}]{comma}')
    lines += ['\t}', '}', '']
    return "\n".join(lines)


def main():
    sizes, clashes = build()
    text = render(sizes)
    if "--check" in sys.argv:
        current = OUTPUT.read_text(encoding="utf-8").replace("\r\n", "\n") if OUTPUT.exists() else ""
        if current != text:
            print("configs/platform/frame_sizes.json is out of date: run python tools/gen_frame_sizes.py")
            sys.exit(1)
        print("frame sizes: ok")
        return
    OUTPUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"{len(sizes)} frames written to {OUTPUT.relative_to(ROOT.parent)}")
    for clash in clashes:
        print("same name, different size (the first one is kept):", clash)


if __name__ == "__main__":
    main()
