# GloriaMeter v0.1.0

Vumètre de **Planet Gloria** (VST3, AU, AAX et une app autonome), écrit avec JUCE. Il mesure et laisse passer le son **sans le toucher** (aucune latence).

Contrairement aux autres plugins Planet Gloria (papier écru dessiné à la main), GloriaMeter a **son propre look** : le cadran ambre rétro-éclairé du fond d'écran Planet Gloria et un bargraph plasma orange façon Neve. Police : **Space Grotesk** (SIL OFL), intégrée.

## Fenêtres

La fenêtre du plugin reste petite : le logo, trois boutons **Dials**, **Plasma** et **Phase** qui ouvrent ou ferment chacun **sa propre fenêtre**, la **vis de calibration** et « keep meters on top ».

- Chaque fenêtre se place et se **redimensionne indépendamment** (jusqu'à très grand). Dials et Phase gardent leurs proportions ; Plasma prend n'importe quelle forme. Tout est dessiné en vectoriel : net à toutes les tailles.
- Les fenêtres appartiennent au plugin, pas à sa fenêtre : **fermer la fenêtre du plugin les laisse ouvertes**.
- Leur place, leur taille et lesquelles sont ouvertes sont **enregistrées dans la session** et reviennent à l'ouverture de la fenêtre du plugin. La première fois : Dials et Plasma.
- **keep meters on top** : les fenêtres restent au-dessus des autres (activé par défaut).
- Le titre de chaque fenêtre porte le nom de la piste quand l'hôte le donne.

## Dials

Deux VU-mètres à aiguille (gauche, droite), le cadran du fond d'écran, avec des graduations et des valeurs nettement plus contrastées (encre presque noire, traits plus épais, éclairage derrière l'échelle). Balistique VU (IEC 60268-17) : l'aiguille atteint 99 % en 300 ms puis dépasse d'environ 1 %. Elle lit la moyenne redressée du signal, comme un vrai VU.

## Calibration

Une seule vis pour tous les mètres : le niveau (crête d'un sinus, en dBFS) qui donne **0 VU**, de −24 à −8 dBFS, **−18 dBFS** par défaut. Glisser verticalement sur la vis (Cmd/Ctrl : plus fin), molette, boutons − / + (1 dB), **Alt/Option + clic** ou double-clic : retour à −18.

## Plasma

Deux colonnes de segments orange, rouges en haut de l'échelle. **Sa fenêtre prend n'importe quelle forme** : on l'étire en hauteur et on la réduit en largeur (fine, sur le côté d'un écran), ou l'inverse ; les colonnes prennent toute la hauteur, avec d'autant plus de segments qu'elles sont hautes. Quand la fenêtre est étroite, les quatre boutons de mode deviennent un seul bouton qui ouvre un menu. **Peak par défaut.** Modes :

- **Peak** : crête des échantillons (dBFS), redescend de 20 dB/s.
- **RMS** : moyenne quadratique sur 300 ms (dBFS).
- **VU** : la même mesure que les aiguilles, en grand.
- **LUFS** (ITU-R BS.1770-4, stéréo) : colonne gauche **Momentary** (400 ms), colonne droite **Short-term** (3 s), et en dessous l'**Integrated** (avec les portes −70 LUFS et −10 LU) et son bouton **reset**.

Dans tous les modes : un segment garde le pic 2 s puis redescend ; le voyant **CLIP** de chaque colonne s'allume à 0 dBFS et s'efface d'un clic. Les chiffres se rafraîchissent environ 7 fois par seconde pour rester lisibles.

## Phase

- **Goniomètre** : le nuage de points (traînée façon phosphore), vertical en mono, large en stéréo, horizontal en opposition de phase. Gain automatique : le nuage garde une taille lisible à tous les niveaux.
- **Corrélation** de −1 à +1 (sur 300 ms) : vers +1 compatible mono, autour de 0 très large, en dessous de 0 (rouge) risque de trous en mono.

## Réglages enregistrés

Calibration et mode du plasma (paramètres automatisables), fenêtres ouvertes, places, tailles, « keep on top ». Pas de presets ni de bouton on : rien à régler sur le son.

## Compiler

```
cmake -B build -DJUCE_PATH=/chemin/vers/JUCE   (ou sans JUCE_PATH : JUCE est téléchargé)
cmake --build build --config Release
```

Le workflow GitHub compile Mac (universel, macOS 11+) et Windows à chaque push et fabrique les installateurs.

Test hors ligne (Linux) : `-DGLORIAMETER_TESTS=ON`, puis `ui_snapshot <dossier>` vérifie les mesures (sinus −18 dBFS = 0 VU, LUFS, balistique, corrélation, clip) et enregistre des images des fenêtres.
