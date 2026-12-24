#!/usr/bin/env python3
"""Draws every picture the Reliquary theme uses, as PNG files.

Run it with:  python3 make-art.py
It needs only Pillow (on Mint or Ubuntu: the python3-pil package) and writes
the PNGs next to itself, replacing older ones. Original TrinityWM artwork.

The frame is drawn as one small window. TrinityWM cuts it into nine pieces
(Slice in theme.conf) and stretches the straight parts, so everything with a
shape of its own has to stay inside the four corners.
"""

from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent

# These must match theme.conf. Order: left, top, right, bottom.
SCALE = 2                       # Frame ImageScale
BORDER = (44, 70, 19, 45)       # Frame Border
SLICE = (64, 132, 150, 84)      # Frame Slice
BUTTON = 20                     # Close Size

MIDDLE = 8                      # size of the stretchy part between the corners
WIDTH = SLICE[0] + MIDDLE + SLICE[2]
HEIGHT = SLICE[1] + MIDDLE + SLICE[3]

SMOOTH = 8                      # shapes are drawn 8x too big, then shrunk, which
                                # gives them smooth edges

FOCUSED = {
    "shadow": (0, 0, 0, 0.8),
    "iron": (20, 17, 15, 0.93),
    "outline": (214, 170, 98, 0.62),
    "sill": (214, 160, 78, 0.85),
    # Candlelight in the glass, from top to bottom.
    "glass": [(0, (255, 206, 96, 0.92)), (0.45, (226, 112, 30, 0.84)),
              (1, (140, 22, 20, 0.76))],
    "glow": True,
}
UNFOCUSED = {
    "shadow": (0, 0, 0, 0.5),
    "iron": (24, 22, 21, 0.84),
    "outline": (150, 138, 122, 0.26),
    "sill": (130, 118, 104, 0.35),
    "glass": [(0, (58, 38, 38, 0.62)), (1, (58, 38, 38, 0.62))],
    "glow": False,
}

BLACK = (8, 7, 6, 1)
LEAD = (13, 11, 10, 1)          # the lead lines between the panes

# Jewel colours (middle, body, edge), then the ring around it.
JEWELS = {
    "normal": (((255, 154, 122), (192, 28, 28), (77, 5, 8)), (185, 141, 75)),
    "unfocused": (((109, 82, 80), (66, 43, 43), (33, 22, 22)), (93, 85, 75)),
    "hover": (((255, 233, 184), (255, 106, 42), (160, 18, 8)), (185, 141, 75)),
    "pressed": (((168, 50, 28), (101, 13, 8), (42, 4, 3)), (185, 141, 75)),
}


# ---- Shapes: lists of points ------------------------------------------------

def curve(*points, steps=48):
    """Points along a Bezier curve. The first and last points are its ends and
    the ones between pull it into shape."""
    result = []
    for step in range(steps + 1):
        t = step / steps
        row = points
        while len(row) > 1:
            row = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
                   for a, b in zip(row, row[1:])]
        result.append(row[0])
    return result


def iron_shape(w, h):
    """The whole silhouette: finial, tapering titlebar, frame and spike."""
    return [
        *curve((29, 14), (30, 34), (44, 40)),
        *curve((w - 135, 40), (w - 80, 40), (w - 70, 62), (w - 14, 62)),
        (w - 14, h - 38),
        *curve((44, h - 38), (31, h - 34), (29, h - 14)),
        *curve((29, h - 14), (27, h - 36), (14, h - 44)),
        *curve((14, 40), (28, 34), (29, 14)),
    ]


def glass_shape(h):
    """The tall pointed window in the left side."""
    return [
        *curve((29, 72), (38, 82), (38, 96)),
        (38, h - 68), (29, h - 50), (20, h - 68),
        *curve((20, 96), (20, 82), (29, 72)),
    ]


# ---- Masks: greyscale pictures, white where paint should go ------------------

class Canvas:
    """A see-through picture, measured in theme.conf pixels."""

    def __init__(self, w, h):
        self.size = (w * SCALE, h * SCALE)
        self.image = Image.new("RGBA", self.size)

    def _mask(self, draw_shape):
        big = Image.new("L", (self.size[0] * SMOOTH, self.size[1] * SMOOTH))
        draw_shape(ImageDraw.Draw(big), SCALE * SMOOTH)
        return big.resize(self.size, Image.Resampling.BOX)

    def polygon(self, points):
        return self._mask(lambda d, k: d.polygon(
            [(x * k - 0.5, y * k - 0.5) for x, y in points], fill=255))

    def lines(self, paths, width):
        """Lines with round ends and corners. Each path is a list of points."""
        def shape(d, k):
            r = width * k / 2
            for path in paths:
                dots = [(x * k - 0.5, y * k - 0.5) for x, y in path]
                d.line(dots, fill=255, width=round(width * k))
                for x, y in dots:
                    d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self._mask(shape)

    def disc(self, x, y, radius):
        return self._mask(lambda d, k: d.ellipse(
            ((x - radius) * k, (y - radius) * k,
             (x + radius) * k - 1, (y + radius) * k - 1), fill=255))

    def rect(self, x, y, w, h):
        mask = Image.new("L", self.size)
        ImageDraw.Draw(mask).rectangle(
            (x * SCALE, y * SCALE, (x + w) * SCALE - 1, (y + h) * SCALE - 1),
            fill=255)
        return mask

    # ---- Fills: what to paint through a mask ----

    def flat(self, colour):
        return Image.new("RGBA", self.size, pixel(colour))

    def gradient(self, start, end, stops, across=False):
        """Fade through the colours in stops, from start to end. It runs down
        the picture, or left to right when across is True."""
        length = self.size[0] if across else self.size[1]
        strip = Image.new("RGBA", (length, 1) if across else (1, length))
        for i in range(length):
            t = ((i + 0.5) / SCALE - start) / (end - start)
            strip.putpixel((i, 0) if across else (0, i), pixel(blend(stops, t)))
        return strip.resize(self.size, Image.Resampling.NEAREST)

    def paint(self, mask, fill):
        layer = fill.copy()
        layer.putalpha(ImageChops.multiply(fill.getchannel("A"), mask))
        self.image.alpha_composite(layer)

    def erase(self, mask):
        alpha = self.image.getchannel("A")
        self.image.putalpha(ImageChops.multiply(alpha, ImageChops.invert(mask)))

    def save(self, name):
        self.image.save(HERE / name, optimize=True)
        print(f"{name}  {self.size[0]}x{self.size[1]}")


def pixel(colour):
    """(red, green, blue, opacity 0-1) to the 0-255 numbers Pillow uses."""
    return (*(round(c) for c in colour[:3]), round(colour[3] * 255))


def blend(stops, t):
    """The colour at position t in a list of (position, colour) stops."""
    if t <= stops[0][0]:
        return stops[0][1]
    for (t0, a), (t1, b) in zip(stops, stops[1:]):
        if t <= t1:
            f = (t - t0) / (t1 - t0)
            return tuple(p + (q - p) * f for p, q in zip(a, b))
    return stops[-1][1]


# ---- The pictures -----------------------------------------------------------

def draw_frame(look, name):
    w, h = WIDTH, HEIGHT
    c = Canvas(w, h)
    outline = iron_shape(w, h)
    iron = c.polygon(outline)

    # Soft shadow, slightly below the frame and only outside it, so it doesn't
    # darken the see-through iron.
    soft = Image.new("L", c.size)
    soft.paste(iron, (0, 3 * SCALE))
    soft = soft.filter(ImageFilter.GaussianBlur(6 * SCALE))
    c.paint(ImageChops.multiply(soft, ImageChops.invert(iron)),
            c.flat(look["shadow"]))

    # The iron, with light catching its left and top edges.
    c.paint(iron, c.flat(look["iron"]))
    c.paint(ImageChops.multiply(iron, c.rect(14, 0, 30, h)),
            c.gradient(14, 44, [(0, (255, 235, 205, 0.13)),
                                (0.25, (255, 235, 205, 0.03)),
                                (0.8, (0, 0, 0, 0)),
                                (1, (0, 0, 0, 0.45))], across=True))
    c.paint(ImageChops.multiply(iron, c.rect(44, 40, w, 30)),
            c.gradient(40, 70, [(0, (255, 235, 205, 0.15)),
                                (0.3, (255, 235, 205, 0.03)),
                                (1, (0, 0, 0, 0.3))]))

    # The stained glass sits in a real hole, so the desktop shows through it.
    pane = glass_shape(h)
    glass = c.polygon(pane)
    c.erase(glass)
    c.paint(glass, c.gradient(72, 132, look["glass"]))
    if look["glow"]:
        c.paint(glass, c.gradient(20, 38, [(0, (0, 0, 0, 0.4)),
                                           (0.5, (255, 220, 150, 0.24)),
                                           (1, (0, 0, 0, 0.4))], across=True))
    lead = c.lines([
        [(29, 72), (29, 96)],
        [(18, 96), (40, 96)],
        [(20, 96), (29, 111), (38, 96)],
        [(18, 126), (29, 111), (40, 126)],
        [(18, h - 68), (40, h - 68)],
    ], 2)
    c.paint(ImageChops.multiply(glass, lead), c.flat(LEAD))
    c.paint(c.lines([pane + pane[:1]], 1.5), c.flat(BLACK))

    # Brass edge around everything, and the bright sill under the titlebar.
    c.paint(c.lines([outline + outline[:1]], 1), c.flat(look["outline"]))
    c.paint(c.rect(44, 68, w - 58, 1), c.flat(look["sill"]))

    # A thin black line around the app's window.
    for line in ((44, 69, w - 62, 1), (43, 69, 1, h - 114),
                 (w - 19, 69, 1, h - 113), (43, h - 45, w - 61, 1)):
        c.paint(c.rect(*line), c.flat(BLACK))

    # The app goes here, so leave it completely clear.
    left, top, right, bottom = BORDER
    c.erase(c.rect(left, top, w - left - right, h - top - bottom))
    c.save(name)


def jewel_fill(c, colours):
    """Colours spreading from a point up and left of the middle, like a gem
    lit from that side."""
    m = BUTTON / 2
    radius = m - 2
    dx, dy = 1, 2               # from the bright point to the middle
    a = dx * dx + dy * dy - radius * radius
    stops = [(i / 2, (*colour, 1)) for i, colour in enumerate(colours)]
    fill = Image.new("RGBA", c.size)
    for py in range(c.size[1]):
        for px in range(c.size[0]):
            x = (px + 0.5) / SCALE - (m - dx)
            y = (py + 0.5) / SCALE - (m - dy)
            along = x * dx + y * dy
            t = (along - (along * along - a * (x * x + y * y)) ** 0.5) / a
            fill.putpixel((px, py), pixel(blend(stops, t)))
    return fill


def draw_close(state):
    colours, ring = JEWELS[state]
    c = Canvas(BUTTON, BUTTON)
    s, m = BUTTON, BUTTON / 2

    c.paint(c.disc(m, m, m - 1), c.flat((11, 9, 8, 1)))
    c.paint(ImageChops.subtract(c.disc(m, m, m - 0.5), c.disc(m, m, m - 1.5)),
            c.flat((*ring, 1)))
    c.paint(c.polygon([(m, 3), (s - 3, m), (m, s - 3), (3, m)]),
            jewel_fill(c, colours))
    # The facets: a faint cross from point to point.
    c.paint(c.lines([[(3, m), (s - 3, m)], [(m, 3), (m, s - 3)]], 0.7),
            c.flat((255, 225, 190, 0.35)))
    if state == "hover":
        r = 2.6
        c.paint(c.lines([[(m - r, m - r), (m + r, m + r)],
                         [(m + r, m - r), (m - r, m + r)]], 1.7),
                c.flat((42, 5, 3, 1)))
    c.save(f"close-{state}.png")


if __name__ == "__main__":
    draw_frame(FOCUSED, "frame-focused.png")
    draw_frame(UNFOCUSED, "frame-unfocused.png")
    for state in JEWELS:
        draw_close(state)
