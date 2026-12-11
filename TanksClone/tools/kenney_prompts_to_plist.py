"""Packs Kenney "Input Prompts" icons into cocos plist atlases (needs Pillow).

Usage: python tools/kenney_prompts_to_plist.py <kenney_input-prompts_dir>
Default icons go to Resources/textures/input/, double-size icons to Resources/textures_hd/input/.
The game's UI is dark, so the "_outline" drawings (a light outline on a transparent fill) are packed under the plain
name ("xbox_button_a" holds xbox_button_a_outline.png); an icon without an outline version keeps its own drawing.
The sheets Kenney ships are not used: their XML does not match their PNG.
Source art: Kenney, www.kenney.nl, CC0 (see docs/CREDITS.md).
"""
import os
import sys
from PIL import Image

FAMILIES = {  # folder -> output atlas name
	"Xbox Series": "xbox",
	"PlayStation Series": "playstation",
	"Nintendo Switch": "switch",
	"Nintendo Switch 2": "switch2",
	"Steam Deck": "steamdeck",
	"Steam Controller": "steamcontroller",
	"Generic": "generic",
	"Keyboard & Mouse": "keyboard",
}
SHEET_WIDTH = 1024


def collect(folder):
	"""name -> file path, outline drawings win."""
	files = {f[:-4] for f in os.listdir(folder) if f.endswith(".png")}
	result = {}
	for name in sorted(files):
		if name.endswith("_outline"):
			continue
		result[name] = os.path.join(folder, (name + "_outline" if name + "_outline" in files else name) + ".png")
	return result


def pack(entries):
	images = {n: Image.open(p).convert("RGBA") for n, p in entries.items()}
	x = y = row = 0
	placed = {}
	for name, im in sorted(images.items(), key=lambda e: (-e[1].height, e[0])):
		if x + im.width > SHEET_WIDTH:
			x, y, row = 0, y + row, 0
		placed[name] = (x, y)
		x += im.width
		row = max(row, im.height)
	sheet = Image.new("RGBA", (SHEET_WIDTH, y + row), (0, 0, 0, 0))
	for name, (px, py) in placed.items():
		sheet.paste(images[name], (px, py))
	return sheet, placed, images


def write_plist(path, png_name, sheet, placed, images):
	lines = ['<?xml version="1.0" encoding="UTF-8"?>',
		'<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">',
		'<plist version="1.0">', '<dict>', '\t<key>frames</key>', '\t<dict>']
	for name in sorted(placed):
		x, y = placed[name]
		w, h = images[name].size
		lines += [f'\t\t<key>{name}</key>', '\t\t<dict>',
			f'\t\t\t<key>frame</key><string>{{{{{x},{y}}},{{{w},{h}}}}}</string>',
			'\t\t\t<key>offset</key><string>{0,0}</string>', '\t\t\t<key>rotated</key><false/>',
			f'\t\t\t<key>sourceColorRect</key><string>{{{{0,0}},{{{w},{h}}}}}</string>',
			f'\t\t\t<key>sourceSize</key><string>{{{w},{h}}}</string>', '\t\t</dict>']
	lines += ['\t</dict>', '\t<key>metadata</key>', '\t<dict>', '\t\t<key>format</key><integer>2</integer>',
		f'\t\t<key>realTextureFileName</key><string>{png_name}</string>',
		f'\t\t<key>size</key><string>{{{sheet.width},{sheet.height}}}</string>',
		f'\t\t<key>textureFileName</key><string>{png_name}</string>', '\t</dict>', '</dict>', '</plist>', '']
	with open(path, "w", encoding="utf-8", newline="\n") as f:
		f.write("\n".join(lines))


def main():
	src = sys.argv[1]
	res = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Resources")
	for folder, name in FAMILIES.items():
		for kind, source_dir, out_dir in (("default", "Default", "textures"), ("double", "Double", "textures_hd")):
			sheet, placed, images = pack(collect(os.path.join(src, folder, source_dir)))
			out = os.path.join(res, out_dir, "input")
			os.makedirs(out, exist_ok=True)
			sheet.save(os.path.join(out, f"input_{name}.png"), optimize=True)
			write_plist(os.path.join(out, f"input_{name}.plist"), f"input_{name}.png", sheet, placed, images)
			print(out_dir, name, len(placed), sheet.size)


if __name__ == "__main__":
	main()
