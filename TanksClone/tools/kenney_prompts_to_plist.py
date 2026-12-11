"""Converts Kenney "Input Prompts" sprite sheets (Sparrow XML) into cocos plist atlases.

Usage: python tools/kenney_prompts_to_plist.py <kenney_input-prompts_dir>
Default sheets go to Resources/textures/input/, double-size sheets to Resources/textures_hd/input/.
Source art: Kenney, www.kenney.nl, CC0 (see docs/CREDITS.md).
"""
import os
import shutil
import sys
import xml.etree.ElementTree as ET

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


def png_size(path):
	with open(path, "rb") as f:
		head = f.read(24)
	return int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")


def write_plist(xml_path, png_name, out_plist, size):
	root = ET.parse(xml_path).getroot()
	lines = ['<?xml version="1.0" encoding="UTF-8"?>',
		'<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">',
		'<plist version="1.0">', '<dict>', '\t<key>frames</key>', '\t<dict>']
	for st in sorted(root.findall("SubTexture"), key=lambda e: e.get("name")):
		x, y, w, h = (int(st.get(k)) for k in ("x", "y", "width", "height"))
		lines += [f'\t\t<key>{st.get("name")}</key>', '\t\t<dict>',
			f'\t\t\t<key>frame</key><string>{{{{{x},{y}}},{{{w},{h}}}}}</string>',
			'\t\t\t<key>offset</key><string>{0,0}</string>', '\t\t\t<key>rotated</key><false/>',
			f'\t\t\t<key>sourceColorRect</key><string>{{{{0,0}},{{{w},{h}}}}}</string>',
			f'\t\t\t<key>sourceSize</key><string>{{{w},{h}}}</string>', '\t\t</dict>']
	lines += ['\t</dict>', '\t<key>metadata</key>', '\t<dict>', '\t\t<key>format</key><integer>2</integer>',
		f'\t\t<key>realTextureFileName</key><string>{png_name}</string>',
		f'\t\t<key>size</key><string>{{{size[0]},{size[1]}}}</string>',
		f'\t\t<key>textureFileName</key><string>{png_name}</string>', '\t</dict>', '</dict>', '</plist>', '']
	with open(out_plist, "w", encoding="utf-8", newline="\n") as f:
		f.write("\n".join(lines))


def main():
	src = sys.argv[1]
	res = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Resources")
	for folder, name in FAMILIES.items():
		base = folder.lower().replace(" ", "-")
		for kind, out_dir in (("default", "textures"), ("double", "textures_hd")):
			stem = os.path.join(src, folder, f"{base}_sheet_{kind}")
			out = os.path.join(res, out_dir, "input")
			os.makedirs(out, exist_ok=True)
			shutil.copyfile(stem + ".png", os.path.join(out, f"input_{name}.png"))
			write_plist(stem + ".xml", f"input_{name}.png", os.path.join(out, f"input_{name}.plist"), png_size(stem + ".png"))
			print(out_dir, name)


if __name__ == "__main__":
	main()
