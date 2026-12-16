#!/usr/bin/env python3
# Draws christmas_park_icon.png: Christmas Park's entry in Onion's Games tab (kit plan stage F).
# Onion's console icons are 120 x 130 pictures on a transparent background; this one is our own drawing:
# a snowy tree with lights and a star on a little snow hill. Drawn 4x larger, then scaled down for soft edges.
# Only whoever changes the picture runs this (needs Pillow); the PNG is committed and build.sh copies it.
from PIL import Image, ImageDraw, ImageFilter
import os

S = 4                      # drawing scale
W, H = 120 * S, 130 * S

def p(x, y):               # 120 x 130 coordinates -> drawing coordinates
    return (round(x * S), round(y * S))

def poly(d, pts, fill):
    d.polygon([p(x, y) for x, y in pts], fill=fill)

def disc(d, x, y, r, fill):
    d.ellipse([p(x - r, y - r), p(x + r, y + r)], fill=fill)

img = Image.new("RGBA", (W, H), (0, 0, 0, 0))

# soft shadow under the hill
sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
ImageDraw.Draw(sh).ellipse([p(14, 112), p(106, 126)], fill=(0, 0, 0, 70))
img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(4 * S)))

d = ImageDraw.Draw(img)

# snow hill, with a darker band for shading
d.ellipse([p(10, 96), p(110, 124)], fill=(196, 214, 232, 255))
d.ellipse([p(12, 94), p(106, 118)], fill=(236, 244, 252, 255))

# trunk
d.rectangle([p(54, 92), p(66, 106)], fill=(120, 74, 40, 255))
d.rectangle([p(54, 92), p(58, 106)], fill=(96, 58, 30, 255))

# three layers of the tree, each with a lighter left side
layers = [(60, 18, 34, 58), (60, 36, 40, 78), (60, 54, 46, 98)]   # top x, top y, half width, bottom y
for tx, ty, hw, by in layers:
    poly(d, [(tx, ty), (tx + hw, by), (tx - hw, by)], (30, 120, 64, 255))
    poly(d, [(tx, ty), (tx, by), (tx - hw, by)], (44, 148, 80, 255))
    # snow on the layer's lower edge
    for i in range(-hw + 3, hw - 2, 7):
        disc(d, tx + i + 3, by - 1.5, 3.6, (240, 247, 255, 255))

# a garland that swings across each layer
for tx, ty, hw, by in layers:
    pts = []
    for k in range(0, 21):
        t = k / 20
        x = tx - hw * 0.78 + t * hw * 1.56
        y = by - 9 - (by - ty) * 0.18 + 4.5 * (1 - (2 * t - 1) ** 2)
        pts.append(p(x, y))
    d.line(pts, fill=(232, 196, 80, 255), width=2 * S)

# ornaments, each with a small highlight
balls = [(52, 52, (214, 48, 56)), (70, 47, (64, 120, 220)), (44, 72, (240, 180, 40)),
         (63, 70, (214, 48, 56)), (78, 75, (154, 82, 200)), (36, 92, (64, 120, 220)),
         (55, 89, (240, 180, 40)), (74, 93, (214, 48, 56)), (88, 90, (240, 180, 40))]
for x, y, c in balls:
    disc(d, x, y, 4.2, c + (255,))
    disc(d, x - 1.3, y - 1.4, 1.3, (255, 255, 255, 210))

# the star, with a soft glow behind it
glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
disc(ImageDraw.Draw(glow), 60, 16, 12, (255, 230, 120, 150))
img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(3 * S)))
d = ImageDraw.Draw(img)
import math
star = []
for k in range(10):
    a = -math.pi / 2 + k * math.pi / 5
    r = 10 if k % 2 == 0 else 4.2
    star.append((60 + r * math.cos(a), 17 + r * math.sin(a)))
poly(d, star, (255, 208, 64, 255))
poly(d, [star[0], (60, 17), star[9]], (255, 232, 140, 255))

# a few snowflakes in the air
for x, y, r in [(18, 30, 2.2), (100, 24, 2.6), (12, 64, 1.8), (106, 58, 2.0), (24, 84, 1.6), (98, 86, 1.8)]:
    disc(d, x, y, r, (255, 255, 255, 235))

out = img.resize((120, 130), Image.LANCZOS)
out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "christmas_park_icon.png"), optimize=True)
print("christmas_park_icon.png: 120 x 130")
