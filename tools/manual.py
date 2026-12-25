# TOLANA (NINE HANDS | DSP) - notice PDF en francais, illustree avec le rendu reel du plugin (tools/render).
# Usage : python3 tools/manual.py [<dossier des captures (tools/render)>] <fichier PDF de sortie>
#   avec captures : recompose les images et les copie dans tools/manual_assets/ ;
#   sans captures : reprend les images composees de tools/manual_assets/.
# Version lue dans CMakeLists.txt. Couverture « minimale » (gabarit fixe commun a toutes les notices NINE HANDS | DSP).
import os, re, sys, json, shutil, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, NextPageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VERSION = re.search(r"project\s*\(\s*\w+\s+VERSION\s+([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
SHOTS = sys.argv[1] if len(sys.argv) > 2 else None
OUT = sys.argv[-1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "Tolana_Notice_FR_v" + VERSION + ".pdf")
TMP = os.path.dirname(os.path.abspath(OUT))
FONTS = os.path.join(ROOT, "assets", "fonts")
ASSETS = os.path.join(ROOT, "tools", "manual_assets")
LOGO_PNG = os.path.join(ROOT, "tools", "_logo_white.png")      # rendu Chromium du SVG officiel (tools/preview.py)

for n, f in (("Pop", "Poppins-Regular"), ("PopM", "Poppins-Medium"), ("PopB", "Poppins-Bold"), ("Title", "BarlowCondensed-ExtraBold")):
    pdfmetrics.registerFont(TTFont(n, os.path.join(FONTS, f + ".ttf")))

ACC = colors.HexColor("#FFB347"); ACC_L = colors.HexColor("#FFD9A0")      # ambre des lampes de Tolana
ACC_T = colors.HexColor("#B4650E")                                         # ambre fonce lisible sur fond blanc
DARK = colors.HexColor("#1C1A18"); GREY = colors.HexColor("#68625A"); LIGHT = colors.HexColor("#FBF1E2")
LAY = json.load(open(os.path.join(ROOT, "tools", "layout.json")))

NAMES = ["tl_annotated.png", "tl_playstop.png", "tl_lofi.png", "tl_glow.png", "tl_bar.png", "tl_cover.png"]
if SHOTS:
    def shot(name): return Image.open(os.path.join(SHOTS, name)).convert("RGB")
    src = shot("tl_exact_on.png")
    k = src.width / 1600.0
    marks = [(1, 160, 70), (2, 470, 515), (3, 205, 640), (4, 520, 640), (5, 1206, 640), (6, 1310, 640), (7, 1414, 640),
             (8, 60, 836), (9, 690, 836), (10, 960, 836), (11, 1260, 836), (12, 590, 40)]
    ann = src.copy(); dr = ImageDraw.Draw(ann)
    fnt = ImageFont.truetype(os.path.join(FONTS, "Poppins-Bold.ttf"), 44)
    for n, x, y in marks:
        cx, cy, r = x * k, y * k, 34
        dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 255, 255), outline=(255, 179, 71), width=6)
        dr.text((cx, cy + 1), str(n), font=fnt, fill=(28, 26, 24), anchor="mm")
    ann.resize((1600, 1000), Image.LANCZOS).save(os.path.join(TMP, NAMES[0]))

    gap = 18
    def strip(parts, path, bg=(255, 255, 255), vertical=False):
        if vertical:
            s = Image.new("RGB", (max(p.width for p in parts), sum(p.height for p in parts) + gap * (len(parts) - 1)), bg); y = 0
            for p in parts: s.paste(p, (0, y)); y += p.height + gap
        else:
            s = Image.new("RGB", (sum(p.width for p in parts) + gap * (len(parts) - 1), max(p.height for p in parts)), bg); x = 0
            for p in parts: s.paste(p, (x, 0)); x += p.width + gap
        s.save(path); return path
    def crop_u(im, box): return im.crop(tuple(int(round(v * k)) for v in box))
    stop = shot("tl_exact_stop.png")
    strip([stop.resize((800, 500), Image.LANCZOS), src.resize((800, 500), Image.LANCZOS)], os.path.join(TMP, NAMES[1]))
    shot("tl_exact_lofi.png").resize((1600, 1000), Image.LANCZOS).save(os.path.join(TMP, NAMES[2]))
    box_gl = (510, 610, 1470, 790)
    strip([crop_u(shot(n), box_gl).resize((960, 180), Image.LANCZOS) for n in ("tl_glow_25.png", "tl_glow_50.png", "tl_glow_75.png", "tl_exact_on.png")],
          os.path.join(TMP, NAMES[3]), vertical=True)
    px, py, pw, ph = LAY["pill"]
    box_bar = (px - 8, py - 8, px + pw + 8, py + ph + 8)
    strip([crop_u(shot(n), box_bar) for n in ("tl_exact_on.png", "tl_exact_status.png")], os.path.join(TMP, NAMES[4]), vertical=True)

    # ---------- couverture : la machine (format paysage, coins arrondis), reflet au sol, halo ambre tres doux ----------
    cut = src.resize((1600, 1000), Image.LANCZOS).convert("RGBA")
    m = Image.new("L", cut.size, 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, cut.width - 1, cut.height - 1), radius=26, fill=255)
    cut.putalpha(m)
    cw, ch = cut.size
    pad = int(cw * 0.16)
    canvas = Image.new("RGBA", (cw + 2 * pad, int(ch * 1.30) + pad), (0, 0, 0, 255))
    yy, xx = np.mgrid[0:canvas.height, 0:canvas.width].astype(np.float64)
    gcx, gcy = canvas.width / 2, pad + ch * 0.45
    glow = np.exp(-(((xx - gcx) / (cw * 0.62)) ** 2 + ((yy - gcy) / (ch * 0.55)) ** 2)) * 26
    edge = np.clip(np.minimum.reduce([xx, canvas.width - 1 - xx, yy, canvas.height - 1 - yy]) / (pad * 0.9), 0, 1)
    glow *= edge ** 2
    halo = np.dstack([glow * 1.0, glow * 0.70, glow * 0.28, np.full_like(glow, 255)]).astype(np.uint8)
    canvas = Image.alpha_composite(canvas, Image.fromarray(halo, "RGBA"))
    refl = cut.transpose(Image.FLIP_TOP_BOTTOM)
    ra = np.array(refl).astype(np.float64)
    fade = np.clip(1 - np.arange(refl.height) / (refl.height * 0.22), 0, 1) ** 1.6 * 0.22
    ra[..., 3] *= fade[:, None]
    canvas.alpha_composite(Image.fromarray(ra.astype(np.uint8), "RGBA"), (pad, pad + ch + 6))
    canvas.alpha_composite(cut, (pad, pad))
    canvas = canvas.crop((0, 0, canvas.width, pad + int(ch * 1.20)))
    canvas.convert("RGB").save(os.path.join(TMP, NAMES[5]))
    os.makedirs(ASSETS, exist_ok=True)
    for n in NAMES: shutil.copy(os.path.join(TMP, n), os.path.join(ASSETS, n))
annotated, playstop, lofi_img, glow_img, bar_img, cover = [os.path.join(ASSETS, n) for n in NAMES]

def img(path, width):
    im = Image.open(path); h = width * im.height / im.width
    return RLImage(path, width=width, height=h)

st = {
    "h1": ParagraphStyle("h1", fontName="PopB", fontSize=20, leading=24, textColor=ACC_T, spaceAfter=8, spaceBefore=4, keepWithNext=1),
    "h2": ParagraphStyle("h2", fontName="PopM", fontSize=13, leading=17, textColor=DARK, spaceAfter=4, spaceBefore=10, keepWithNext=1),
    "p": ParagraphStyle("p", fontName="Pop", fontSize=9.6, leading=14, textColor=DARK, spaceAfter=5),
    "tip": ParagraphStyle("tip", fontName="Pop", fontSize=9.2, leading=13, textColor=DARK, spaceAfter=4),
    "small": ParagraphStyle("small", fontName="Pop", fontSize=8.2, leading=11.5, textColor=GREY, spaceAfter=4),
    "cell": ParagraphStyle("cell", fontName="Pop", fontSize=8.4, leading=11.2, textColor=DARK),
    "cellb": ParagraphStyle("cellb", fontName="PopM", fontSize=8.4, leading=11.2, textColor=DARK),
}
def P(t, s="p"): return Paragraph(t, st[s])
def bullets(items, s="p"): return [P("&bull;&nbsp;&nbsp;" + i, s) for i in items]
def table(rows, widths, header=True):
    data = [[P(c, "cellb" if (header and r == 0) else "cell") for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.3, colors.HexColor("#EADBC6")),
             ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header: style += [("BACKGROUND", (0, 0), (-1, 0), LIGHT), ("LINEBELOW", (0, 0), (-1, 0), 0.8, ACC)]
    t.setStyle(TableStyle(style)); return t

# ---------- donnees (identiques au code livre : TapeEngine.h, PluginProcessor.cpp) ----------
# format : nom, machine, pre-accentuation, pertes, bosse, coupe-bas, souffle, pleurage/scint.
FORMATS = [("30 IPS", "Magnétophone de studio, 76 cm/s", "+4 dB @ 6 kHz", ""au-delà de 20 kHz"gt; 20 kHz", "92 Hz, +1,8 dB", "26 Hz", "−79 dBFS", "0,025 % / 0,025 %"),
           ("15 IPS", "Magnétophone de studio, 38 cm/s", "+6 dB @ 3,2 kHz", ""au-delà de 20 kHz"gt; 20 kHz", "54 Hz, +3 dB", "20 Hz", "−73 dBFS", "0,04 % / 0,045 %"),
           ("7½ IPS", "Studio / semi-pro, 19 cm/s", "+8 dB @ 1,8 kHz", "17 kHz", "38 Hz, +3,2 dB", "17 Hz", "−66 dBFS", "0,09 % / 0,10 %"),
           ("3¾ IPS", "Magnétophone domestique, 9,5 cm/s", "+10 dB @ 1,3 kHz", "12 kHz", "27 Hz, +2,6 dB", "16 Hz", "−59 dBFS", "0,20 % / 0,22 %"),
           ("CHROME", "Cassette type II (70 µs), 4,76 cm/s", "+9 dB @ 2,3 kHz", "16 kHz", "72 Hz, +1,5 dB", "28 Hz", "−57 dBFS", "0,16 % / 0,15 %"),
           ("FERRIC", "Cassette type I (120 µs), 4,76 cm/s", "+10 dB @ 1,3 kHz", "14 kHz", "66 Hz, +1,6 dB", "30 Hz", "−53 dBFS", "0,22 % / 0,20 %"),
           ("MICRO", "Microcassette (dictaphone), 2,4 cm/s", "+10 dB @ 1 kHz", "4,5 kHz", "140 Hz, +1,2 dB", "110 Hz", "−45 dBFS", "0,50 % / 0,45 %")]
PRESETS = [("Clean Master 30 IPS", "30 IPS", "Vernis de mastering presque transparent : un peu de compression et de rondeur."),
           ("Warm Master 15 IPS", "15 IPS", "Le son « bande » classique : grave plus gras (bosse de tête), aigus adoucis. Preset par défaut."),
           ("Hot Drums 15 IPS", "15 IPS", "Bande poussée (+9 dB) et sous-polarisée : batterie compressée, transitoires arrondies."),
           ("Bus Glue (parallel)", "15 IPS", "Bande saturée mélangée à 50 % au signal direct : cohésion d'un bus sans perdre les attaques."),
           ("Demo Tape 7½ IPS", "7½ IPS", "Maquette sur magnétophone semi-pro : un peu de souffle et de mouvement."),
           ("Home Deck 3¾ IPS", "3¾ IPS", "Magnétophone domestique : aigus réduits, pleurage audible, légère usure."),
           ("Chrome Cassette", "CHROME", "Cassette chrome avec réduction de bruit : propre, légèrement compressée."),
           ("Ferric Mixtape", "FERRIC", "Cassette ferrique copiée plusieurs fois : souffle, mouvement, aigus fatigués."),
           ("Lo-Fi Beats", "FERRIC", "Le son lo-fi : sombre, ondulant, poussé, souffle présent."),
           ("Dusty Pocket Tape", "FERRIC", "Baladeur aux piles faibles : pleurage marqué, bande usée, décrochages."),
           ("Dictaphone", "MICRO", "Microcassette : bande étroite, médium, souffle et instabilité."),
           ("Melted Memory", "MICRO", "Bande fondue : pleurage extrême et usure maximale, pour les effets.")]

W = A4[0] - 36 * mm
f = [NextPageTemplate("p"), Spacer(1, 1), PageBreak()]

f += [P("1. Présentation", "h1"),
      P("<b>TOLANA</b> est un VST3 NINE HANDS | DSP qui donne à n'importe quelle piste le son d'une bande magnétique : celui des "
        "<b>magnétophones de studio à bobines</b> (machines de mastering, à 30 et 15 pouces par seconde), "
        "des magnétophones semi-pro et domestiques (7½ et 3¾ IPS), des <b>cassettes</b> chrome et ferriques, et de la <b>microcassette</b> "
        "des dictaphones. Du vernis presque invisible d'une bande de mastering jusqu'au son lo-fi d'une cassette usée, tout se règle sur une façade "
        "de magnétophone dont les bobines tournent pendant la lecture."),
      P("Le moteur reproduit la physique de la bande, dans l'ordre réel : le niveau d'enregistrement attaque une <b>hystérésis magnétique</b> "
        "(modèle de Jiles-Atherton, celui des meilleures émulations), précédée de la pré-accentuation d'enregistrement ; le support ajoute ses "
        "variations de vitesse (<b>pleurage</b> et <b>scintillement</b>), son <b>souffle</b> et ses <b>décrochages</b> ; la lecture apporte la "
        "désaccentuation, les <b>pertes d'aigus</b> de la tête (entrefer, espacement), la <b>bosse de tête</b> dans le grave et le coupe-bas. "
        "Chaque format a ses propres valeurs : c'est la vitesse de défilement qui fait le caractère d'une machine."),
      P("2. Installation", "h1")]
f += bullets(["<b>Windows</b> : téléchargez <b>Tolana-VST3-Windows.zip</b> (bouton du dépôt GitHub Nine-Hands-Dsp/audiotape), décompressez-le "
              "et copiez <b>Tolana.vst3</b> dans <b>C:\\Program Files\\Common Files\\VST3\\</b>.",
              "<b>macOS</b> (universel, Apple Silicon et Intel) : téléchargez <b>Tolana-VST3-macOS.zip</b>, copiez <b>Tolana.vst3</b> dans "
              "<b>~/Library/Audio/Plug-Ins/VST3/</b>, puis lancez une fois dans le Terminal : "
              "<i>xattr -cr ~/Library/Audio/Plug-Ins/VST3/Tolana.vst3</i> (retire la quarantaine du téléchargement).",
              "<b>Reaper</b> : Options &gt; Préférences &gt; Plug-ins &gt; VST &gt; <i>Re-scan</i>. Le plugin apparaît sous le nom "
              "<b>Tolana (NINE HANDS | DSP)</b>. Pour le piloter en MIDI, la piste doit recevoir le MIDI du contrôleur."])

ov = [["N°", "Élément", "Rôle"],
      ["1", "Bobines", "Tournent dans le même sens pendant la lecture, à la vitesse du format choisi (la galette pleine plus lentement que la presque vide). "
       "Attrapez-en une à la souris pour freiner, arrêter ou faire reculer la bande, comme un vinyle (section 5)."],
      ["2", "Bloc de têtes", "Effacement, enregistrement, lecture, cabestan et galet presseur : la bande y passe comme sur une vraie machine (décoratif)."],
      ["3", "FORMAT", "Sélecteur à 7 positions : 30, 15, 7½, 3¾ IPS, CHROME, FERRIC, MICRO. Clic sur un nom, glisser ou molette ; clic droit = MIDI Learn."],
      ["4", "VU-mètres", "Niveau de sortie gauche / droite, balistique VU (300 ms), 0 VU = −18 dBFS RMS. Lampes ambrées pendant la lecture."],
      ["5", "PLAY", "Lecture / arrêt. À l'arrêt, le signal passe sans traitement (même latence, aucun clic) et les bobines s'arrêtent."],
      ["6", "NR", "Réduction de bruit façon cassette (compresseur / expanseur d'aigus)."],
      ["7", "LINK", "La sortie compense automatiquement INPUT : on règle la saturation sans changer le volume."],
      ["8", "RECORD", "INPUT, BIAS, BUMP, TONE : enregistrement et couleur."],
      ["9", "TRANSPORT", "WOW et FLUTTER : variations de vitesse."],
      ["10", "TAPE", "HISS et AGE : souffle et usure de la bande."],
      ["11", "OUTPUT", "MIX et OUTPUT."],
      ["12", "Pastille", "Barre de presets au repos (flèches, clic sur le nom = menu), ligne d'état pendant un réglage."]]
f += [PageBreak(), P("3. Vue d'ensemble de l'interface", "h1"), img(annotated, W), Spacer(1, 3 * mm),
      table(ov, [9 * mm, 26 * mm, W - 35 * mm]), PageBreak()]

f += [P("4. Les commandes en détail", "h1"), P("FORMAT : la machine et le support", "h2"),
      P("Chaque position change toute la chaîne : pré-accentuation d'enregistrement (et désaccentuation inverse à la lecture), pertes d'aigus de la tête, "
        "bosse de tête et coupe-bas, souffle, stabilité du défilement et marge avant saturation (les cassettes et la microcassette saturent plus tôt). "
        "Le niveau petit signal reste le même d'un format à l'autre : on compare les machines à volume égal.")]
fmt = [["Format", "Machine / support", "Pré-accent.", "Pertes", "Bosse de tête", "Coupe-bas", "Souffle*", "Pleurage / scint."]] + [list(r) for r in FORMATS]
f += [table(fmt, [15 * mm, 36 * mm, 21 * mm, 17 * mm, 22 * mm, 14 * mm, 15 * mm, W - 140 * mm]),
      P("* Souffle de la bande avec HISS à midi, avant la réduction de bruit ; AGE l'augmente jusqu'à +4 dB.", "small")]
knobs = [["Commande", "Plage", "Effet"],
         ["INPUT", "−18 à +18 dB (défaut +3)", "Niveau d'enregistrement. Vers +6 / +12 dB, la bande compresse, arrondit les crêtes et ajoute des harmoniques "
          "(environ 1 % de distorsion à −12 dBFS, 5 % à 0 dBFS en 30 IPS, nettement plus sur cassette)."],
         ["BIAS", "−100 à +100 (0 = nominal)", "Polarisation de la tête d'enregistrement. Sous-polarisée (à gauche) : plus brillante, plus de distorsion ; "
          "sur-polarisée (à droite) : plus douce et plus propre, aigus en retrait."],
         ["BUMP", "0 à 100 % (55 % par défaut)", "Bosse de tête : renfort du grave à la fréquence du format, avec le creux une octave au-dessus. 0 = plat, 50 % = la machine, 100 % = doublée."],
         ["TONE", "−7 à +7 dB", "Plateau aigu de lecture (2,6 kHz) pour éclaircir ou assombrir."],
         ["WOW", "0 à 100 %", "Pleurage : variations lentes de vitesse (excentricité des bobines + dérive aléatoire), jusqu'à environ 2 % de hauteur."],
         ["FLUTTER", "0 à 100 %", "Scintillement : variations rapides à la fréquence du cabestan + frottement de la bande."],
         ["HISS", "0 à 100 %", "Souffle : coupé à 0, niveau réel du format à 50 %, +12 dB à fond. Le souffle passe par la lecture (désaccentuation, NR) comme sur une vraie bande."],
         ["AGE", "0 à 100 %", "Usure : décrochages (creux de niveau et perte d'aigus de 30 à 250 ms), pertes d'aigus, niveau instable, souffle et scintillement en plus."],
         ["MIX", "0 à 100 %", "Mélange avec le signal direct. Le direct est retardé de la même latence : pas de filtrage en peigne."],
         ["OUTPUT", "−18 à +18 dB", "Niveau de sortie (s'ajoute à la compensation de LINK)."]]
f += [P("Potards", "h2"), table(knobs, [22 * mm, 36 * mm, W - 58 * mm]),
      P("Souris sur les potards : glisser vers le haut pour augmenter (<b>Maj</b> = réglage fin), molette, <b>double-clic</b> = valeur par défaut. "
        "Le sélecteur FORMAT est cranté : il résiste, puis bascule d'un cran à la fois (environ 50 pixels de glisser par cran), "
        "et la molette avance d'un cran par tour.", "small"), PageBreak()]

f += [P("5. Touches, VU-mètres et lumières", "h1")]
f += bullets(["<b>PLAY</b> : enfoncée = lecture (traitement actif, bobines en rotation, lampes des VU allumées) ; relâchée = arrêt (le son passe "
              "intact, avec la même latence, en fondu de 30 ms). Le voyant ambré au-dessus de la touche suit l'état.",
              "<b>NR</b> : réduction de bruit à compandeur : les aigus faibles sont relevés à l'enregistrement et abaissés à la lecture, ce qui "
              "baisse le souffle d'une dizaine de dB. Sur une bande usée (AGE), le décodage « respire » un peu, comme une vraie cassette.",
              "<b>LINK</b> : la sortie est baissée d'autant qu'INPUT est monté. Désactivez-le pour utiliser INPUT comme un vrai gain.",
              "<b>VU-mètres</b> : niveau du signal de sortie, balistique VU (300 ms) avec aiguille mécanique amortie ; 0 VU = −18 dBFS RMS, "
              "la référence des studios. Une aiguille qui reste dans le rouge indique un niveau de sortie élevé."])
f += [P("Scratch : les bobines à la main", "h2"),
      P("Cliquez sur une bobine et gardez le bouton enfoncé : la bande suit votre main, exactement comme un vinyle qu'on scratche. "
        "Main immobile = bande arrêtée (le son s'éteint, comme une tête de lecture sur une bande à l'arrêt) ; en tournant dans le sens "
        "de la lecture (sens inverse des aiguilles d'une montre), la bande avance plus ou moins vite, avec la hauteur qui suit ; dans l'autre sens, "
        "elle repasse <b>à l'envers</b>. L'autre bobine suit par la bande. Au lâcher, le moteur ramène la bande à sa vitesse en un tiers "
        "de seconde (effet de démarrage de bande) puis la lecture se recale en douceur sur le direct. Jusqu'à 8 secondes de bande "
        "peuvent être rejouées en arrière. Le scratch agit quand PLAY est enfoncée."),
      KeepTogether([img(playstop, W), P("À gauche : arrêt (PLAY relâchée, lampes éteintes) · À droite : lecture.", "small")]),
      P("Glow : intensité du halo des lumières", "h2"),
      P("Clic droit &gt; <b>Glow Intensity</b> : <b>25 %</b>, <b>50 %</b>, <b>75 %</b> ou <b>100 %</b> (par défaut). Le réglage dose le halo des voyants "
        "et l'éclairage des cadrans ; la source lumineuse elle-même garde son éclat. Commun à toutes les instances, enregistré sur l'ordinateur."),
      KeepTogether([img(glow_img, W * 0.5), P("Glow 25 %, 50 %, 75 % et 100 %.", "small")])]

midi = [["Commande", "Type"],
        ["Input, Bias, Bump, Tone, Wow, Flutter, Hiss, Age, Mix, Output", "Continu : 0-127 = toute la course du potard (idéal sur une pédale d'expression)."],
        ["Format", "0-127 réparti sur les 7 positions."],
        ["Play, NR, Link", "À accrochage (défaut) : 64-127 = enfoncée, 0-63 = relâchée. Momentané : chaque appui bascule."],
        ["Program Change", "Non apprenable : le programme n charge le preset usine n+1 (programme 0 = Clean Master 30 IPS)."]]
f += [P("6. MIDI", "h1"),
      P("Toutes les commandes se pilotent par un footswitch, une pédale d'expression ou un contrôleur MIDI. <b>Aucun CC n'est assigné par défaut</b> : "
        "tout passe par le <b>MIDI Learn</b>.")]
f += bullets(["<b>Clic droit sur une commande</b> (potard, sélecteur FORMAT ou l'un de ses noms, touche) : <b>MIDI Learn</b>, <b>Clear MIDI</b>, "
              "<b>Cancel MIDI Learn</b>. La ligne d'état affiche <b>MIDI LEARN</b> tant qu'elle attend ; le premier CC reçu est assigné et confirmé "
              "(<i>Wow = CC 11</i>). Un CC déjà utilisé par une autre commande lui est retiré.",
              "<b>Clic droit ailleurs &gt; MIDI</b> : Learn de chacune des 14 commandes avec son CC actuel, <b>Clear All MIDI Assignments</b>, "
              "touches MIDI à accrochage ou momentanées.",
              "Les assignations sont enregistrées avec le projet ; tous les paramètres sont aussi automatisables depuis le DAW."])
f += [KeepTogether([Spacer(1, 1 * mm), table(midi, [62 * mm, W - 62 * mm])])]

f += [P("7. Fenêtre, menus et ligne d'état", "h1")]
f += bullets(["La fenêtre s'ouvre à la taille par défaut, <b>60 %</b> tant que vous n'en choisissez pas une autre, et ne peut jamais être plus petite.",
              "Clic droit &gt; <b>Plugin Size</b> : <b>60 %</b>, <b>75 %</b> ou <b>100 %</b> ; <b>Default size</b> choisit la taille d'ouverture de toutes les "
              "nouvelles fenêtres de Tolana. On peut aussi agrandir la fenêtre par son coin, jusqu'à 150 % (proportions conservées).",
              "Les menus du clic droit s'ouvrent là où vous cliquez.",
              "La <b>barre de presets</b> et la <b>ligne d'état</b> partagent la pastille en haut de la façade. Au repos : le preset en cours (ou <i>Edited</i>). "
              "Dès qu'un réglage bouge (souris, automation, MIDI), la valeur s'affiche en direct puis s'efface ; un clic fait revenir la barre de presets."])
f += [KeepTogether([img(bar_img, 80 * mm), P("La pastille : barre de presets, puis ligne d'état pendant un réglage.", "small")])]
menu = [["Entrée", "Contenu"],
        ["Factory Presets", "les 12 presets usine (section 8)"],
        ["Load / Save User Preset", "User 1 … 9, communs à toutes les instances"],
        ["MIDI", "Learn x14 · Cancel / Clear All MIDI Assignments · touches à accrochage / momentanées · Program Change"],
        ["Plugin Size", "60 % · 75 % · 100 % · Default size"],
        ["Glow Intensity", "25 % · 50 % · 75 % · 100 % (default)"],
        ["Clic droit sur une commande", "MIDI Learn / Clear MIDI / Cancel MIDI Learn"]]
f += [KeepTogether([Spacer(1, 2 * mm), table(menu, [48 * mm, W - 48 * mm])])]

pre = [["PC", "Preset", "Format", "Caractère"]] + [[str(i), "<b>" + n + "</b>", fm, d] for i, (n, fm, d) in enumerate(PRESETS)]
f += [PageBreak(), P("8. Presets", "h1"),
      P("Les 12 presets usine sont des programmes VST3 : menu des presets du DAW, flèches et nom de la barre de presets, clic droit &gt; Factory Presets. "
        "Clic droit &gt; <b>Save User Preset</b> enregistre jusqu'à 9 presets personnels (%APPDATA%\\Nine Hands DSP\\Tolana\\ sous Windows, "
        "~/Library/Nine Hands DSP/Tolana/ sous macOS)."),
      KeepTogether([table(pre, [9 * mm, 40 * mm, 18 * mm, W - 67 * mm])]),
      Spacer(1, 3 * mm), KeepTogether([img(lofi_img, W * 0.8), P("Le preset Lo-Fi Beats (cassette ferrique).", "small")])]

f += [P("9. Conseils d'utilisation", "h1")]
f += bullets(["<b>Mix et mastering</b> : 30 ou 15 IPS, INPUT entre 0 et +6 dB, LINK activé, HISS bas : de la cohésion et du grave en plus, sans que l'effet s'entende. "
              "Sur un bus, essayez le preset <i>Bus Glue</i> (mélange parallèle).",
              "<b>Batterie</b> : 15 IPS, INPUT +6 à +10 dB, BIAS un peu à gauche : les crêtes s'arrondissent, la caisse claire gagne du corps.",
              "<b>Lo-fi</b> : FERRIC ou MICRO, TONE à gauche, WOW et FLUTTER entre 30 et 60 %, HISS et AGE au goût. Pour un pleurage qui se joue, "
              "apprenez WOW sur la pédale d'expression.",
              "<b>Guitare</b> : dans la chaîne Reaper, après Ampire et Impulse pour le son d'un ampli enregistré sur bande ; avant eux, Tolana sature "
              "comme une pédale de couleur. Avec une 7 cordes accordée en Sol ou plus bas, gardez BUMP vers 50 % et préférez 30 ou 15 IPS : le coupe-bas "
              "des formats lents (MICRO coupe sous 110 Hz) amincit les cordes graves.",
              "<b>Latence</b> : 13 ms environ, annoncée au DAW et compensée automatiquement par Reaper. Pour jouer en direct "
              "à travers le plugin, gardez-la en tête ou contournez-le pendant l'enregistrement."], "tip")

tech = [["Format", "VST3 - Windows 64 bits, macOS universel (Apple Silicon + Intel) - NINE HANDS | DSP"],
        ["Canaux", "mono vers stéréo, stéréo vers stéréo (les deux pistes partagent le même défilement)"],
        ["Saturation", "hystérésis de Jiles-Atherton, résolution Runge-Kutta 2, suréchantillonnage jusqu'à 8x (filtres demi-bandes à phase linéaire)"],
        ["Égalisation", "pré / désaccentuation par format, pertes de lecture propres à chaque format, bosse de tête + creux, coupe-bas, biais, TONE"],
        ["Défilement", "ligne à retard interpolée (Lagrange 3) pilotée par l'écart de vitesse : pleurage, scintillement du cabestan, frottement ; "
         "scratch à la souris sur 8 s de bande (arrêt, marche arrière, redémarrage du moteur)"],
        ["Bande", "souffle modulé par le signal, décrochages aléatoires, réduction de bruit à plateau glissant"],
        ["Latence", "environ 13 ms, annoncée à l'hôte ; signal direct (MIX, arrêt) retardé d'autant"],
        ["Fréquences", "44,1 - 192 kHz, même son à toutes les fréquences"],
        ["Qualité", "suréchantillonnage 8x à 44,1 / 48 kHz, 4x à 88,2 / 96 kHz, 2x au-delà"],
        ["Stéréo", "légère diaphonie selon la machine ; sur les cassettes, AGE décale un peu la piste droite"],
        ["Presets", "12 usine (programmes VST3) + 9 utilisateur"],
        ["MIDI", "MIDI Learn sur les 14 commandes, aucun CC assigné par défaut, touches à accrochage ou momentanées, Program Change"],
        ["Fenêtre", "60 % (960 x 600) / 75 % / 100 %, jamais moins de 60 %, jusqu'à 150 % par le coin ; Glow 25 - 100 %"],
        ["Stabilité Windows", "anti-gel v2 : le thread audio n'appelle jamais l'hôte, rafraîchissement piloté par un timer avec chien de garde"]]
f += [KeepTogether([P("10. Caractéristiques techniques", "h1"), table(tech, [30 * mm, W - 30 * mm], header=False)])]

def deco(c, doc):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, A4[1] - 6 * mm, A4[0], 6 * mm, stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, A4[1] - 6.8 * mm, A4[0], 0.8 * mm, stroke=0, fill=1)
    c.setFont("Pop", 7.5); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, "Tolana (NINE HANDS | DSP) · v" + VERSION)
    c.drawRightString(A4[0] - 18 * mm, 10 * mm, str(doc.page))
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=18 * mm,
                      title="TOLANA - Notice v" + VERSION, author="NINE HANDS | DSP")
# ---- Couverture « minimale » : gabarit fixe commun a toutes les notices (mm depuis le HAUT, logo et bandeau depuis le bas) ----
COVER_NAME, COVER_SUB, COVER_LANG = "TOLANA", "Magnétophone à bande", "FRANÇAIS"
PEDAL_H, PEDAL_MAXW, PEDAL_TOP = 82 * mm, 115 * mm, 84 * mm
LANG_TOP = 18 * mm
NAME_TOP, NAME_PT = 194 * mm, 30
SUB_TOP, SUB_PT = 208 * mm, 10
LOGO_W, LOGO_BOTTOM = 38 * mm, 22 * mm
BAND_H = 3 * mm
def cover_bg(c, doc):
    c.saveState(); c.setFillColor(colors.black); c.rect(0, 0, A4[0], A4[1], stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, 0, A4[0], BAND_H, stroke=0, fill=1)
    def line(text, top, font, size, cs, col):
        w = pdfmetrics.stringWidth(text, font, size) + cs * (len(text) - 1)
        t = c.beginText((A4[0] - w) / 2, A4[1] - top - size * 0.8); t.setFont(font, size); t.setCharSpace(cs)
        t.setFillColor(col); t.textOut(text); c.drawText(t)
    line(COVER_LANG, LANG_TOP, "PopM", 8.5, 0, ACC_L)
    ci = Image.open(cover); iw, ih = ci.size
    cw = iw / 1.32; pad = int(cw * 0.16); ch = (ih - pad) / 1.2
    k = min(PEDAL_H / ch, PEDAL_MAXW / cw)
    dw, dh = iw * k, ih * k
    y0 = A4[1] - (PEDAL_TOP + (PEDAL_H - ch * k) / 2) + pad * k
    c.drawImage(cover, (A4[0] - dw) / 2, y0 - dh, dw, dh)
    line(COVER_NAME, NAME_TOP - NAME_PT * 0.02, "Title", NAME_PT, NAME_PT * 0.5, colors.white)
    line(COVER_SUB, SUB_TOP, "Pop", SUB_PT, 1.5, colors.HexColor("#BDC4B8"))
    lw, lh = Image.open(LOGO_PNG).convert("RGBA").getchannel("A").getbbox()[2:]
    lg = Image.open(LOGO_PNG).convert("RGBA"); lg = lg.crop(lg.getchannel("A").getbbox())
    lp = os.path.join(TMP, "_logo_crop.png"); lg.save(lp)
    c.drawImage(lp, (A4[0] - LOGO_W) / 2, LOGO_BOTTOM, LOGO_W, LOGO_W * lg.height / lg.width, mask="auto")
    c.restoreState()
doc.addPageTemplates([PageTemplate(id="cover", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="fc")], onPage=cover_bg),
                      PageTemplate(id="p", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")], onPage=deco)])
doc.build(f)
print(OUT)
