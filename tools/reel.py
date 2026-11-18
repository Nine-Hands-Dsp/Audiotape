"""Tolana - bobine NAB en aluminium (10,5 pouces) : calque qui tourne + calque fixe (lumiere en haut a gauche a 45 deg).

Calque tournant : flasque avant (aluminium tourne, satine), trois fenetres, galette de bande, flasque arriere,
adaptateur NAB noir a trois ergots. Eclairage symetrique (independant de l'angle) pour que rien ne "tourne avec la lumiere".
Calque fixe : couronne exterieure polie, bague de moyeu polie et capuchon du plateau, invariants par rotation :
ils portent les reflets coniques dans la direction de la lumiere, qui restent donc immobiles quand la bobine tourne.
"""
import numpy as np, cv2
from art_common import L, HV, normals, cover

RING_IN, RING_HUB0, RING_HUB1, CAP = 0.895, 0.195, 0.295, 0.045
WIN_R0, WIN_R1, WIN_HALF = 0.315, 0.875, np.radians(44.0)


def _win_sd(r, th, R):
    """SDF (unites) des trois fenetres en secteur arrondi"""
    sd = np.full(r.shape, 1e9, np.float32)
    rr = 0.055 * R
    for k in range(3):
        c = np.radians(-90.0 + 120.0 * k)
        d = np.angle(np.exp(1j * (th - c))).astype(np.float32)
        rc, hr = (WIN_R0 + WIN_R1) / 2 * R, (WIN_R1 - WIN_R0) / 2 * R
        qx = np.abs(r - rc) - (hr - rr)
        qy = (np.abs(d) - WIN_HALF) * np.maximum(r, 1.0) + rr
        s = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rr
        sd = np.minimum(sd, s)
    return sd


def _turned(r, R, seed, amp=1.0):
    """stries de tournage concentriques : bruit 1D indexe par le rayon"""
    g = np.random.default_rng(seed)
    n = 8192
    a = g.standard_normal(n).astype(np.float32)
    a = cv2.GaussianBlur(a.reshape(1, -1), (0, 0), 1.2).ravel() * 1.0 + \
        cv2.GaussianBlur(g.standard_normal(n).astype(np.float32).reshape(1, -1), (0, 0), 14).ravel() * 3.0
    a /= a.std()
    idx = np.clip(r / R * (n - 1), 0, n - 1).astype(np.int32)
    return amp * a[idx]


def render(R, pack, s, seed=3):
    """R : rayon (unites), pack : rayon de la galette (fraction de R), s : px par unite.
    Renvoie (rot_rgb, rot_a, fix_rgb, fix_a), images carrees de cote 2R*s."""
    n = int(round(2 * R * s))
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    x = (xx + 0.5) / s - R; y = (yy + 0.5) / s - R
    r = np.hypot(x, y); th = np.arctan2(y, x)
    aa = 0.6 / s
    disc = cover(r - R, aa)

    # ---------------- hauteurs (unites) : bourrelet exterieur, bague de moyeu, fenetres
    win = _win_sd(r, th, R)
    win_in = cover(win, aa)                                        # 1 dans les fenetres
    h = np.zeros_like(r)
    t = np.clip((r / R - 0.955) / 0.045, 0, 1)
    h += 3.2 * np.clip(np.sin(np.pi * t), 0, 1) ** 0.8 * (r <= R)   # bourrelet arrondi du bord
    h += 0.9 * np.clip((r / R - RING_IN) / 0.008, 0, 1) * (r / R < 0.957)   # couronne usinee legerement en relief
    hub = np.clip((RING_HUB1 - r / R) / 0.006, 0, 1) * np.clip((r / R - RING_HUB0) / 0.006, 0, 1)
    h += 1.4 * hub
    # chanfrein des fenetres (vers le bas en entrant dans la fenetre)
    h -= 1.6 * np.clip((0.9 - win) / 1.8, 0, 1)

    nrm = normals(h, s)

    # ---------------- flasque avant : aluminium tourne
    turned = _turned(r, R, seed)
    alb_sat = 0.60 + 0.018 * turned                                 # zone des rayons : satine
    alb_pol = 0.66 + 0.012 * turned                                 # couronnes polies
    pol = np.clip((r / R - RING_IN) / 0.004, 0, 1) + hub
    pol = np.clip(pol, 0, 1)
    alb = alb_sat * (1 - pol) + alb_pol * pol

    # eclairage symetrique du calque tournant (lumiere zenithale + petite ambiance)
    up = nrm[..., 2]
    lit_sym = (0.50 + 0.52 * up ** 3) * alb
    # chanfrein des fenetres : leger liseré clair sur l'arete, flanc sombre
    edge = np.exp(-((win + 0.5) / 0.7) ** 2)
    lit_sym = lit_sym + 0.10 * edge * (win > -1.5)
    wall = np.clip((-win) / 1.6, 0, 1) * (win < 0) * (win > -2.0)
    lit_sym = lit_sym * (1 - 0.45 * wall)
    # reflet moyen du tournage (independant de l'angle)
    lit_sym = lit_sym + 0.05 * (1 - pol)

    # ---------------- vue a travers les fenetres : galette ou flasque arriere
    P = pack * R
    rr_t = _turned(r, R, seed + 7, 1.0)
    tape = np.dstack([0.155 + 0.012 * rr_t, 0.108 + 0.009 * rr_t, 0.080 + 0.007 * rr_t])
    # brillance douce de la galette (symetrique) et bord exterieur un peu plus clair (tranche de bande)
    tape *= (0.92 + 0.10 * np.exp(-((r - P * 0.6) / (0.4 * P)) ** 2))[..., None]
    rimline = np.exp(-((r - P + 0.6) / 0.9) ** 2)
    tape += 0.06 * rimline[..., None]
    back = (0.215 + 0.010 * _turned(r, R, seed + 11))                # flasque arriere, cote interieur, dans l'ombre
    back = np.dstack([back, back, back * 1.02])
    inside = cover(r - P, aa)[..., None]
    view = tape * inside + back * (1 - inside)
    # occlusion pres des bords de fenetre (le flasque avant est devant)
    ao = 1 - 0.55 * np.exp(-np.clip(-win, 0, None) / 5.5)
    # ombre du flasque avant sur la galette : douce, symetrique
    view = view * ao[..., None]
    # moyeu central visible a travers ? non : fenetres entre 0.315 et 0.875 R

    # ---------------- adaptateur NAB noir (tourne) + plateau
    nab = cover(r - 0.185 * R, aa)
    slots = np.zeros_like(r)
    for k in range(3):
        c = np.radians(-90.0 + 120.0 * k + 60.0)
        px, py = np.cos(c), np.sin(c)
        u = x * px + y * py; v = -x * py + y * px
        sd = np.maximum(np.abs(v) - 0.022 * R, np.abs(u - 0.135 * R) - 0.045 * R)
        slots = np.maximum(slots, cover(sd, aa))
    nab_col = 0.075 + 0.04 * np.clip(1 - r / (0.185 * R), 0, 1) + 0.02 * up
    nab_col = nab_col * (1 - 0.6 * slots) + 0.02 * slots

    rgb = np.dstack([lit_sym, lit_sym, lit_sym * 1.015])
    rgb = rgb * (1 - win_in[..., None]) + view * win_in[..., None]
    rgb = rgb * (1 - nab[..., None]) + nab_col[..., None] * nab[..., None]
    # liseré du bord des fenetres (anti-crenelage net)
    rot_rgb, rot_a = np.clip(rgb, 0, 1), disc

    # ---------------- calque fixe : couronne polie, bague de moyeu, capuchon (eclairage directionnel)
    ndl = np.clip(nrm @ L, 0, 1); ndh = np.clip(nrm @ HV, 0, 1)
    theta_l = np.arctan2(L[1], L[0])
    cone = np.abs(np.cos(th - theta_l)) ** 10                      # reflets coniques du tournage, sur la diagonale
    fixed = alb_pol * (0.42 + 0.60 * ndl) + 0.42 * ndh ** 40 + 0.20 * cone * (0.7 + 0.3 * ndl)
    # sur la diagonale cote lumiere un peu plus fort que cote oppose
    side = 0.5 + 0.5 * np.cos(th - theta_l)
    fixed += 0.06 * cone * side
    capm = cover(r - CAP * R, aa)
    cap_n = np.clip(1 - (r / (CAP * R)) ** 2, 0, 1)
    cz = np.sqrt(cap_n); cx_ = x / (CAP * R); cy_ = y / (CAP * R)
    cn = np.dstack([cx_, cy_, cz + 1e-3]); cn /= np.linalg.norm(cn, axis=2, keepdims=True)
    cap = 0.30 + 0.45 * np.clip(cn @ L, 0, 1) + 0.9 * np.clip(cn @ HV, 0, 1) ** 60
    fixed = fixed * (1 - capm) + cap * capm
    outer = cover(-(r / R - RING_IN) * R, aa) * disc
    hubm = cover(-(r / R - RING_HUB0) * R, aa) * cover((r / R - RING_HUB1) * R, aa)
    fa = np.clip(outer + hubm + capm, 0, 1)
    fix_rgb = np.dstack([fixed, fixed, fixed * 1.015])
    return rot_rgb, rot_a, np.clip(fix_rgb, 0, 1), fa
