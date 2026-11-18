"""Tolana (NINE HANDS | DSP) - outils communs du visuel : grille, SDF, bruit, eclairage (lumiere en haut a gauche a 45 deg)."""
import numpy as np, cv2

AS = 2                      # pixels par unite (image 3200 x 2000 pour un repere 1600 x 1000)
UW, UH = 1600, 1000
W, H = UW * AS, UH * AS

# lumiere : azimut exact sur la diagonale haut-gauche (meme decalage en x et en y), elevation ~45 deg
L = np.array([-1.0, -1.0, 1.35]); L /= np.linalg.norm(L)
V = np.array([0.0, 0.0, 1.0]); HV = (L + V) / np.linalg.norm(L + V)


def grid(w, h, ox=0.0, oy=0.0, s=AS):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    return ox + (xx + 0.5) / s, oy + (yy + 0.5) / s


def rrect_sd(x, y, x0, y0, w, h, r):
    cx, cy = x0 + w / 2, y0 + h / 2
    qx = np.abs(x - cx) - (w / 2 - r); qy = np.abs(y - cy) - (h / 2 - r)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def circ_sd(x, y, cx, cy, r):
    return np.hypot(x - cx, y - cy) - r


def seg_sd(x, y, ax, ay, bx, by):
    px, py = x - ax, y - ay; dx, dy = bx - ax, by - ay
    t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(px - t * dx, py - t * dy)


def cover(sd, aa):
    """couverture anti-crenelee d'une SDF (en unites) ; aa = demi-largeur de transition en unites"""
    return np.clip(0.5 - sd / (2 * aa), 0, 1)


def fbm(shape, scales, amps, seed=0):
    r = np.random.default_rng(seed); out = np.zeros(shape, np.float32)
    for s, a in zip(scales, amps):
        n = r.standard_normal((max(2, shape[0] // s + 2), max(2, shape[1] // s + 2))).astype(np.float32)
        out += a * cv2.resize(n, (shape[1], shape[0]), interpolation=cv2.INTER_CUBIC)
    return out


def brushed(shape, seed, length_px=900, amp=1.0, fine=0.5):
    """brossage horizontal : bruit etire le long de x (sans motif repete)"""
    r = np.random.default_rng(seed)
    h, w = shape
    n = r.standard_normal((h, w + length_px)).astype(np.float32)
    k = np.ones((1, length_px // 6), np.float32) / (length_px // 6)
    a = cv2.filter2D(n, -1, k, borderType=cv2.BORDER_REFLECT)[:, length_px // 2: length_px // 2 + w]
    a = a / (a.std() + 1e-6)
    b = cv2.filter2D(r.standard_normal((h, w + 120)).astype(np.float32), -1, np.ones((1, 40), np.float32) / 40,
                     borderType=cv2.BORDER_REFLECT)[:, 60:60 + w]
    b = b / (b.std() + 1e-6)
    return amp * (0.65 * a + 0.35 * b) + fine * r.standard_normal((h, w)).astype(np.float32) * 0.35


def normals(hgt, s=AS):
    """normales d'un champ de hauteurs (en unites)"""
    gy, gx = np.gradient(hgt * s)
    n = np.dstack([-gx, -gy, np.ones_like(hgt)])
    return n / np.linalg.norm(n, axis=2, keepdims=True)


def shade(n, rough=24.0, spec=0.35, amb=0.42, dif=0.62):
    ndl = np.clip(n @ L, 0, 1)
    ndh = np.clip(n @ HV, 0, 1)
    return amb + dif * ndl, spec * ndh ** rough


def ambient_45(x, y, w=UW, h=UH):
    """eclairage d'ambiance de facade (regle de l'utilisateur) : plus fort en haut a gauche, decroit vers le bas a droite,
    + reflet satine en bande perpendiculaire a la lumiere (x + y = cte)"""
    t = ((x / w) + (y / h)) / 2.0                     # 0 en haut a gauche, 1 en bas a droite (diagonale exacte a 45 deg)
    gain = 1.10 - 0.24 * t
    d = (x + y) - 0.36 * (w + h)
    band = np.exp(-(d / (0.16 * (w + h))) ** 2) * (12.0 / 255.0)
    return gain, band


def soft_shadow(mask, dx_u, dy_u, blur_u, s=AS):
    m = cv2.warpAffine(mask.astype(np.float32), np.float32([[1, 0, dx_u * s], [0, 1, dy_u * s]]),
                       (mask.shape[1], mask.shape[0]), borderValue=0)
    return cv2.GaussianBlur(m, (0, 0), max(0.5, blur_u * s))


def over(dst_rgb, src_rgb, a):
    a = a[..., None] if a.ndim == 2 else a
    return dst_rgb * (1 - a) + src_rgb * a


def save_rgba(path, rgb, a):
    from PIL import Image
    out = np.dstack([np.clip(rgb, 0, 1) * 255, np.clip(a, 0, 1) * 255]).astype(np.uint8)
    Image.fromarray(out, 'RGBA').save(path, optimize=True)


def save_rgb(path, rgb):
    from PIL import Image
    Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8), 'RGB').save(path, optimize=True)
