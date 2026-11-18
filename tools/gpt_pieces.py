"""Tolana - pieces photo generees par l'utilisateur (ChatGPT, nov. 2026), rangees dans assets/gpt :
plate_texture (aluminium anthracite brosse), head_block (bloc de tetes), roller (galet de renvoi),
reel_front / reel_back / pack_full / pack_low / reel_highlight (bobine NAB en calques), reel_ref (reference).
Mise a l'echelle uniquement par reduction (jamais d'agrandissement), en alpha premultiplie."""
import os
import numpy as np, cv2
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
GPT = os.path.join(os.path.dirname(HERE), 'assets', 'gpt')


def _load(name):
    return np.asarray(Image.open(os.path.join(GPT, name)).convert('RGBA')).astype(np.float32) / 255.0


def _resize_pm(a, w, h):
    pm = a.copy(); pm[..., :3] *= pm[..., 3:4]
    assert w <= a.shape[1] + 1 and h <= a.shape[0] + 1, 'agrandissement interdit'
    r = cv2.resize(pm, (w, h), interpolation=cv2.INTER_AREA)
    al = r[..., 3]
    rgb = np.where(al[..., None] > 1e-4, r[..., :3] / np.maximum(al, 1e-4)[..., None], 0)
    return np.clip(rgb, 0, 1), np.clip(al, 0, 1)


def piece(name, width_px):
    a = _load(name)
    w = int(round(width_px)); h = int(round(a.shape[0] * w / a.shape[1]))
    return _resize_pm(a, w, h)


def roller(diam_px):
    """galet : recadre sur le disque superieur (centre de l'axe), carre de cote diam_px"""
    a = _load('roller.png')
    al = a[..., 3] > 0.5
    ys, xs = np.where(al)
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    side = max(x1 - x0, y1 - y0) + 1
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    sq = np.zeros((side, side, 4), np.float32)
    ox, oy = int(round(side / 2 - cx)), int(round(side / 2 - cy))
    sx0, sy0 = max(0, -ox), max(0, -oy)
    sq[max(0, oy):max(0, oy) + a.shape[0] - sy0, max(0, ox):max(0, ox) + a.shape[1] - sx0] = \
        a[sy0:sy0 + side - max(0, oy), sx0:sx0 + side - max(0, ox)]
    n = int(round(diam_px))
    return _resize_pm(sq, n, n)


def disc_layer(name, n, frac):
    """recentre une piece circulaire (boite englobante de l'alpha) et la met a l'echelle : diametre = frac * n"""
    a = _load(name)
    al = a[..., 3] > 0.5
    ys, xs = np.where(al)
    cx, cy = (xs.min() + xs.max() + 1) / 2, (ys.min() + ys.max() + 1) / 2
    d = ((xs.max() - xs.min() + 1) + (ys.max() - ys.min() + 1)) / 2
    k = frac * n / d
    pm = a.copy(); pm[..., :3] *= pm[..., 3:4]
    M = np.float32([[k, 0, n / 2 - cx * k], [0, k, n / 2 - cy * k]])
    r = cv2.warpAffine(pm, M, (n, n), flags=cv2.INTER_AREA, borderValue=0) if k >= 0.5 else \
        cv2.warpAffine(cv2.resize(pm, None, fx=0.5, fy=0.5, interpolation=cv2.INTER_AREA),
                       np.float32([[2 * k, 0, n / 2 - cx * k], [0, 2 * k, n / 2 - cy * k]]), (n, n), flags=cv2.INTER_AREA, borderValue=0)
    return r                                                   # premultiplie


def stack(*layers):
    out = np.zeros_like(layers[0])
    for l in layers:
        out = out * (1 - l[..., 3:4]) + l
    return out


def save(path, pm):
    al = pm[..., 3]
    rgb = np.where(al[..., None] > 1e-4, pm[..., :3] / np.maximum(al, 1e-4)[..., None], 0)
    Image.fromarray((np.dstack([np.clip(rgb, 0, 1), np.clip(al, 0, 1)]) * 255).astype(np.uint8), 'RGBA').save(path, optimize=True)


def tileable(name, fade=160):
    """rend la texture raccordable : fondu enchaine sur les bords (decalage d'une demi-tuile)"""
    t = _load(name)[..., :3]
    h, w = t.shape[:2]
    sh = np.roll(np.roll(t, w // 2, 1), h // 2, 0)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    dx = np.minimum(xx, w - 1 - xx); dy = np.minimum(yy, h - 1 - yy)
    wgt = np.clip(np.minimum(dx, dy) / fade, 0, 1)[..., None]   # 1 au centre, 0 sur les bords -> les bords viennent de la copie decalee
    return t * wgt + sh * (1 - wgt)
