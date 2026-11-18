"""Apercu de Tolana (avant code) : fond + bobines + lampes + touches + potards + serigraphie vectorielle + barre de presets.
Usage : python3 tools/preview.py sortie.png [on|off] [glow 0.25..1] [pastille]"""
import os, sys, json, math, asyncio
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
LAY = json.load(open(os.path.join(HERE, 'layout.json')))
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'design', 'preview.png')
BASE = os.environ.get('BASE') == '1'
ON = (sys.argv[2] if len(sys.argv) > 2 else 'on') == 'on'
GLOW = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
PILL = sys.argv[4] if len(sys.argv) > 4 else 'Studio 15 IPS  ·  Warm Master'
K = 2.0
F = lambda n: os.path.join(ROOT, 'assets', 'fonts', n)

bg = Image.open(os.path.join(ROOT, 'background.png')).convert('RGBA')
cv = bg.copy()


def load(fn): return Image.open(os.path.join(ROOT, fn)).convert('RGBA')


def put(im, cx, cy, size_u, angle=0.0, op=1.0):
    s = int(round(size_u * K))
    im = im.resize((s, s), Image.LANCZOS)
    if angle: im = im.rotate(-angle, resample=Image.BICUBIC)
    if op < 1: im.putalpha(im.getchannel('A').point(lambda v: int(v * op)))
    cv.alpha_composite(im, (int(round(cx * K - s / 2)), int(round(cy * K - s / 2))))


def put_rect(im, rect, op=1.0):
    w, h = int(round(rect[2] * K)), int(round(rect[3] * K))
    im = im.resize((w, h), Image.LANCZOS)
    if op < 1: im.putalpha(im.getchannel('A').point(lambda v: int(v * op)))
    cv.alpha_composite(im, (int(round(rect[0] * K)), int(round(rect[1] * K))))


# ---------------- bobines
fix = load('reel_fix.png')
front = load('reel_front_rot.png')
for key, fn, ang in (('reelL', 'reel_L_static.png', 17.0), ('reelR', 'reel_R_static.png', 71.0)):
    cx, cy, R = LAY[key]
    put(load(fn), cx, cy, 2 * R)
    if BASE: continue
    put(front, cx, cy, 2 * R, ang)
    put(fix, cx, cy, 2 * R)

# ---------------- lampes des VU
if ON:
    put_rect(load('vu_lamp.png'), LAY['vuRect'], GLOW)

# ---------------- touches + voyants
state = {'PLAY': ON, 'NR': False, 'LINK': True}
up, dn, led, halo = load('btn_up.png'), load('btn_down.png'), load('led_on.png'), load('led_halo.png')
for bx, by, bw, bh, name in LAY['btn']:
    put_rect(dn if state[name] else up, (bx - bw / 2 - 8, by - bh / 2 - 8, bw + 16, bh + 16))
    if state[name]:
        lx, ly = bx, by + LAY['ledDy']
        put(halo, lx, ly, 80, 0, 0.9 * GLOW)
        put(led, lx, ly, (led.width) / K)

# ---------------- potards (nh::Knob : ombre a 45 deg, chapeau, repere, reflets fixes)
cap, mk, hi, sh = load('knob_cap.png'), load('knob_marker.png'), load('knob_highlight.png'), load('knob_shadow.png')
vals = [0.55, 0.5, 0.62, 0.45, 0.30, 0.22, 0.35, 0.40, 1.0, 0.5]
def knob(cx, cy, R, v):
    if BASE: return
    S = R * 2.5
    ang = -135 + 270 * v
    put(sh, cx + 0.025 * S, cy + 0.025 * S, S)
    put(cap, cx, cy, S, ang); put(mk, cx, cy, S, ang); put(hi, cx, cy, S)
for (kx, ky, kr, _), v in zip(LAY['knobs'], vals): knob(kx, ky, kr, v)
SEL_POS = 1
sx, sy, sr = LAY['sel']
knob(sx, sy, sr, (SEL_POS * 35.0 - 105.0 + 135.0) / 270.0)

# ---------------- serigraphie vectorielle (sur-echantillonnee)
SS = 2
big = Image.new('RGBA', (cv.width * SS, cv.height * SS), (0, 0, 0, 0))
d = ImageDraw.Draw(big)
Z = K * SS
INK = (232, 230, 226, 255); DIM = (150, 152, 158, 255)

def text(t, font, em, x, y, fill=INK, track=0.0, anchor='mm'):
    f = ImageFont.truetype(F(font), int(em * Z))
    if track == 0:
        d.text((x * Z, y * Z), t, font=f, fill=fill, anchor=anchor); return
    ws = [f.getlength(c) for c in t]; tot = sum(ws) + track * Z * (len(t) - 1)
    cx = x * Z - (tot / 2 if anchor == 'mm' else 0)
    for c, w in zip(t, ws):
        d.text((cx, y * Z), c, font=f, fill=fill, anchor='lm'); cx += w + track * Z
    return tot / Z

def line(a, b, w, fill):
    d.line([(a[0] * Z, a[1] * Z), (b[0] * Z, b[1] * Z)], fill=fill, width=max(1, int(round(w * Z))))

# nom + sous-titre
nx, ny = LAY['name']
text('TOLANA', 'Poppins-Bold.ttf', 50, nx, ny, (236, 234, 230, 255), 9.0)
text('STUDIO TAPE MACHINE', 'Poppins-Medium.ttf', 12.5, nx, ny + 40, (170, 172, 178, 255), 3.4)

# potards : graduations + noms
for kx, ky, kr, nm in LAY['knobs']:
    for i in range(11):
        a = math.radians(-135 + 27 * i - 90)
        r0, r1 = kr + 9, kr + (15 if i in (0, 5, 10) else 13)
        line((kx + r0 * math.cos(a), ky + r0 * math.sin(a)), (kx + r1 * math.cos(a), ky + r1 * math.sin(a)), 1.6 if i in (0, 5, 10) else 1.1, (160, 162, 168, 255))
    text(nm, 'Poppins-Medium.ttf', 14.5, kx, ky + kr + 33, INK, 1.2)
# groupes
for title, i0, i1 in LAY['groups']:
    x0, x1 = LAY['knobs'][i0][0] - 50, LAY['knobs'][i1][0] + 50
    xc = (x0 + x1) / 2; yy = 836
    f = ImageFont.truetype(F('Poppins-Bold.ttf'), int(11.5 * Z))
    tw = (sum(f.getlength(c) for c in title) + 2.4 * Z * (len(title) - 1)) / Z
    text(title, 'Poppins-Bold.ttf', 11.5, xc, yy, (141, 150, 164, 255), 2.4)
    line((x0, yy), (xc - tw / 2 - 10, yy), 1.0, (70, 74, 82, 255)); line((xc + tw / 2 + 10, yy), (x1, yy), 1.0, (70, 74, 82, 255))
    line((x0, yy), (x0, yy + 6), 1.0, (70, 74, 82, 255)); line((x1, yy), (x1, yy + 6), 1.0, (70, 74, 82, 255))

# selecteur : positions
POS = ['30 IPS', '15 IPS', '7½ IPS', '3¾ IPS', 'CHROME', 'FERRIC', 'MICRO']
for i, p in enumerate(POS):
    a = math.radians(-105 + 35 * i - 90)
    r0, r1 = sr + 9, sr + 15
    line((sx + r0 * math.cos(a), sy + r0 * math.sin(a)), (sx + r1 * math.cos(a), sy + r1 * math.sin(a)), 1.6, (190, 192, 198, 255))
    rl = sr + 36
    on_ = i == SEL_POS
    text(p, 'Poppins-Medium.ttf', 12.0, sx + rl * math.cos(a) * (1.18 if abs(math.cos(a)) > 0.5 else 1.0), sy + rl * math.sin(a),
         (255, 196, 110, 255) if (on_ and ON) else (190, 192, 198, 255))
text('FORMAT', 'Poppins-Bold.ttf', 11.5, sx, sy + sr + 34, (141, 150, 164, 255), 2.4)

# touches
for bx, by, bw, bh, name in LAY['btn']:
    text(name, 'Poppins-Bold.ttf', 12, bx, by + bh / 2 + 22, (200, 202, 208, 255), 2.0)

# VU-metres : graduations, VU, aiguilles (dans le cadran)
def vu_ang(db):
    v = 10 ** (db / 20.0); return -47 + 94 * (v - 0.1) / (1.4125 - 0.1)
needle_db = [-3.5, -5.0] if ON else [-30, -30]
for (cx, cy, vw, vh), lab, ndb in zip(LAY['vu'], ('L', 'R'), needle_db):
    fw, fh = LAY['vuFace']
    px, py = cx, cy + fh / 2 + 34
    R0 = 112
    blk = (34, 30, 26, 255); red = (184, 38, 30, 255)
    # arc
    pts = [(-20 + i * 0.1) for i in range(201)]
    for db0, db1 in zip(pts[:-1], pts[1:]):
        a0, a1 = math.radians(vu_ang(db0) - 90), math.radians(vu_ang(db1) - 90)
        line((px + R0 * math.cos(a0), py + R0 * math.sin(a0)), (px + R0 * math.cos(a1), py + R0 * math.sin(a1)), 1.4, blk)
    for i in range(30):
        db0, db1 = i * 0.1, (i + 1) * 0.1
        a0, a1 = math.radians(vu_ang(db0) - 90), math.radians(vu_ang(db1) - 90)
        line((px + (R0 + 2) * math.cos(a0), py + (R0 + 2) * math.sin(a0)), (px + (R0 + 2) * math.cos(a1), py + (R0 + 2) * math.sin(a1)), 4.5, red)
    for db in (-20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3):
        a = math.radians(vu_ang(db) - 90)
        col = red if db > 0 else blk
        line((px + R0 * math.cos(a), py + R0 * math.sin(a)), (px + (R0 + 9) * math.cos(a), py + (R0 + 9) * math.sin(a)), 1.5, col)
        lbl = ('+' + str(db)) if db > 0 else str(abs(db)) if db < 0 else '0'
        text(lbl, 'Poppins-Medium.ttf', 9.5, px + (R0 + 18) * math.cos(a), py + (R0 + 18) * math.sin(a), col)
    for db in (-15, -8, -6, -4, -0.5, 0.5, 1.5, 2.5):
        a = math.radians(vu_ang(db) - 90)
        line((px + R0 * math.cos(a), py + R0 * math.sin(a)), (px + (R0 + 5) * math.cos(a), py + (R0 + 5) * math.sin(a)), 1.0, red if db > 0 else blk)
    text('VU', 'Poppins-Bold.ttf', 19, cx, cy + 22, blk, 1.0)
    text('–', 'Poppins-Bold.ttf', 15, cx - fw / 2 + 20, cy - fh / 2 + 22, blk)
    text('+', 'Poppins-Bold.ttf', 15, cx + fw / 2 - 20, cy - fh / 2 + 22, red)
    text(lab, 'Poppins-Medium.ttf', 10, cx - fw / 2 + 16, cy + fh / 2 - 13, blk)

# pastille (barre de presets)
px0, py0, pw, ph = LAY['pill']
d.rounded_rectangle([px0 * Z, py0 * Z, (px0 + pw) * Z, (py0 + ph) * Z], radius=ph / 2 * Z, fill=(9, 10, 12, 245), outline=(58, 62, 70, 255), width=int(1 * Z))
text(PILL, 'Poppins-Medium.ttf', 18.5, px0 + pw / 2, py0 + ph / 2 + 0.5, (238, 240, 244, 255))
for sgn in (-1, 1):
    cxp = px0 + pw / 2 + sgn * (pw / 2 - 17); cyp = py0 + ph / 2
    tri = [(cxp + sgn * 4.5, cyp), (cxp - sgn * 3.0, cyp - 5.5), (cxp - sgn * 3.0, cyp + 5.5)]
    d.polygon([(a * Z, b * Z) for a, b in tri], fill=(150, 152, 158, 255))

ov = big.resize(cv.size, Image.LANCZOS)
cv.alpha_composite(ov)

# aiguilles (avec ombre portee sur le cadran) dans leur cadran
for (cx, cy, vw, vh), ndb in zip(LAY['vu'], needle_db):
    fw, fh = LAY['vuFace']
    px, py = cx, cy + fh / 2 + 34
    a = math.radians(max(-52, vu_ang(ndb)) - 90)
    lay = Image.new('RGBA', (cv.width * SS, cv.height * SS), (0, 0, 0, 0))
    ld = ImageDraw.Draw(lay)
    tip = (px + 126 * math.cos(a), py + 126 * math.sin(a))
    shl = Image.new('RGBA', lay.size, (0, 0, 0, 0)); sd_ = ImageDraw.Draw(shl)
    sd_.line([((px + 3) * Z, (py + 3) * Z), ((tip[0] + 3) * Z, (tip[1] + 3) * Z)], fill=(0, 0, 0, 90), width=int(2.2 * Z))
    shl = shl.filter(ImageFilter.GaussianBlur(2.2 * Z))
    ld.line([(px * Z, py * Z), (tip[0] * Z, tip[1] * Z)], fill=(20, 18, 16, 255), width=int(1.5 * Z))
    shl.alpha_composite(lay)
    m = Image.new('L', lay.size, 0); md = ImageDraw.Draw(m)
    md.rounded_rectangle([(cx - fw / 2) * Z, (cy - fh / 2) * Z, (cx + fw / 2) * Z, (cy + fh / 2) * Z], radius=5 * Z, fill=255)
    shl.putalpha(Image.fromarray(np.minimum(np.asarray(shl.getchannel('A')), np.asarray(m))))
    cv.alpha_composite(shl.resize(cv.size, Image.LANCZOS))

# vitres des VU (reflets fixes), par-dessus les aiguilles
put_rect(load('vu_glass.png'), LAY['vuRect'])

# logo officiel (SVG blanc) rendu par Chromium
logo_png = os.path.join(HERE, '_logo_white.png')
if not os.path.exists(logo_png):
    from playwright.sync_api import sync_playwright
    svg = open(os.path.join(ROOT, 'assets', 'NineHandsLogoWhite.svg')).read()
    with sync_playwright() as p:
        b = p.chromium.launch(executable_path='/usr/bin/google-chrome')
        pg = b.new_page(viewport={'width': 1400, 'height': 200})
        pg.set_content('<html><body style="margin:0;background:transparent">' + svg.replace('<svg', '<svg style="width:1300px;height:auto;display:block"', 1) + '</body></html>')
        pg.screenshot(path=logo_png, omit_background=True, full_page=True); b.close()
lg = Image.open(logo_png).convert('RGBA'); lg = lg.crop(lg.getchannel('A').getbbox())
lx, ly, lw = LAY['logo']
w = int(lw * K); h = int(lg.height * w / lg.width)
lg = lg.resize((w, h), Image.LANCZOS); lg.putalpha(lg.getchannel('A').point(lambda v: int(v * 0.92)))
cv.alpha_composite(lg, (int(lx * K - w / 2), int(ly * K - h / 2)))

cv.convert('RGB').save(out)
cv.convert('RGB').resize((960, 600), Image.LANCZOS).save(out.replace('.png', '_60.png'))
print(out)
