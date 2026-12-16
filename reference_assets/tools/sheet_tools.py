"""Shared helpers for importing the generated art sheets (reference_assets/*Generated_Image_*.png)."""
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

OPAQUE = 20  # alpha above this counts as a pixel of the picture


def resize(image, size):
    """Alpha-correct resize: the colour is blended premultiplied, so transparent pixels (white or black) leave no halo."""
    rgba = np.array(image.convert("RGBA")).astype(np.float32)
    alpha = rgba[..., 3:4] / 255.0
    premultiplied = np.dstack([rgba[..., :3] * alpha, rgba[..., 3:4]])
    channels = [Image.fromarray(premultiplied[..., c]).resize(size, Image.LANCZOS) for c in range(4)]
    out = np.dstack([np.array(c) for c in channels]).astype(np.float32)
    alpha_out = np.clip(out[..., 3:4], 0, 255) / 255.0
    color = np.where(alpha_out > 0.004, out[..., :3] / np.maximum(alpha_out, 0.004), 0)
    return Image.fromarray(np.dstack([np.clip(color, 0, 255), alpha_out * 255.0]).astype(np.uint8), "RGBA")


INK = 70  # a visible source pixel darker than this (luma) is outline ink
INK_COVER = 0.2  # a resized pixel at least this much covered by ink takes the ink colour


def resize_inked(image, size, cover=None):
    """Alpha-correct resize that keeps the black outline: a plain average of a 1px black line and the white body turns
    grey when the picture shrinks 3-4x (the generated tanks), which reads as a grey border. Pixels the ink covers enough
    get the ink's own colour instead."""
    rgba = np.array(image.convert("RGBA")).astype(np.float32)
    alpha = rgba[..., 3] / 255.0
    luma = rgba[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32)
    ink = ((luma < INK) & (alpha > 0.1)).astype(np.float32) * alpha
    planes = [ink] + [rgba[..., c] * ink for c in range(3)]
    small = [np.array(Image.fromarray(p).resize(size, Image.BOX)) for p in planes]
    out = np.array(resize(image, size)).astype(np.float32)
    coverage = small[0] / np.maximum(np.array(Image.fromarray(alpha).resize(size, Image.BOX)), 1e-4)
    inked = (coverage >= (INK_COVER if cover is None else cover)) & (out[..., 3] > 0)
    ink_colour = np.dstack(small[1:]) / np.maximum(small[0], 1e-4)[..., None]
    out[..., :3][inked] = ink_colour[inked]
    return Image.fromarray(np.clip(out + 0.5, 0, 255).astype(np.uint8), "RGBA")


def bbox(image):
    return image.getchannel("A").point(lambda v: 255 if v > OPAQUE else 0).getbbox()


def trim(image):
    box = bbox(image)
    return image.crop(box) if box else image


def components(image, grow=3):
    """Labelled blobs of the picture (grown a little so a sprite and its small parts stay together): (label, mask, slice)."""
    mask = np.array(image.getchannel("A")) > OPAQUE
    labels, count = ndi.label(ndi.binary_dilation(mask, iterations=grow))
    return labels, mask, ndi.find_objects(labels)


def cut(image, labels, objects, index, keep=1):
    """The picture of blob `index` (1-based) only: other blobs that overlap its box are cleared."""
    box = objects[index - 1]
    piece = np.array(image.convert("RGBA"))[box].copy()
    piece[~ndi.binary_dilation(labels[box] == index, iterations=keep)] = 0
    return trim(Image.fromarray(piece))


def fit(image, width, height, margin=0):
    """The trimmed picture scaled to fit width x height (keeping its shape), centred on a transparent canvas."""
    image = trim(image)
    scale = min((width - 2 * margin) / image.width, (height - 2 * margin) / image.height)
    size = (max(1, round(image.width * scale)), max(1, round(image.height * scale)))
    canvas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    canvas.alpha_composite(resize(image, size), ((width - size[0]) // 2, (height - size[1]) // 2))
    return canvas
