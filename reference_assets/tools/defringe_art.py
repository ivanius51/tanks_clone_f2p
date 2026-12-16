"""Defringes sprite frames in place (sheet_tools.defringe): soft edge pixels take the colour of the nearest solid pixel.

Used for the white-base player tank (art/player and art_hd/player), whose grey edge ring the recolour shader left
unpainted. Effects (smoke, glows) are soft by design and must not be passed here.
Run tools/pack_atlases.py afterwards.
usage: python tools/defringe_art.py <png or folder> [...]
"""
import glob
import os
import sys

from PIL import Image

import sheet_tools


def files(arguments):
    for path in arguments:
        if os.path.isdir(path):
            yield from sorted(glob.glob(os.path.join(path, "player_tank*.png")))
        else:
            yield path


def main():
    for path in files(sys.argv[1:]):
        sheet_tools.defringe(Image.open(path)).save(path)
        print("defringed", path)


main()
