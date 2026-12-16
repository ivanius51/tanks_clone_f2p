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


def defringe(image, solid=0.9):
    """Edge pixels (alpha below `solid`) take the colour of the nearest solid interior pixel; alpha is kept.

    The generated tanks have a 2-3px soft alpha ramp whose colour is a dark grey outline. The recolour shader only paints
    light grey, so that ring stayed unpainted and showed as a grey outline around a coloured tank. Idempotent.
    """
    rgba = np.array(image.convert("RGBA"))
    core = rgba[..., 3] >= solid * 255
    if not core.any():
        return image.convert("RGBA")
    edge = ~core
    _, (rows, cols) = ndi.distance_transform_edt(edge, return_indices=True)
    rgba[..., :3][edge] = rgba[..., :3][rows[edge], cols[edge]]
    rgba[rgba[..., 3] == 0] = 0  # fully clear pixels stay (0, 0, 0, 0) for packing
    return Image.fromarray(rgba, "RGBA")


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
