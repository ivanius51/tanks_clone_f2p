"""Draws the front faces of the sprite walls (old style): Resources/textures/walls/<frame>_side.png. Repaint them freely."""
import os
import random

from PIL import Image, ImageDraw

WIDTH, HEIGHT = 64, 16
OUT = os.path.join(os.path.dirname(__file__), "..", "Resources", "textures", "walls")


def shade(color, factor, jitter=0):
    noise = random.randint(-jitter, jitter) if jitter else 0
    return tuple(max(0, min(255, int(c * factor) + noise)) for c in color) + (255,)


def grain(image, color, factor):
    for x in range(WIDTH):
        for y in range(HEIGHT):
            image.putpixel((x, y), shade(color, factor, 6))


def brick(image, draw):
    grain(image, (150, 72, 50), 0.72)
    mortar = shade((178, 170, 154), 0.6)
    draw.line([(0, 8), (WIDTH, 8)], fill=mortar)
    for x in range(0, WIDTH, 16):
        draw.line([(x, 1), (x, 7)], fill=mortar)
        draw.line([(x + 8, 9), (x + 8, HEIGHT)], fill=mortar)


def stone(image, draw):
    grain(image, (166, 164, 156), 0.62)
    draw.line([(0, 8), (WIDTH, 8)], fill=shade((112, 62, 38), 0.9), width=2)
    for x in (10, 26, 47):
        draw.ellipse([x, 5, x + 7, 12], fill=shade((84, 84, 88), 0.8))
        draw.line([(x, 8), (x + 7, 8)], fill=shade((112, 62, 38), 1.0), width=2)


def wood(image, draw):
    grain(image, (172, 104, 50), 0.62)
    for x in range(0, WIDTH, 8):
        draw.line([(x, 0), (x, HEIGHT)], fill=shade((82, 48, 24), 0.8))
        draw.line([(x + 1, 0), (x + 1, HEIGHT)], fill=shade((172, 104, 50), 0.78))


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, painter in (("wall_brick", brick), ("wall_stone", stone), ("wall_wood", wood)):
        random.seed(name)
        image = Image.new("RGBA", (WIDTH, HEIGHT))
        draw = ImageDraw.Draw(image)
        painter(image, draw)
        # a lit lip on top, a dark line where the wall meets the ground
        draw.line([(0, 0), (WIDTH, 0)], fill=(232, 224, 208, 255))
        draw.line([(0, HEIGHT - 1), (WIDTH, HEIGHT - 1)], fill=(24, 18, 14, 255))
        image.save(os.path.join(OUT, name + "_side.png"))


if __name__ == "__main__":
    main()
