"""GIF d'apercu (30 images/s) : bobines qui tournent + potards nh::Knob (calques solidaires, flou de mouvement).
Usage : BASE=1 python3 tools/preview.py /tmp/base.png on && python3 tools/gif.py /tmp/base.png design/preview_anim.gif"""
import os, sys, json, math
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
LAY = json.load(open(os.path.join(HERE, 'layout.json')))
base = Image.open(sys.argv[1]).convert('RGBA')
out = sys.argv[2]
S = 0.6                           # px par unite (apercu a 60 %)
W, H = int(1600 * S), int(1000 * S)
base = base.resize((W, H), Image.LANCZOS)
ld = lambda f: Image.open(os.path.join(ROOT, f)).convert('RGBA')

def prep(im, size):
    s = int(round(size * S)); return im.resize((s, s), Image.LANCZOS)

reelL = reelR = prep(ld('reel_front_rot.png'), 2 * LAY['reelL'][2])
fix = prep(ld('reel_fix.png'), 2 * LAY['reelL'][2])
KS = LAY['knobs'][0][2] * 2.5
cap, mk, hi, sh = [prep(ld(f), KS) for f in ('knob_cap.png', 'knob_marker.png', 'knob_highlight.png', 'knob_shadow.png')]
SS_ = LAY['sel'][2] * 2.5
scap, smk, shi, ssh = [prep(ld(f), SS_) for f in ('knob_cap.png', 'knob_marker.png', 'knob_highlight.png', 'knob_shadow.png')]

def paste(cv, im, cx, cy, ang=0.0):
    if ang: im = im.rotate(-ang, resample=Image.BICUBIC)
    cv.alpha_composite(im, (int(round(cx * S - im.width / 2)), int(round(cy * S - im.height / 2))))

def blurred(layers, ang, span, direction):
    """moyenne progressive de positions espacees de 3 deg au plus (comme nh::Knob)"""
    stack = Image.new('RGBA', layers[0].size, (0, 0, 0, 0))
    for l in layers: stack.alpha_composite(l)
    if span <= 0.05: return stack.rotate(-ang, resample=Image.BICUBIC)
    n = int(min(16, max(4, math.ceil(span / 3.0) + 1)))
    acc = None
    for k in range(n):
        t = k / (n - 1)
        a = np.asarray(stack.rotate(-(ang - direction * span * t), resample=Image.BICUBIC)).astype(np.float32)
        a[..., :3] *= a[..., 3:4] / 255.0
        acc = a if acc is None else acc + a
    acc /= n
    rgb = np.where(acc[..., 3:4] > 0.5, acc[..., :3] / np.maximum(acc[..., 3:4], 1e-3) * 255.0, 0)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), acc[..., 3]]).astype(np.uint8), 'RGBA')

N = 75
frames = []
knob_state = [dict(last=None, span=0.0, dir=1.0) for _ in range(11)]
base_vals = [0.55, 0.5, 0.62, 0.45, 0.30, 0.22, 0.35, 0.40, 1.0, 0.5]
for f in range(N):
    t = f / 30.0
    cv = base.copy()
    # bobines : 15 IPS -> la galette pleine tourne plus lentement que la galette basse (meme vitesse lineaire)
    lin = 15 * 2.54                          # cm/s
    for key, im, pack, ph in (('reelL', reelL, LAY['packL'], 17.0), ('reelR', reelR, LAY['packR'], 71.0)):
        cx, cy, R = LAY[key]
        r_cm = pack * 13.3
        deg = ph + math.degrees(lin * t / r_cm) * 1.0
        paste(cv, im, cx, cy, deg); paste(cv, fix, cx, cy)
    vals = list(base_vals)
    vals[0] = 0.5 + 0.45 * math.sin(2 * math.pi * t / 3.0)             # lent
    vals[4] = 0.5 + 0.48 * math.sin(2 * math.pi * t * 1.1)             # rapide
    vals[7] = 0.5 + 0.48 * math.sin(2 * math.pi * t * 2.2)             # tres rapide
    for i, (kx, ky, kr, _) in enumerate(LAY['knobs']):
        ang = -135 + 270 * vals[i]
        st = knob_state[i]
        v = 0 if st['last'] is None else ang - st['last']; st['last'] = ang
        if abs(v) > 1e-3: st['dir'] = 1.0 if v > 0 else -1.0
        st['span'] = max(min(abs(v), 40.0), st['span'] * 0.6)
        if st['span'] < 0.1: st['span'] = 0.0
        sh_ = sh.copy(); paste(cv, sh_, kx + 0.025 * KS, ky + 0.025 * KS)
        paste(cv, blurred([cap, mk], ang, st['span'], st['dir']), kx, ky)
        paste(cv, hi, kx, ky)
    sx, sy, sr = LAY['sel']
    pos = 1
    ang = -105 + 35 * pos
    st = knob_state[10]; v = 0 if st['last'] is None else ang - st['last']; st['last'] = ang
    if abs(v) > 1e-3: st['dir'] = 1.0 if v > 0 else -1.0
    st['span'] = max(min(abs(v), 40.0), st['span'] * 0.6); st['span'] = 0 if st['span'] < 0.1 else st['span']
    paste(cv, ssh, sx + 0.025 * SS_, sy + 0.025 * SS_)
    paste(cv, blurred([scap, smk], ang, st['span'], st['dir']), sx, sy); paste(cv, shi, sx, sy)
    frames.append(cv.convert('RGB'))
pal = frames[0].quantize(colors=255, method=Image.Quantize.MEDIANCUT)
q = [fr.quantize(palette=pal, dither=Image.Dither.NONE) for fr in frames]
q[0].save(out, save_all=True, append_images=q[1:], duration=33, loop=0, optimize=True, disposal=1)
print(out)
