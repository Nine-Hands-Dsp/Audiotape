"""
TOLANA (NINE HANDS | DSP) - visuel du plugin, entierement synthetise : magnetophone a bobines de studio.

Repere du plugin : 1600 x 1000 unites ("100 %"), image de fond 3200 x 2000 px (2 px par unite), plein cadre.
Une seule lumiere, en haut a gauche a 45 deg : ombres vers le bas a droite, eclairage d'ambiance de facade a 45 deg.
Textes, graduations, cadrans des VU-metres et logo : vectoriels (dessines par le plugin, Poppins + SVG officiel).
Sorties (racine du depot) :
  background.png        facade sans textes ni pieces mobiles
  reel_full_rot.png     bobine gauche (galette pleine), calque qui tourne
  reel_low_rot.png      bobine droite (galette basse), calque qui tourne
  reel_fix.png          couronne / moyeu / capuchon polis, calque fixe pose sur les deux bobines
  vu_lamp.png           eclairage ambre des cadrans (dose par l'allumage et le reglage Glow)
  vu_glass.png          reflets fixes des vitres des VU-metres
  btn_up.png / btn_down.png   touches de transport (PLAY, NR, LINK)
  led_on.png / led_halo.png   voyant allume + halo sur la facade
  knob_*.png            calques du potard (nh::Knob) : shadow, cap, marker, highlight
  tools/layout.json, Layout.h
Usage : python3 tools/make_art.py
"""
import os, sys, json, math
import numpy as np, cv2
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from art_common import *
import reel, gpt_pieces as GP
import photo_controls as PC

# ------------------------------------------------------------------ geometrie (unites du plugin)
SPLIT = 600.0                                  # separation platine / panneau electronique (barre chromee)
REEL_R = 228.0
REEL_L, REEL_RT = (410.0, 290.0), (1190.0, 290.0)
PACK_L, PACK_R = 0.80, 0.53
ROLL_L, ROLL_R, ROLL_RAD = (606.0, 492.0), (994.0, 492.0), 16.0
HPLATE = (652.0, 404.0, 296.0, 150.0)
HB_W, HB_X0, HB_Y0 = 420.0, 590.0, 388.0       # bloc de tetes photo : 1774 px -> 400 unites
ROLLER_D = 52.0
ROLL_PL, ROLL_PR = (540.0, 556.0), (1060.0, 556.0)     # galets de renvoi (bras de tension)
TAPE_Y = ROLL_L[1] + ROLL_RAD                  # la bande passe sous les galets puis devant les tetes
HEADS = [(722.0, 'erase'), (800.0, 'record'), (868.0, 'play')]
HEAD_W, HEAD_TOP = 36.0, 458.0
CAPSTAN = (926.0, TAPE_Y - 6.8); PINCH = (926.0, TAPE_Y + 24.5); PINCH_R = 23.0
GUIDE_L, GUIDE_R = (676.0, TAPE_Y - 9.3), (956.0, TAPE_Y - 9.3)
HOOD = (690.0, 418.0, 220.0, 40.0)             # capot des tetes (derriere elles)

VU_W, VU_H = 262.0, 150.0
VU_C = [(652.0, 706.0), (948.0, 706.0)]
VU_FACE = (236.0, 122.0)
SEL_C, SEL_R = (300.0, 706.0), 46.0
BTN = [(1206.0, 714.0, 'PLAY'), (1310.0, 714.0, 'NR'), (1414.0, 714.0, 'LINK')]
BTN_W, BTN_H = 74.0, 50.0
LED_DY, LED_R = -46.0, 6.5
KNOB_Y, KNOB_R = 896.0, 38.0
KNOBS = ['INPUT', 'BIAS', 'BUMP', 'TONE', 'WOW', 'FLUTTER', 'HISS', 'AGE', 'MIX', 'OUTPUT']
KNOB_X = [150.0 + i * (1300.0 / 9.0) for i in range(10)]
GROUPS = [('RECORD', 0, 3), ('TRANSPORT', 4, 5), ('TAPE', 6, 7), ('OUTPUT', 8, 9)]
PILL = (600.0, 22.0, 400.0, 38.0)
NAME_C = (800.0, 268.0)
LOGO_C, LOGO_W = (800.0, 352.0), 150.0

x, y = grid(W, H)


def tangent_lower(c1, r1, c2, r2):
    """tangente exterieure 'du dessous' entre deux cercles (la bande passe sous les deux)"""
    (x1, y1), (x2, y2) = c1, c2
    dx, dy = x2 - x1, y2 - y1; d = math.hypot(dx, dy)
    best = None
    for sgn in (1, -1):
        a = math.atan2(dy, dx); b = math.acos((r1 - r2) / d)
        ang = a + sgn * b
        nx, ny = math.cos(ang), math.sin(ang)
        p1 = (x1 + r1 * nx, y1 + r1 * ny); p2 = (x2 + r2 * nx, y2 + r2 * ny)
        if best is None or (p1[1] + p2[1]) > (best[0][1] + best[1][1]): best = (p1, p2)
    return best


def main():
    # ============================================================== platine (haut) : aluminium anthracite brosse
    rgb = np.zeros((H, W, 3), np.float32)
    plate = y < SPLIT
    br = brushed((H, W), 11, 1400, 1.0, 0.6)
    base_top = np.array([0.205, 0.210, 0.222])
    base_bot = np.array([0.112, 0.116, 0.124])
    top = plate_texture(base_top)
    grain = fbm((H, W), [3, 9], [0.5, 0.3], 4)
    bot = base_bot[None, None, :] * (1 + 0.03 * grain[..., None]) + 0.004 * fbm((H, W), [120, 400], [1, 1], 9)[..., None]
    rgb[:] = np.where(plate[..., None], top, bot)

    hgt = np.zeros((H, W), np.float32)
    shadow = np.zeros((H, W), np.float32)            # obscurcissement total (0..1)
    ao = np.zeros((H, W), np.float32)

    # ---------------- barre chromee de separation
    t = (y - (SPLIT - 7)) / 14.0
    bar = (t >= 0) & (t <= 1)
    hb = np.where(bar, 4.0 * np.sqrt(np.clip(1 - (2 * t - 1) ** 2, 0, 1)), 0)
    nb = normals(hb)
    d_, s_ = shade(nb, rough=60, spec=1.1, amb=0.25, dif=0.55)
    chrome = 0.55 * d_ + s_ + 0.10 * np.sin(t * 9.0)
    rgb = np.where(bar[..., None], np.clip(chrome, 0, 1)[..., None] * np.array([1, 1, 1.02]), rgb)
    shadow += soft_shadow(bar.astype(np.float32), 2.0, 2.0, 2.0) * 0.6 * (~bar)

    # ---------------- ombres des bobines (posees ~3 cm au-dessus de la platine)
    for c in (REEL_L, REEL_RT):
        m = cover(circ_sd(x, y, c[0], c[1], REEL_R), 0.5)
        shadow += soft_shadow(m, 13.0, 13.0, 14.0) * 0.62
        shadow += soft_shadow(cover(circ_sd(x, y, c[0], c[1], REEL_R * 0.2), 0.5), 4, 4, 5) * 0.3
    # moteurs : collerette sous la bobine (visible seulement par l'ombre), rien d'autre

    # ---------------- ombres des pieces photo (bloc de tetes, galets) : posees apres l'eclairage d'ambiance
    pieces = transport_pieces()
    for (prgb, pa, ox, oy) in pieces:
        m = np.zeros((H, W), np.float32)
        h_, w_ = pa.shape
        m[oy:oy + h_, ox:ox + w_] = pa
        shadow += soft_shadow(m, 6, 6, 7) * 0.55 * (1 - m)

    # ============================================================== panneau electronique
    # ---------------- VU-metres : cadre noir en relief, bague chromee, cadran creme (sans texte)
    lamp = np.zeros((H, W), np.float32)
    glass = np.zeros((H, W, 4), np.float32)
    for (cx, cy) in VU_C:
        x0, y0 = cx - VU_W / 2, cy - VU_H / 2
        sd = rrect_sd(x, y, x0, y0, VU_W, VU_H, 10)
        m = cover(sd, 0.5)
        shadow += soft_shadow(m, 6, 6, 8) * 0.65 * (1 - m)
        hb_ = np.clip(-sd / 5.0, 0, 1) * 5.0
        nn = normals(hb_)
        dd, ss = shade(nn, rough=20, spec=0.25, amb=0.40, dif=0.55)
        col = 0.065 * dd + 0.6 * ss
        rgb = over(rgb, np.dstack([col, col, col * 1.04]), m)
        fw, fh = VU_FACE
        sdf = rrect_sd(x, y, cx - fw / 2, cy - fh / 2, fw, fh, 5)
        ring = cover(sdf - 3.5, 0.5) * (1 - cover(sdf, 0.5))
        hr = np.clip(1 - np.abs(sdf + 0 - 1.75) / 1.75, 0, 1) * 2.0
        nr = normals(hr * ring)
        dd, ss = shade(nr, rough=60, spec=1.2, amb=0.3, dif=0.5)
        rc = 0.5 * dd + ss
        rgb = over(rgb, np.dstack([rc, rc, rc * 1.02]), ring)
        face = cover(sdf, 0.5)
        u = (x - cx) / (fw / 2); v = (y - cy) / (fh / 2)
        paper = np.array([0.905, 0.865, 0.745])
        fcol = paper[None, None, :] * (1 + 0.012 * fbm((H, W), [2, 7], [1, 0.6], 21)[..., None])
        # ombre interieure du cadre sur le cadran (lumiere en haut a gauche) + vignettage
        inner = np.clip(1 - (-sdf) / 14.0, 0, 1) ** 2
        lshadow = np.clip(1 - np.clip(x - (cx - fw / 2), 0, None) / 18.0, 0, 1) * 0.5 + \
                  np.clip(1 - np.clip(y - (cy - fh / 2), 0, None) / 18.0, 0, 1) * 0.5
        fcol = fcol * (1 - 0.30 * inner[..., None] - 0.25 * lshadow[..., None] * face[..., None])
        fcol = fcol * (1 - 0.10 * (u ** 2 + v ** 2))[..., None]
        rgb = over(rgb, fcol, face)
        # lampe ambre : eclairage par le bas du cadran (deux lampes derriere le cadre)
        lmp = np.exp(-((u) ** 2) / 0.9) * np.clip(0.35 + 0.65 * (v + 1) / 2, 0, 1)
        lamp = np.maximum(lamp, lmp * face)
        # vitre : reflet en biseau en haut a gauche + liseré
        gl = np.clip(1 - np.abs((u + v * 0.9) + 0.75) / 0.55, 0, 1) ** 1.6 * 0.20 * face
        gl += np.exp(-((sdf + 1.2) / 1.0) ** 2) * 0.10 * (u + v < 0) * face
        glass[..., :3] = np.maximum(glass[..., :3], 1.0)
        glass[..., 3] = np.maximum(glass[..., 3], gl)

    # ---------------- selecteur de format : cuvette usinee sous le potard
    for (cx, cy, rr_) in [(SEL_C[0], SEL_C[1], SEL_R + 6)] + [(kx, KNOB_Y, KNOB_R + 5) for kx in KNOB_X]:
        sd = circ_sd(x, y, cx, cy, rr_)
        m = cover(sd, 0.5)
        hc = -np.clip(-sd / 2.5, 0, 1) * 1.5 * m
        nn = normals(hc)
        dd, ss = shade(nn, rough=30, spec=0.25)
        rgb = rgb * (1 - 0.25 * m[..., None]) + (0.02 * (dd - 0.8))[..., None] * m[..., None]

    # ---------------- touches de transport : puits rectangulaires
    for (bx, by, _) in BTN:
        sd = rrect_sd(x, y, bx - BTN_W / 2 - 5, by - BTN_H / 2 - 5, BTN_W + 10, BTN_H + 10, 9)
        m = cover(sd, 0.5)
        wall = np.clip(1 - (-sd) / 5.0, 0, 1) * m
        lsh = np.clip(1 - np.clip(x - (bx - BTN_W / 2 - 5), 0, None) / 7.0, 0, 1) + \
              np.clip(1 - np.clip(y - (by - BTN_H / 2 - 5), 0, None) / 7.0, 0, 1)
        rgb = rgb * (1 - (0.55 * m + 0.25 * np.clip(lsh, 0, 1) * m)[..., None])
        edge = np.exp(-((sd - 0.4) / 0.6) ** 2) * ((x - bx) + (y - by) > 0)
        rgb = rgb + 0.10 * edge[..., None]
        # bague de LED (lentille eteinte)
        lx, ly = bx, by + LED_DY
        sd2 = circ_sd(x, y, lx, ly, LED_R + 3.0)
        m2 = cover(sd2, 0.5)
        hr = np.sqrt(np.clip(1 - ((np.hypot(x - lx, y - ly) - (LED_R + 1.5)) / 1.5) ** 2, 0, 1)) * 2.0 * m2
        nn = normals(hr)
        dd, ss = shade(nn, rough=60, spec=1.1, amb=0.30, dif=0.5)
        ringc = 0.55 * dd + ss
        shadow += soft_shadow(m2, 1.8, 1.8, 1.6) * 0.5 * (1 - m2)
        rgb = over(rgb, np.dstack([ringc, ringc, ringc * 1.02]), m2)
        lens = cover(circ_sd(x, y, lx, ly, LED_R), 0.4)
        rr_ = np.hypot(x - lx, y - ly) / LED_R
        off = np.dstack([0.16 + 0.05 * (1 - rr_), 0.075 + 0.02 * (1 - rr_), 0.03 + 0 * rr_])
        dome = np.exp(-(((x - lx + 2.2) ** 2 + (y - ly + 2.2) ** 2) / 2.2)) * 0.55
        rgb = over(rgb, off + dome[..., None], lens)

    # ============================================================== eclairage d'ambiance a 45 deg + ombres
    gain, band = ambient_45(x, y)
    rgb = rgb * gain[..., None] + band[..., None]
    rgb = rgb * (1 - np.clip(shadow, 0, 0.85))[..., None]
    for (prgb, pa, ox, oy) in pieces:
        h_, w_ = pa.shape
        rgb[oy:oy + h_, ox:ox + w_] = over(rgb[oy:oy + h_, ox:ox + w_], prgb, pa)
    rgb = draw_tape(rgb)
    rgb = np.clip(rgb, 0, 1)
    save_rgb(os.path.join(ROOT, 'background.png'), rgb)

    # ============================================================== calques
    s = AS
    reel_layers()

    # lampe des VU : calque alpha (lumiere ajoutee seulement), recadre sur la zone des deux cadrans
    vx0, vy0 = int((VU_C[0][0] - VU_W / 2) * s), int((VU_C[0][1] - VU_H / 2) * s)
    vx1, vy1 = int((VU_C[1][0] + VU_W / 2) * s), int((VU_C[1][1] + VU_H / 2) * s)
    amber = np.array([1.0, 0.70, 0.30])
    la = np.clip(lamp[vy0:vy1, vx0:vx1] * 0.55, 0, 1)
    save_rgba(os.path.join(ROOT, 'vu_lamp.png'), np.broadcast_to(amber, la.shape + (3,)), la)
    save_rgba(os.path.join(ROOT, 'vu_glass.png'), glass[vy0:vy1, vx0:vx1, :3], glass[vy0:vy1, vx0:vx1, 3])

    # touches (haut / enfoncee) : plastique gris clair satine, arrondies
    n = int(round((BTN_W + 16) * s)); m_ = int(round((BTN_H + 16) * s))
    bx_, by_ = grid(n, m_, -(BTN_W / 2 + 8), -(BTN_H / 2 + 8))
    for name, depth in (('btn_up', 0.0), ('btn_down', 1.0)):
        sd = rrect_sd(bx_, by_, -BTN_W / 2, -BTN_H / 2, BTN_W, BTN_H, 7)
        mk = cover(sd, 0.4)
        hb_ = np.clip(-sd / 6.0, 0, 1) ** 0.6 * 5.0
        nn = normals(hb_, s)
        dd, ss = shade(nn, rough=26, spec=0.35, amb=0.42, dif=0.58)
        tex = 1 + 0.01 * fbm((m_, n), [2, 6], [1, 0.5], 31)
        base = (0.70 - 0.05 * depth) * tex
        col = base * dd + ss * (1 - 0.3 * depth)
        col = col * (1 - 0.10 * ((by_ + BTN_H / 2) / BTN_H))     # degrade : plus sombre vers le bas
        col3 = np.dstack([col * 0.985, col, col * 1.015])
        sh = soft_shadow(mk, 2.6 - 2.0 * depth, 2.6 - 2.0 * depth, 2.4 - 1.2 * depth, s) * (0.55 - 0.2 * depth) * (1 - mk)
        a = np.clip(mk + sh, 0, 1)
        c = np.where(a[..., None] > 1e-4, col3 * (mk / np.maximum(a, 1e-4))[..., None], 0)
        save_rgba(os.path.join(ROOT, name + '.png'), c, a)

    # voyant allume + halo sur la facade (alpha = lumiere ajoutee seulement)
    k = int(round(LED_R * 2 * s)) + 2
    lx_, ly_ = grid(k, k, -k / (2 * s), -k / (2 * s))
    rr_ = np.hypot(lx_, ly_) / LED_R
    lens = cover((rr_ - 1) * LED_R, 0.4)
    core = np.exp(-rr_ ** 2 / 0.25)
    ledc = np.dstack([1.0 + 0 * rr_, 0.62 + 0.36 * core, 0.20 + 0.70 * core]) * (0.75 + 0.25 * (1 - rr_))[..., None]
    dome = np.exp(-(((lx_ + 2.2) ** 2 + (ly_ + 2.2) ** 2) / 2.0)) * 0.7
    save_rgba(os.path.join(ROOT, 'led_on.png'), np.clip(ledc + dome[..., None], 0, 1), lens)
    hk = int(round(80 * s))
    hx_, hy_ = grid(hk, hk, -40, -40)
    d2 = (hx_ ** 2 + hy_ ** 2)
    halo = 0.55 * np.exp(-d2 / (2 * 7.0 ** 2)) + 0.18 * np.exp(-d2 / (2 * 18.0 ** 2))
    halo *= 1 - lens.max() * 0  # le halo est pose sous le voyant
    save_rgba(os.path.join(ROOT, 'led_halo.png'), np.broadcast_to(np.array([1.0, 0.60, 0.22]), halo.shape + (3,)), np.clip(halo, 0, 1))

    # potard (photo du kit) : calques nh::Knob
    knob_layers()

    lay = {
        'unit': [UW, UH], 'split': SPLIT,
        'reelL': [*REEL_L, REEL_R], 'reelR': [*REEL_RT, REEL_R], 'packL': PACK_L, 'packR': PACK_R,
        'vu': [[c[0], c[1], VU_W, VU_H] for c in VU_C], 'vuFace': list(VU_FACE),
        'vuRect': [vx0 / s, vy0 / s, (vx1 - vx0) / s, (vy1 - vy0) / s],
        'sel': [*SEL_C, SEL_R], 'btn': [[b[0], b[1], BTN_W, BTN_H, b[2]] for b in BTN], 'ledDy': LED_DY, 'ledR': LED_R,
        'knobs': [[KNOB_X[i], KNOB_Y, KNOB_R, KNOBS[i]] for i in range(10)], 'groups': GROUPS,
        'pill': PILL, 'name': NAME_C, 'logo': [*LOGO_C, LOGO_W],
    }
    json.dump(lay, open(os.path.join(HERE, 'layout.json'), 'w'), indent=1)
    print('ok')


def knob_layers():
    """potard noir du kit : chapeau (sans repere, sans reflets), repere, reflets fixes, ombre centree (1024 px)"""
    N = 1024
    k = (N * 0.5 / 1.25) / PC.KNOB_RPX                     # potard de rayon N/2.5 dans le carre
    clean = PC.knob_clean()
    rgb, a = PC._place(clean, PC.KNOB_C, k, N)
    rgb = rgb / 255.0
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    dx, dy = xx + 0.5 - N / 2, yy + 0.5 - N / 2
    r = np.hypot(dx, dy); th = np.arctan2(dy, dx)
    lum = rgb.mean(2)
    # chapeau = moyenne angulaire (profil radial), reflets = ecart a cette moyenne (calque fixe)
    nb = 512
    ri = np.clip(r / (N / 2) * (nb - 1), 0, nb - 1).astype(np.int32)
    wsum = np.bincount(ri.ravel(), weights=(a).ravel(), minlength=nb)
    prof = np.stack([np.bincount(ri.ravel(), weights=(rgb[..., c] * a).ravel(), minlength=nb) / np.maximum(wsum, 1e-6) for c in range(3)], -1)
    avg = prof[ri]
    cap_rgb = avg
    pl = lum; al = avg.mean(2)
    up = pl > al
    hi_a = np.where(up, (pl - al) / np.maximum(1 - al, 1e-3), (al - pl) / np.maximum(al, 1e-3))
    hi_c = np.where(up[..., None], 1.0, 0.0) * np.ones(3)
    # reflets limites a la face du chapeau : la jupe (bord) garde son profil moyen, sans les defauts de la photo
    Rk = N / 2.5
    face = np.clip((0.86 * Rk - r) / (0.04 * Rk), 0, 1)
    save_rgba(os.path.join(ROOT, 'knob_cap.png'), cap_rgb, a)
    save_rgba(os.path.join(ROOT, 'knob_highlight.png'), hi_c, np.clip(hi_a, 0, 1) * a * face)
    # repere : trait blanc arrondi pointe vers le haut
    R = N / 2.5
    sd = seg_sd(xx + 0.5, yy + 0.5, N / 2, N / 2 - 0.50 * R, N / 2, N / 2 - 0.90 * R) - 0.034 * R
    m = cover(sd, 0.7)
    save_rgba(os.path.join(ROOT, 'knob_marker.png'), np.full((N, N, 3), 0.95), m)
    # ombre portee centree (le decalage a 45 deg est ajoute par le code)
    sh = cv2.GaussianBlur(a, (0, 0), 0.07 * R) * 0.70
    save_rgba(os.path.join(ROOT, 'knob_shadow.png'), np.zeros((N, N, 3)), sh)




def hb(px, py):
    k = HB_W / 1774.0
    return (HB_X0 + px * k, HB_Y0 + py * k)


def transport_pieces():
    """bloc de tetes + deux galets de renvoi (photos fournies), a 2 px par unite, sans agrandissement"""
    out = []
    rgb_, a_ = GP.piece('head_block.png', HB_W * AS)
    out.append((rgb_, a_, int(round(HB_X0 * AS)), int(round(HB_Y0 * AS))))
    for (cx, cy) in (ROLL_PL, ROLL_PR):
        rgb_, a_ = GP.roller(ROLLER_D * AS)
        n = a_.shape[0]
        out.append((rgb_, a_, int(round(cx * AS - n / 2)), int(round(cy * AS - n / 2))))
    return out


def plate_texture(base):
    """texture brossee fournie, raccordee sans couture, ramenee a la teinte anthracite (sans agrandissement)"""
    t = GP.tileable('plate_texture.png')
    th, tw = t.shape[:2]
    reps = (int(np.ceil(H / th)) + 1, int(np.ceil(W / tw)) + 1)
    big = np.tile(t, (reps[0], reps[1], 1))[:H, :W]
    lum = big.mean(2, keepdims=True)
    m = lum.mean()
    return base[None, None, :] * (1 + 0.55 * (lum - m) / m)


# ---------------------------------------------------------------- passage de la bande (mesures prises sur les photos)
# Chaque guide est un cylindre vu en legere plongee : on note le centre de son disque superieur, le centre de sa
# section a la hauteur de la bande (plus bas a l'ecran) et son rayon. La bande est un ruban vertical (6,35 mm) qui
# epouse chaque cylindre ; la partie qui passe derriere un cylindre est cachee par lui.
TAPE_H = 5.4                                   # hauteur apparente du ruban (unites)


def _guides():
    k = HB_W / 1774.0
    kr = ROLLER_D / 1176.0                     # galet : photo recadree sur 1176 px
    G = []
    def cyl(name, top, mid, r, pref, sil_bottom=None):
        G.append(dict(name=name, top=top, mid=mid, r=r, pref=pref, bot=sil_bottom or mid))
    for cx, cy, pref in ((ROLL_PL[0], ROLL_PL[1], (-0.55, 0.84)), ):
        cyl('rollL', (cx - 6.5 * kr, cy - 135.5 * kr), (cx - 6.5 * kr, cy - 51.5 * kr), 458 * kr, pref, (cx - 6.5 * kr, cy + 4.5 * kr))
    cyl('postL', hb(105, 465), hb(105, 562), 46 * k, (0.0, 1.0), hb(108, 595))
    # faces des tetes : la bande s'appuie devant les trois tetes, au meme niveau (entrees / sorties du bloc de tetes)
    fy = hb(0, 615)[1]
    for nm, xx_ in (('headsL', hb(352, 0)[0]), ('headsR', hb(1062, 0)[0])):
        G.append(dict(name=nm, top=(xx_, fy), mid=(xx_, fy), r=0.01, pref=(0.0, 1.0), bot=(xx_, fy)))
    cyl('postR', hb(1228, 485), hb(1229, 579), 45 * k, (0.75, 0.66), hb(1230, 610))
    cyl('pinch', hb(1382, 400), hb(1382, 445), 118 * k, (0.7, 0.7), hb(1382, 452))
    cyl('capstan', hb(1612, 495), hb(1612, 589), 131 * k, (0.0, -1.0), hb(1612, 620))
    cx, cy = ROLL_PR
    cyl('rollR', (cx - 6.5 * kr, cy - 135.5 * kr), (cx - 6.5 * kr, cy - 51.5 * kr), 458 * kr, (0.55, 0.84), (cx - 6.5 * kr, cy + 4.5 * kr))
    pinch = dict(name='pinch', top=hb(1382, 400), mid=hb(1382, 445), r=118 * k, bot=hb(1382, 452))
    return G, pinch


def _tangents(c1, r1, c2, r2):
    out = []
    dx, dy = c2[0] - c1[0], c2[1] - c1[1]; d = math.hypot(dx, dy); base = math.atan2(dy, dx)
    for s1 in (1, -1):
        for s2 in (1, -1):
            q = (s1 * r1 - s2 * r2) / d
            if abs(q) > 1: continue
            for sg in (1, -1):
                ang = base + sg * math.acos(q)
                n = (math.cos(ang), math.sin(ang))
                out.append(((c1[0] + s1 * r1 * n[0], c1[1] + s1 * r1 * n[1]), (c2[0] + s2 * r2 * n[0], c2[1] + s2 * r2 * n[1])))
    return out


def tape_path():
    """polyligne du ruban au niveau de la bande. Chaque element : (centre, rayon, sens d'enroulement) ;
    sens +1 = horaire a l'ecran. La bande va de la galette gauche (debitrice) a la galette droite (receptrice)."""
    G, pinch = _guides()
    dirs = {'rollL': -1, 'postL': +1, 'headsL': -1, 'headsR': -1, 'postR': -1, 'pinch': -1, 'capstan': +1, 'rollR': -1}
    el = [(REEL_L, REEL_R * PACK_L * 1.02, -1)] + [(g['mid'], g['r'], dirs[g['name']]) for g in G] + \
         [(REEL_RT, REEL_R * PACK_R * 1.02, +1)]
    def vel(n, d): return (-d * n[1], d * n[0])
    segs = []
    for (c1, r1, d1), (c2, r2, d2) in zip(el[:-1], el[1:]):
        best, bs = None, -1e9
        for a_, b_ in _tangents(c1, r1, c2, r2):
            t = (b_[0] - a_[0], b_[1] - a_[1]); ln = math.hypot(*t); t = (t[0] / ln, t[1] / ln)
            n1 = ((a_[0] - c1[0]) / r1, (a_[1] - c1[1]) / r1); n2 = ((b_[0] - c2[0]) / r2, (b_[1] - c2[1]) / r2)
            v1, v2 = vel(n1, d1), vel(n2, d2)
            sc = min(t[0] * v1[0] + t[1] * v1[1], t[0] * v2[0] + t[1] * v2[1])
            if sc > bs: best, bs = (a_, b_), sc
        segs.append(best)
    pts = [segs[0][0], segs[0][1]]
    for i in range(1, len(segs)):
        c, r, d = el[i]
        a0 = math.atan2(segs[i - 1][1][1] - c[1], segs[i - 1][1][0] - c[0])
        a1 = math.atan2(segs[i][0][1] - c[1], segs[i][0][0] - c[0])
        da = (a1 - a0) % (2 * math.pi) if d > 0 else -((a0 - a1) % (2 * math.pi))
        nseg = max(8, int(abs(da) * r / 0.6))
        for kk in range(1, nseg):
            t = a0 + da * kk / nseg
            pts.append((c[0] + r * math.cos(t), c[1] + r * math.sin(t)))
        pts += [segs[i][0], segs[i][1]]
    return pts, G, pinch


def _silhouette(g, X, Y):
    """silhouette d'un cylindre vu en plongee : disque du haut + disque du bas + corps entre les deux"""
    (tx, ty), (bx, by), r = g['top'], g['bot'], g['r'] * 1.02
    m = np.maximum(cover(circ_sd(X, Y, tx, ty, r), 0.4), cover(circ_sd(X, Y, bx, by, r), 0.4))
    body = cover(np.abs(X - (tx + bx) / 2) - r, 0.4) * (Y >= ty) * (Y <= by)
    return np.maximum(m, body)


def draw_tape(rgb):
    pts, G, pinch = tape_path()
    # zone de travail sur-echantillonnee (4x) autour de la platine
    X0, Y0, X1, Y1 = 300.0, 380.0, 1300.0, 600.0
    S = AS * 4
    w, h = int((X1 - X0) * S), int((Y1 - Y0) * S)
    cov = np.zeros((h, w), np.float32); lum = np.zeros((h, w), np.float32)
    hidden = [np.zeros((h, w), np.uint8) for _ in G]
    def P(px, py): return [int(round((px - X0) * S * 16)), int(round((py - Y0) * S * 16))]
    def behind(px_, py_):
        for gi, g in enumerate(G):
            if g['name'] in ('headsL', 'headsR'): continue
            cx_, cy_ = g['mid']
            if math.hypot(px_ - cx_, py_ - cy_) < g['r'] * 1.6 and py_ < cy_ - 0.05 * g['r']:
                return gi
        return None
    fine = [pts[0]]
    for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
        n_ = max(1, int(math.hypot(bx - ax, by - ay) / 0.6))
        fine += [(ax + (bx - ax) * j / n_, ay + (by - ay) * j / n_) for j in range(1, n_ + 1)]
    for (ax, ay), (bx, by) in zip(fine[:-1], fine[1:]):
        if math.hypot(bx - ax, by - ay) < 1e-3: continue
        poly = np.array([P(ax, ay - TAPE_H / 2), P(bx, by - TAPE_H / 2), P(bx, by + TAPE_H / 2), P(ax, ay + TAPE_H / 2)], np.int32)
        # face du ruban : eclairee selon son orientation (face tournee vers l'avant = plus claire), lumiere en haut a gauche
        dx, dy = bx - ax, by - ay; ln = math.hypot(dx, dy)
        nx, ny = -dy / ln, dx / ln
        if ny < 0: nx, ny = -nx, -ny                          # normale cote avant
        val = 0.62 + 0.30 * ny + 0.10 * (-nx)
        tgt = behind((ax + bx) / 2, (ay + by) / 2)
        bx0 = max(0, (poly[:, 0].min() >> 4) - 2); bx1 = min(w, (poly[:, 0].max() >> 4) + 3)
        by0 = max(0, (poly[:, 1].min() >> 4) - 2); by1 = min(h, (poly[:, 1].max() >> 4) + 3)
        if bx1 <= bx0 or by1 <= by0: continue
        loc = poly.copy(); loc[:, 0] -= bx0 << 4; loc[:, 1] -= by0 << 4
        m = np.zeros((by1 - by0, bx1 - bx0), np.uint8)
        cv2.fillConvexPoly(m, loc, 255, lineType=cv2.LINE_AA, shift=4)
        mf = m.astype(np.float32) / 255.0
        if tgt is not None:
            hidden[tgt][by0:by1, bx0:bx1] = np.maximum(hidden[tgt][by0:by1, bx0:bx1], m)
        lum[by0:by1, bx0:bx1] = lum[by0:by1, bx0:bx1] * (1 - mf) + val * mf
        cov[by0:by1, bx0:bx1] = np.maximum(cov[by0:by1, bx0:bx1], mf)
    # parties cachees derriere un cylindre
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    Xu, Yu = X0 + (xx + 0.5) / S, Y0 + (yy + 0.5) / S
    for g, hm in zip(G, hidden):
        if g['name'] == 'postL':
            # poteau gauche : la bande s'enroule par l'arriere (cachee par le corps du poteau)
            cov = cov * (1 - _silhouette(g, Xu, Yu))
        elif g['name'] in ('headsL', 'headsR'):
            continue
        elif hm.any():
            sil = _silhouette(g, Xu, Yu)
            cov = cov * (1 - sil * (hm.astype(np.float32) / 255.0))
    # la bande disparait sous les flasques des bobines
    for c in (REEL_L, REEL_RT):
        cov *= cover(-circ_sd(Xu, Yu, c[0], c[1], REEL_R), 0.4)
    # liseré clair sur l'arete superieure du ruban (accroche la lumiere), arete inferieure plus sombre
    top_edge = np.clip(cov - np.roll(cov, int(0.8 * S), 0), 0, 1)
    bot_edge = np.clip(cov - np.roll(cov, -int(0.8 * S), 0), 0, 1)
    small = lambda a: cv2.resize(a, (w // 4, h // 4), interpolation=cv2.INTER_AREA)
    cov_s, lum_s, te, be = small(cov), small(lum * cov), small(top_edge), small(bot_edge)
    lum_s = np.where(cov_s > 1e-3, lum_s / np.maximum(cov_s, 1e-3), 0)
    oxp, oyp = int(X0 * AS), int(Y0 * AS)
    hh, ww = cov_s.shape
    # ombre portee du ruban sur la platine (pas sur les pieces : elle reste douce)
    full = np.zeros((H, W), np.float32); full[oyp:oyp + hh, oxp:oxp + ww] = cov_s
    sh = soft_shadow(full, 2.5, 2.5, 2.2) * 0.42 * (1 - full)
    rgb = rgb * (1 - sh[..., None])
    oxide = np.array([0.37, 0.235, 0.15])                     # face oxyde brun
    col = oxide[None, None, :] * lum_s[..., None] + 0.10 * te[..., None] - 0.05 * be[..., None]
    reg = rgb[oyp:oyp + hh, oxp:oxp + ww]
    rgb[oyp:oyp + hh, oxp:oxp + ww] = over(reg, np.clip(col, 0, 1), cov_s)
    return rgb


def reel_layers():
    """bobines (pieces fournies) : flasque avant = seul calque qui tourne ; flasque arriere + galette = fond fixe de
    chaque bobine (symetriques) ; reflets de la couronne / du moyeu / du capuchon = calque fixe"""
    n = int(round(2 * REEL_R * AS))
    front = GP.disc_layer('reel_front.png', n, 1.0)
    back = GP.disc_layer('reel_back.png', n, 0.985)
    hi = GP.disc_layer('reel_highlight.png', n, 0.997)
    GP.save(os.path.join(ROOT, 'reel_front_rot.png'), front)
    GP.save(os.path.join(ROOT, 'reel_fix.png'), hi)
    for name, f, k in (('reel_L_static.png', 'pack_full.png', PACK_L), ('reel_R_static.png', 'pack_low.png', PACK_R)):
        pk = GP.disc_layer(f, n, k * 1.02)
        GP.save(os.path.join(ROOT, name), GP.stack(back, pk))


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'knob': knob_layers()
    else: main()
