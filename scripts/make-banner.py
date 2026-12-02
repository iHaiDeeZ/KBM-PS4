"""Draws the README banner, docs/images/banner.png (1600 x 480): the app's keyboard-and-mouse tile,
an arrow to a controller, and the name in a gradient. Original art (WSL: needs cairosvg, Pillow, numpy).
  python3 scripts/make-banner.py
"""
import io
import os

import cairosvg
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = os.path.join(ROOT, 'app', 'assets', 'fonts')
W, H = 1600, 480


def svg(body, px, stroke, width):
    s = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 24 24" fill="none" '
         'stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round">%s</svg>' % (px, px, stroke, width, body))
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=s.encode()))).convert('RGBA')


LOGO = ('<rect x="2" y="6" width="13" height="12" rx="2"/><path d="M5 10h1M8 10h1M11 10h1M5 14h7"/>'
        '<rect x="17" y="8" width="5" height="10" rx="2.5"/><path d="M19.5 10.5v1.5"/>')
PAD = ('<path d="M6 7h12a4 4 0 0 1 4 4v3a3 3 0 0 1-5.2 2L15 14H9l-1.8 2A3 3 0 0 1 2 14v-3a4 4 0 0 1 4-4z"/>'
       '<path d="M7 9.5v3M5.5 11h3"/><circle cx="16" cy="10" r="0.6"/><circle cx="18" cy="12" r="0.6"/>')

# the ground: a deep blue-teal, lighter where the art sits
yy, xx = np.mgrid[0:H, 0:W]
d = np.sqrt(((xx - 420) / 900.0) ** 2 + ((yy - 240) / 420.0) ** 2)
c0, c1 = np.array([16, 44, 60]), np.array([8, 13, 19])
t = np.clip(d, 0, 1)[:, :, None]
img = Image.fromarray((c0 * (1 - t) + c1 * t).astype(np.uint8), 'RGB').convert('RGBA')

# faint key grid behind everything
grid = Image.new('RGBA', (W, H), (0, 0, 0, 0))
g = ImageDraw.Draw(grid)
for row in range(7):
    for col in range(28):
        x, y = 40 + col * 58 + (row % 2) * 14, 20 + row * 66
        g.rounded_rectangle((x, y, x + 48, y + 52), radius=9, outline=(92, 200, 245, 14), width=2)
img = Image.alpha_composite(img, grid)

# the tile with its glow
glow = Image.new('RGBA', (W, H), (0, 0, 0, 0))
ImageDraw.Draw(glow).rounded_rectangle((150, 110, 410, 370), radius=64, fill=(92, 200, 245, 130))
img = Image.alpha_composite(img, glow.filter(ImageFilter.GaussianBlur(38)))
tile = Image.new('RGBA', (W, H), (0, 0, 0, 0))
ImageDraw.Draw(tile).rounded_rectangle((150, 110, 410, 370), radius=64, fill=(92, 200, 245, 255))
img = Image.alpha_composite(img, tile)
img.alpha_composite(svg(LOGO, 200, '#071A24', 2), (180, 140))

# an arrow to a controller
dr = ImageDraw.Draw(img)
for i in range(3):
    x = 455 + i * 26
    dr.line((x, 222, x + 14, 240), fill=(143, 218, 248, 120 + i * 60), width=6)
    dr.line((x + 14, 240, x, 258), fill=(143, 218, 248, 120 + i * 60), width=6)
img.alpha_composite(svg(PAD, 170, '#E6EDF3', 1.4), (545, 155))

# the name, in a cyan-to-teal gradient
bold = ImageFont.truetype(os.path.join(FONTS, 'Roboto-Bold.ttf'), 150)
reg = ImageFont.truetype(os.path.join(FONTS, 'Roboto-Regular.ttf'), 40)
mask = Image.new('L', (W, H), 0)
ImageDraw.Draw(mask).text((790, 120), 'KBM-PS4', font=bold, fill=255)
gx = np.clip((xx - 790) / 700.0, 0, 1)[:, :, None]
ca, cb = np.array([143, 218, 248]), np.array([57, 201, 166])
grad = Image.fromarray((ca * (1 - gx) + cb * gx).astype(np.uint8), 'RGB').convert('RGBA')
grad.putalpha(mask)
img = Image.alpha_composite(img, grad)
dr = ImageDraw.Draw(img)
dr.text((796, 300), 'USB keyboard and mouse as a DualShock 4', font=reg, fill=(230, 237, 243, 255))
dr.text((796, 352), 'PS button included', font=reg, fill=(147, 163, 179, 255))

out = os.path.join(ROOT, 'docs', 'images', 'banner.png')
os.makedirs(os.path.dirname(out), exist_ok=True)
img.convert('RGB').save(out + '.tmp.png')
os.replace(out + '.tmp.png', out)
print(out)
