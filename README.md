# Tolana — NINE HANDS | DSP

**Tolana** est un VST3 de bande magnétique pour Windows et macOS : la couleur d'un magnétophone de studio à bobines (30, 15, 7½ et 3¾ IPS), d'une cassette (chrome ou ferrique) ou d'une microcassette, du vernis de mastering le plus discret jusqu'au son lo-fi usé. Saturation par hystérésis magnétique, bosse de tête, pertes de lecture, pleurage et scintillement, souffle, décrochages et réduction de bruit, sur une façade de magnétophone aux bobines animées.

<p align="center">
  <a href="https://github.com/Nine-Hands-Dsp/audiotape/releases/latest/download/Tolana-VST3-Windows.zip"><img alt="Télécharger pour Windows" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-Windows-0078D6?style=for-the-badge"></a>
  <a href="https://github.com/Nine-Hands-Dsp/audiotape/releases/latest/download/Tolana-VST3-macOS.zip"><img alt="Télécharger pour macOS" src="https://img.shields.io/badge/%E2%AC%87%20T%C3%A9l%C3%A9charger-macOS-111111?style=for-the-badge&logo=apple&logoColor=white"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/audiotape/releases/latest/download/Tolana-Notice.pdf"><img alt="Télécharger la notice (PDF)" src="https://img.shields.io/badge/%F0%9F%93%96%20Notice-PDF-919496?style=for-the-badge"></a>
  <br>
  <a href="https://github.com/Nine-Hands-Dsp/audiotape/releases/latest"><img alt="Dernière version" src="https://img.shields.io/github/v/release/Nine-Hands-Dsp/audiotape?label=derni%C3%A8re%20version&color=ffb347"></a>
</p>

## Installation

Les boutons ci-dessus téléchargent toujours la dernière version.

- **Windows** : décompresser et copier `Tolana.vst3` dans `C:\Program Files\Common Files\VST3`.
- **macOS** : copier `Tolana.vst3` dans `~/Library/Audio/Plug-Ins/VST3`, puis lancer une fois `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Tolana.vst3` dans le Terminal.
- Dans Reaper : *Options > Preferences > Plug-ins > VST > Re-scan*. Le plugin apparaît sous **Tolana (NINE HANDS | DSP)**.

## Commandes

| Commande | Rôle |
|---|---|
| **FORMAT** | Sélecteur cranté (avec résistance). Machine et support : 30 IPS, 15 IPS, 7½ IPS, 3¾ IPS (magnétophones à bobines), CHROME, FERRIC (cassettes), MICRO (microcassette). Chaque format a sa pré-accentuation, ses pertes d'aigus, sa bosse de tête, son souffle et sa stabilité de défilement. |
| **INPUT** | Niveau d'enregistrement sur la bande (−18 à +18 dB) : plus haut = plus de saturation et de compression. |
| **BIAS** | Polarisation : à gauche, sous-polarisé (plus brillant, plus de distorsion) ; à droite, sur-polarisé (plus doux, plus propre). |
| **BUMP** | Bosse de tête dans le grave (et son creux une octave au-dessus), de nulle à doublée ; midi = la machine choisie. |
| **TONE** | Plateau aigu de lecture, ±7 dB. |
| **WOW** | Pleurage : variations lentes de vitesse (excentricité des bobines, dérive du moteur). |
| **FLUTTER** | Scintillement : variations rapides (cabestan, frottement de la bande). |
| **HISS** | Souffle de bande, coupé à zéro, niveau réel de la machine à midi, +12 dB à fond. |
| **AGE** | Usure : décrochages, perte d'aigus, niveau instable, souffle et scintillement en plus. |
| **MIX** | Mélange avec le signal direct (compensé en latence : pas de filtrage en peigne). |
| **OUTPUT** | Niveau de sortie. |
| **PLAY** | Lecture : relâchée, le plugin est contourné (les bobines s'arrêtent). |
| **NR** | Réduction de bruit façon cassette (compresseur / expanseur d'aigus) : moins de souffle, léger « pompage » sur bande usée. |
| **LINK** | La sortie compense automatiquement le niveau d'INPUT. |
| **Bobines** | Tournent dans le même sens pendant la lecture. Attrapées à la souris, elles se scratchent comme un vinyle : main immobile = bande arrêtée, sens inverse = lecture à l'envers ; au lâcher, le moteur ramène la bande à sa vitesse. |

Clic droit sur la façade : presets usine et utilisateur, MIDI, taille de la fenêtre (60 / 75 / 100 %, jusqu'à 150 % au coin), intensité du halo des lampes (Glow). Clic droit sur une commande : son MIDI Learn. Aucun CC n'est assigné par défaut ; les Program Change chargent les presets usine.

## Moteur

Hystérésis magnétique de Jiles-Atherton (résolution Runge-Kutta, suréchantillonnage 2x à phase linéaire), égalisations d'enregistrement et de lecture, pertes d'entrefer et d'espacement, bosse de tête, pleurage et scintillement par ligne à retard interpolée (Lagrange 3), décrochages, souffle modulé par le signal, VU-mètres à 0 VU = −18 dBFS. Latence fixe de 12 ms + 31 échantillons, annoncée à l'hôte.

## Construction

```
cmake -B build && cmake --build build --config Release
```

JUCE 8.0.15 est téléchargé automatiquement. Le visuel est généré par `tools/make_art.py` (pièces photo dans `assets/gpt`), les captures de contrôle par `tools/render`.
