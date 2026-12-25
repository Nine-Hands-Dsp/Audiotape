# Tolana - historique des modifications

## 1.3.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.3.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.2.0 (25 déc. 2026)
- Presets dans un dossier : Load User Preset, Save User Preset et Preset Folder (clic sur la barre de presets ou clic droit) enregistrent et chargent autant de presets que voulu dans le dossier choisi, sous-dossiers compris. Un dossier par pédale, ou un seul pour toutes les pédales.
- Les anciens presets User 1 à 9 sont repris automatiquement dans ce dossier.
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage, et parcourent les presets d'usine puis ceux du dossier.
- Le menu des presets s'ouvre centré sur la barre.
- L'écran des presets n'est plus jamais vide : le nom du preset reste affiché, suivi de « * » dès qu'un réglage a changé.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Potards toujours nets en rotation (plus de flou).
- Menus communs avec une majuscule à chaque mot.

## 1.1.1 (25 déc. 2026)
- Format et presets : les vitesses « 7½ IPS » et « 3¾ IPS » s'affichent correctement dans le DAW et dans la barre de presets (avant : « 7Â½ IPS »). Les projets déjà enregistrés affichent aussi le bon nom.
- Flèches de presets : depuis « Demo Tape 7½ IPS » et « Home Deck 3¾ IPS », elles passent bien au preset suivant ou précédent.

## 1.1.0 (25 déc. 2026)
- Aigus forts nettement plus propres : les notes parasites (repliement) disparaissent.
- Même son à toutes les fréquences d'échantillonnage (souffle et aigus).
- Aigus plus ouverts sur 7½ IPS, 3¾ IPS, Chrome et Ferric, et légèrement sur 30 et 15 IPS.
- Réducteur de bruit (NR) transparent : il baisse le souffle sans changer l'équilibre du son.
- Plus de clics au changement de format, de TONE, de BIAS ou de NR.
- Légère diaphonie entre gauche et droite selon la machine ; sur les cassettes, AGE décale un peu la piste droite.
- Contournement par le DAW sans décalage temporel ; la mémoire de bande se vide à l'arrêt du transport quand le DAW le demande.
- Les aiguilles des VU retombent quand l'audio s'arrête.
- Noms des réglages et des menus avec une majuscule à chaque mot.
- Un preset porte un nouveau nom : « Dusty Pocket Tape ».
- Le moteur demande un peu plus de processeur.

## 1.0.3 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.0.2 (30 nov. 2026)
- Clic droit dans les champs de texte : meme menu que les autres clics droits du plugin, meme taille de fenetre et de police (avant : menu JUCE agrandi par le zoom de l'interface ou sans le design du plugin).
- Taille de la fenetre : a chaque ouverture d'un projet, d'une chaine ou d'un preset, la fenetre s'ouvre a la taille par defaut choisie (clic droit > Plugin size > Default size). Une taille choisie pour une seule fenetre reste valable jusqu'a la fermeture de REAPER.

