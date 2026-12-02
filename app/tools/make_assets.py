"""Builds the app's art (run in WSL: needs cairosvg, Pillow, numpy):
  python3 app/tools/make_assets.py
- ds4_<scale>.png: the traced DualShock 4 (design/ds4/ds4_frag.svg) without its stick caps and the
  design's focus ring, with the drop shadow done here (cairosvg has no filters). Pixel (0, 0) is photo
  point (ART_X0, ART_Y0); one photo unit is <scale> pixels.
- cap_<scale>.png: a stick cap, centred, drawn by the app where the stick points.
- icons (white, tinted by the app), button glyphs, sce_sys/icon0.png.
"""
import io
import os
import re

import cairosvg
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.dirname(HERE)
ROOT = os.path.dirname(APP)
OUT = os.path.join(APP, 'assets')
FRAG = open(os.path.join(ROOT, 'design', 'ds4', 'ds4_frag.svg')).read()

ART_X0, ART_Y0, ART_W, ART_H = -60, 230, 1620, 1080  # photo region of the art images
SCALES = {'bind': 0.655, 'test': 0.42}
STICKS = ((526, 764), (971, 764))


def render(svg, w, h):
    png = cairosvg.svg2png(bytestring=svg.encode(), output_width=w, output_height=h)
    return Image.open(io.BytesIO(png)).convert('RGBA')


def save(img, name):
    path = os.path.join(OUT, name)
    img.save(path + '.tmp.png')
    os.replace(path + '.tmp.png', path)
    print(name, img.size)


defs = re.search(r'<defs>.*?</defs>', FRAG, re.S).group(0)
body = FRAG.replace(defs, '')
# the design's focus ring on Cross
body, n = re.subn(r'<circle cx="1192" cy="672" r="58"[^>]*></circle>', '', body)
assert n == 1, 'focus ring'
# the stick caps (cap, rim, dish): drawn by the app
caps = []
for (x, y) in STICKS:
    for r in (84, 80, 55):
        pat = r'<circle cx="%s" cy="%s" r="%s"[^>]*></circle>' % (x, y, r)
        m = re.search(pat, body)
        assert m, pat
        if (x, y) == STICKS[0]:
            caps.append(m.group(0))
        body = body.replace(m.group(0), '', 1)
body = body.replace(' filter="url(#ds4Shadow)"', '')

for key, s in SCALES.items():
    w, h = round(ART_W * s), round(ART_H * s)
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%d %d %d %d">%s%s</svg>'
           % (w, h, ART_X0, ART_Y0, ART_W, ART_H, defs, body))
    art = render(svg, w, h)
    # drop shadow: the body's alpha, 22 units down, blurred 24 units, 60 % black
    a = np.array(art)[:, :, 3]
    sh = Image.fromarray(a).filter(ImageFilter.GaussianBlur(24 * s))
    sh = np.roll(np.array(sh, dtype=np.float32), round(22 * s), axis=0) * 0.6
    base = np.zeros((h, w, 4), dtype=np.uint8)
    base[:, :, 3] = np.clip(sh, 0, 255).astype(np.uint8)
    out = Image.alpha_composite(Image.fromarray(base), art)
    save(out, 'ds4_%s.png' % key)
    # one stick cap, centred in a 180-unit square
    cw = round(180 * s)
    cx, cy = STICKS[0]
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="%d %d 180 180">%s%s</svg>'
           % (cw, cw, cx - 90, cy - 90, defs, ''.join(caps)))
    save(render(svg, cw, cw), 'cap_%s.png' % key)

ICONS = {
    'home': '<path d="M3 10.5 12 3l9 7.5V20a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/>',
    'bindings': '<path d="M6 7h12a4 4 0 0 1 4 4v3a3 3 0 0 1-5.2 2L15 14H9l-1.8 2A3 3 0 0 1 2 14v-3a4 4 0 0 1 4-4z"/>'
                '<path d="M7 9.5v3M5.5 11h3"/><circle cx="16" cy="10" r="0.6"/><circle cx="18" cy="12" r="0.6"/>',
    'mouse': '<rect x="6" y="3" width="12" height="18" rx="6"/><path d="M12 7v3"/>',
    'keyboard': '<rect x="2" y="6" width="20" height="12" rx="2"/><path d="M6 10h1M9 10h1M12 10h1M15 10h1M18 10h1M7 14h10"/>',
    'devices': '<path d="M9 2v5M15 2v5M7 7h10v4a5 5 0 0 1-10 0z"/><path d="M12 16v6"/>',
    'gamepad': '<path d="M6 7h12a4 4 0 0 1 4 4v3a3 3 0 0 1-5.2 2L15 14H9l-1.8 2A3 3 0 0 1 2 14v-3a4 4 0 0 1 4-4z"/>'
               '<path d="M7 9.5v3M5.5 11h3"/>',
    'logo': '<rect x="2" y="6" width="13" height="12" rx="2"/><path d="M5 10h1M8 10h1M11 10h1M5 14h7"/>'
            '<rect x="17" y="8" width="5" height="10" rx="2.5"/><path d="M19.5 10.5v1.5"/>',
    'play': '<path d="M7 4.5v15l12.5-7.5z"/>',
    'stop': '<rect x="5.5" y="5.5" width="13" height="13" rx="2"/>',
    'restart': '<path d="M20 12a8 8 0 1 1-2.6-5.9"/><path d="M20 3.5v5h-5"/>',
    'check': '<path d="M5 12.5l4.5 4.5L19 7.5"/>',
}


def icon(name, px, width):
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 24 24" fill="none" '
           'stroke="#FFFFFF" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round">%s</svg>'
           % (px, px, width, ICONS[name]))
    return render(svg, px, px)


for name in ('home', 'bindings', 'mouse', 'keyboard', 'devices'):
    save(icon(name, 26, 2), 'nav_%s.png' % name)
for name in ('keyboard', 'mouse', 'gamepad'):
    save(icon(name, 40, 1.6), 'card_%s.png' % name)
save(icon('logo', 32, 2), 'logo.png')
for name in ('play', 'stop', 'restart', 'check'):
    save(icon(name, 24, 2.2), 'btn_%s.png' % name)

GLYPHS = {
    'cross': '<path d="M8.3 8.3l7.4 7.4M15.7 8.3l-7.4 7.4" stroke="#7EA3F0" stroke-width="2.2" stroke-linecap="round"/>',
    'circle': '<circle cx="12" cy="12" r="4.8" stroke="#F0656A" stroke-width="2.2" fill="none"/>',
    'triangle': '<path d="M12 7.3L16.4 15H7.6z" stroke="#39C9A6" stroke-width="2.2" fill="none" stroke-linejoin="round"/>',
    'square': '<rect x="7.9" y="7.9" width="8.2" height="8.2" stroke="#E58BCF" stroke-width="2.2" fill="none"/>',
}
for name, g in GLYPHS.items():
    for px in (30, 56):
        svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 24 24">'
               '<circle cx="12" cy="12" r="10.5" fill="#141820" stroke="#3A4656" stroke-width="1.2"/>%s</svg>'
               % (px, px, g))
        save(render(svg, px, px), 'glyph_%s_%d.png' % (name, px))

# the app's icon: the logo on a cyan tile, the name under it
W = 512
yy, xx = np.mgrid[0:W, 0:W]
d = np.sqrt((xx - W / 2) ** 2 + (yy - W * 0.38) ** 2) / (W * 0.75)
c0, c1 = np.array([18, 48, 64]), np.array([7, 26, 36])
bg = (c0[None, None, :] * (1 - d[:, :, None]).clip(0, 1) + c1[None, None, :] * d[:, :, None].clip(0, 1))
img = Image.fromarray(bg.astype(np.uint8), 'RGB').convert('RGBA')
tile = Image.new('RGBA', (W, W), (0, 0, 0, 0))
ImageDraw.Draw(tile).rounded_rectangle((126, 58, 386, 318), radius=64, fill=(92, 200, 245, 255))
img = Image.alpha_composite(img, tile)
svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="200" height="200" viewBox="0 0 24 24" fill="none" '
       'stroke="#071A24" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">%s</svg>' % ICONS['logo'])
logo = render(svg, 200, 200)
img.alpha_composite(logo, (156, 88))
dr = ImageDraw.Draw(img)
font = ImageFont.truetype(os.path.join(OUT, 'fonts', 'Roboto-Bold.ttf'), 78)
text = 'KBM-PS4'
tw = dr.textlength(text, font=font)
dr.text(((W - tw) / 2, 352), text, font=font, fill=(232, 237, 242, 255))
small = ImageFont.truetype(os.path.join(OUT, 'fonts', 'Roboto-Regular.ttf'), 34)
sub = 'keyboard & mouse'
sw = dr.textlength(sub, font=small)
dr.text(((W - sw) / 2, 444), sub, font=small, fill=(143, 218, 248, 255))
p = os.path.join(APP, 'sce_sys', 'icon0.png')
img.convert('RGB').save(p + '.tmp.png')
os.replace(p + '.tmp.png', p)
print('icon0.png')
