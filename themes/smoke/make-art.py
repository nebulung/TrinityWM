#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Draws every picture the Smoke theme uses, as PNG files.

Run it with:  python3 make-art.py
It needs only Pillow (on Mint or Ubuntu: the python3-pil package) and writes
the PNGs next to itself, replacing older ones. Original TrinityWM artwork.
"""

from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent

# These must match theme.conf. Order: left, top, right, bottom.
SCALE = 2                       # Frame ImageScale
BORDER = (20, 42, 20, 24)       # Frame Border
SLICE = (32, 48, 32, 36)        # Frame Slice
ROOM = (16, 14, 16, 20)         # empty room for the shadow (Resize Sides)
BUTTON = 16                     # Close Size

ROUND = 7                       # how round the frame's corners are
SMOOTH = 8                      # shapes are drawn 8x too big, then shrunk

# Colours are red, green, blue, and opacity from 0 to 1.
FRAMES = {
    "focused": {"glass": (22, 24, 28, 0.84), "edge": (255, 255, 255, 0.22),
                "shadow": (0, 0, 0, 0.60)},
    "unfocused": {"glass": (32, 34, 39, 0.80), "edge": (255, 255, 255, 0.10),
                  "shadow": (0, 0, 0, 0.35)},
}
OUTLINE = (0, 0, 0, 0.70)       # thin dark line around the frame

# The dot, then the cross on it (None for no cross).
BUTTONS = {
    "normal": ((232, 93, 74, 1), None),
    "unfocused": ((126, 131, 140, 1), None),
    "hover": ((255, 122, 100, 1), (60, 12, 6, 1)),
    "pressed": ((168, 52, 38, 1), (40, 6, 2, 1)),
}


def mask(size, shape):
    """A greyscale picture, white where paint goes. shape draws on a big
    version, which is then shrunk to give it smooth edges."""
    big = Image.new("L", (size[0] * SMOOTH, size[1] * SMOOTH))
    shape(ImageDraw.Draw(big), SCALE * SMOOTH)
    return big.resize(size, Image.Resampling.BOX)


def rounded(size, x0, y0, x1, y1, radius):
    return mask(size, lambda d, k: d.rounded_rectangle(
        (x0 * k, y0 * k, x1 * k - 1, y1 * k - 1), radius * k, fill=255))


def paint(image, where, colour):
    """Lay a colour over the picture, only where the mask is white."""
    layer = Image.new("RGBA", image.size, colour[:3] + (0,))
    layer.putalpha(where.point(lambda v: round(v * colour[3])))
    image.alpha_composite(layer)


def draw_frame(name, look):
    # One small window; the 8 pixels in the middle are the part that stretches.
    w = SLICE[0] + 8 + SLICE[2]
    h = SLICE[1] + 8 + SLICE[3]
    size = (w * SCALE, h * SCALE)
    image = Image.new("RGBA", size)

    x0, y0, x1, y1 = ROOM[0], ROOM[1], w - ROOM[2], h - ROOM[3]
    body = rounded(size, x0, y0, x1, y1, ROUND)
    inside = rounded(size, x0 + 1, y0 + 1, x1 - 1, y1 - 1, ROUND - 1)
    deeper = rounded(size, x0 + 2, y0 + 2, x1 - 2, y1 - 2, ROUND - 2)

    # Shadow: a blurred copy, a little lower, and only outside the glass.
    soft = Image.new("L", size)
    soft.paste(body, (0, 3 * SCALE))
    soft = soft.filter(ImageFilter.GaussianBlur(5 * SCALE))
    paint(image, ImageChops.multiply(soft, ImageChops.invert(body)),
          look["shadow"])

    paint(image, body, look["glass"])
    paint(image, ImageChops.subtract(body, inside), OUTLINE)
    paint(image, ImageChops.subtract(inside, deeper), look["edge"])

    # The app goes here, so leave it completely clear.
    left, top, right, bottom = (n * SCALE for n in BORDER)
    image.paste((0, 0, 0, 0), (left, top, size[0] - right, size[1] - bottom))
    save(image, f"frame-{name}.png")


def draw_close(state, dot, cross):
    size = (BUTTON * SCALE, BUTTON * SCALE)
    image = Image.new("RGBA", size)
    m = BUTTON / 2
    # The dot grows a little when the pointer is on it.
    r = 6.5 if cross else 5
    paint(image, mask(size, lambda d, k: d.ellipse(
        ((m - r) * k, (m - r) * k, (m + r) * k - 1, (m + r) * k - 1),
        fill=255)), dot)
    if cross:
        def lines(d, k):
            for side in (-1, 1):
                d.line(((m - 2.5) * k, (m - 2.5 * side) * k,
                        (m + 2.5) * k, (m + 2.5 * side) * k),
                       fill=255, width=round(1.5 * k))
        paint(image, mask(size, lines), cross)
    save(image, f"close-{state}.png")


def save(image, name):
    image.save(HERE / name, optimize=True)
    print(f"{name}  {image.width}x{image.height}")


if __name__ == "__main__":
    for name, look in FRAMES.items():
        draw_frame(name, look)
    for state, (dot, cross) in BUTTONS.items():
        draw_close(state, dot, cross)
