# Spotlight — valeurs par défaut et pourquoi

À retoucher à l'oreille sur tes prises. Toutes les courbes du knob sont dans
`Source/MacroMapper.h` ; les constantes de chaque étage en tête de sa classe
(`Source/stages/`). Chaque preset pondère les étages dans son JSON
(`"chain": { "leveler", "deess", "comp", "hpfHz", ..., "double", "plate", "echo" }`, 1 = courbe de référence).

## Principe : tout est relatif à la voix
Avant la chaîne, la voix est amenée à **−20 dBFS RMS** (`InputStage::nominalDb`)
par un gain lent (glissement ~1,5 s, gelé dans les silences sous −55 dBFS) ;
le gain inverse est rendu en fin de chaîne. Tous les seuils sont donc
relatifs à la voix : un murmure à −40 dBFS et un cri à −8 dBFS reçoivent le
même traitement pour la même position du knob (test SP 4 : écart 0,5 dB).

## Étape 1 — dynamique

| Réglage | Valeur | Pourquoi |
|---|---|---|
| HPF | 20 Hz à 0 %, fréquence du preset (80–120 Hz) dès 15 %, 12 → 18 dB/oct au-delà de 50 % | ne rien couper quand le knob dort ; le passage à 18 dB/oct propre la voix « produite » |
| Leveler : réduction au niveau nominal | 6 dB × knob (3 dB à 50 %) | la plage « 2 à 6 dB » d'un opto ; au-delà ça s'entend |
| Leveler : début de l'action | 9 dB sous le niveau nominal, genou 6 dB | les phrases faibles ne sont pas remontées, seules les fortes sont tenues |
| Leveler : attaque | 6 ms (voix percussive) à 14 ms (voix plate), selon le crest factor | laisse passer l'attaque des mots |
| Leveler : release | 80 ms après un pic, jusqu'à 1,2 s après une longue réduction | comportement optique : pas de pompage sur une phrase tenue |
| De-esser : réduction maximale | 8 dB × knob^0,8 × (2 × SIBILANCE) | 4,6 dB à 50 % avec SIBILANCE au milieu ; 0 si SIBILANCE = 0 |
| De-esser : seuil | rapport aigus / voix de +4 dB (SIBILANCE 0) à −8 dB (SIBILANCE 100 %) | sur une voyelle ce rapport est vers −12 dB, sur un « s » vers 0 dB ou plus |
| De-esser : détection | 8 bandes de 4 à 10 kHz, Q 3 ; référence voix sous 3 kHz | suit le « s » de chaque chanteur (test SP 5) |
| De-esser : réduction | cloche Q 1,8 centrée sur le « s », attaque 1 ms, release 45 ms | split-band : la voix sous 1,5 kHz bouge de moins de 0,25 dB (test SP 6) |
| FET : seuil | −10 dBFS (0 %) à −16 dBFS (100 %), après mise à niveau | ne prend que les pics (la voix est à −20 RMS, ses pics vers −8) |
| FET : ratio | 4:1, puis vers 8:1 au-delà de 50 % | « en avant » au maximum |
| FET : attaque / release | 0,3 ms ; 60 ms, jusqu'à 150 ms quand la réduction est profonde | rattrape les plosives sans pomper sur les gros coups |
| FET : mix parallèle | 0,7 × knob^0,8 (0,4 à 50 %) | garde la vie des attaques |

## Étape 2 — EQ tonal et saturation

| Réglage | Valeur | Pourquoi |
|---|---|---|
| Corps (shelf bas, Q 0,7) | 200 Hz par défaut (preset), 0 → +1 → +2 dB | de la chaleur sans boue ; la fréquence suivra la voix à l'étape 5 |
| Présence (cloche Q 0,7) | 3,2 kHz par défaut, 0 → +2 → +4 dB | l'intelligibilité, ce qui met la voix « devant » |
| Air (shelf haut, Q 0,7) | 12 kHz par défaut, 0 → +2 → +5 dB (courbe a^1,2) | l'éclat qui arrive surtout en haut de course |
| TONE | sombre ↔ brillant : corps ∓2,5 dB, présence ±1,5 dB, air ±4 dB | une seule commande de couleur, en bascule |
| Saturation : dosage | mélangée progressivement de 0 à 30 % du knob | pas de saut de couleur au démarrage |
| Saturation : drive | 1 → 4 (courbe a^1,5) | distorsion harmonique au niveau nominal, sinus 250 Hz : Tube 1,1 % puis 2,8 %, Tape 1,0 % puis 3,4 %, Console 0,3 % puis 1,2 % (à 50 % puis 100 %) |
| Tube | tanh asymétrique, biais 0,06, DC retiré | harmonique 2 discrète ; un biais de 0,22 donnait 3 % dès 50 %, trop chargé |
| Tape | courbe ronde symétrique + creux de −2 dB max à 10 kHz avec le drive | le léger arrondi de l'aigu d'une bande |
| Console | soft-clip cubique | harmoniques impaires discrètes, le plus propre des trois |
| Suréchantillonnage | 2x (3 échantillons de latence à toutes les fréquences), HQ = 4x (5 échantillons) | IIR polyphase : latence minimale ; repliement sur le pire cas (sinus 9 kHz à −6 dBFS écrasé) : −54 dB en 2x, −80 dB en 4x, contre −32 dB sans |

## Étape 3 — niveau automatique et limiteur

| Réglage | Valeur | Pourquoi |
|---|---|---|
| Niveau automatique | sortie ramenée au niveau de l'entrée, pondération proche de l'oreille (passe-haut 60 Hz + shelf +4 dB dès 1,5 kHz), RMS 400 ms, glissement 2 s, ±12 dB, figé dans les silences | comparer presets et positions du knob à volume égal ; mesuré sur une phrase chantée : écart de +0,4 à +1,3 dB pour les 12 presets à 50 et 100 % |
| Limiteur | anticipation 1,5 ms (72 échantillons à 48 kHz, en latence), plafond −1 dBFS en crête d'échantillon, relâchement 80 ms, stéréo lié | jamais au-dessus du plafond (bruit et salves à +15 dBFS, blocs de toutes tailles) ; Lumi transpire au-delà de 3 dB de réduction |
| LISTEN | pas de niveau automatique (il gonflerait ce que retire le de-esser) | |
| Latence totale | 75 échantillons à 48 kHz (77 en HQ) | saturation 3 (5) + limiteur 72 |

## Étape 4 — doubleur et ambiance

| Réglage | Valeur | Pourquoi |
|---|---|---|
| Place dans la chaîne | après la saturation, au niveau nominal (avant le retour au niveau d'entrée), avant le niveau automatique et le limiteur ; sautés en LISTEN | le ducking a des seuils fixes parce que la voix y est toujours à −20 dBFS RMS ; aucune latence ajoutée (75 / 77 échantillons inchangés) |
| Doubleur : copies | deux, une accordée vers le haut, une vers le bas, de 5 cents (DOUBLE 0) à 12 cents (DOUBLE 100 %) ; 6,75 cents au défaut | décaler par lecture à deux têtes tournantes (fenêtre 12 ms, fondu sin²) : un vrai écart de hauteur constant, pas un vibrato ; mesuré sur un sinus : énergie autour de ±5 à 7 cents (réglage 5) et de +9 à +13 / −13 à −16 cents (réglage 12), la dérive ajoutant 1 à 2 cents de flottement |
| Doubleur : retard | 8 à 25 ms : base qui dérive au hasard entre 8 et 13 ms (nouvelle cible toutes les 0,6 à 1,4 s, double lissage 0,7 s), plus la fenêtre de 12 ms | un chanteur qui double n'est jamais calé ni régulier ; une dérive aléatoire lisse évite le balancement périodique d'un chorus |
| Doubleur : niveau | chaque copie 0,5 (−6 dB) × DOUBLE^0,75 × poids du preset × montée du knob ; au défaut (DOUBLE 25 %) : −20 dB à 50 %, −15 dB à 100 % | présent mais derrière la voix ; ^0,75 pour que le premier quart du potard compte déjà |
| Doubleur : compatibilité mono | gauche = haut − 0,75 × bas, droite = bas − 0,75 × haut ; copies coupées sous 140 Hz | chaque côté porte surtout une copie (l'image d'un double), mais leur somme mono n'est que 0,25 × (haut + bas) : mesurée **17,2 dB sous** leur niveau stéréo (sans ce croisement, une copie par côté, l'écart ne serait que d'environ 3 dB, par le calcul). Dans le plugin, DOUBLE 100 % ne creuse pas la somme mono (ondulation par tiers d'octave ±0,03 dB) ; sortie mono : copies repliées de la même façon (test SP 30) |
| Plaque | réseau de 8 lignes (23 à 50 ms, mélange Hadamard, amortissement 6,5 kHz, deux lignes modulées de ±0,25 ms à 0,7 Hz), pré-délai 10 ms, entrée filtrée 200 Hz – 7 kHz et quatre diffuseurs passe-tout | une petite plaque dense et claire ; notre propre code (aucune bibliothèque GPL) ; plaque 1 = retour aussi fort que la voix (mesuré : +0,9 dB à 0,4 s, 0 dB à 1,2 s, −0,3 dB à 3 s de DECAY) |
| Écho | DELAY × tempo de l'hôte (120 BPM sans tempo), 50 ms à 1,5 s ; réinjection 0,3 à travers 300 Hz – 4 kHz ; 30 % de l'écho nourrit la plaque | mesuré : 1/8 à 120 BPM = 250,0 ms, 1/4 à 100 BPM = 600,0 ms (test SP 31) ; chaque répétition plus sombre et plus fine, comme une bande ; un changement de tempo glisse en 0,25 s |
| Niveaux de l'ambiance | plaque 0,6 (−4,4 dB) et écho 0,35 (−9 dB) à SPACE 100 % et SPOTLIGHT 100 %, × SPACE^0,75 × poids du preset × montée du knob ; au défaut (SPACE 20 %) à 50 % : plaque −20 dB, écho −24 dB | un peu d'air qui monte avec le knob ; SPACE pour en mettre franchement |
| Montée avec le knob | rien à 0 %, ~40 % de la dose à 15 %, ~60 % à 50 %, tout à 100 % (`mapping::spaceRise`) | le knob « produit » aussi l'espace, sans rien ajouter quand il dort |
| Ducking | suiveur rapide sur la voix (2 ms / 20 ms) ; de −45 dBFS (rien) à −30 dBFS (tout) au niveau nominal ; jusqu'à 18 dB (DUCK 100 %), 9 dB au défaut ; descente 30 ms, remontée 300 ms | mesuré à DUCK 50 % : retour −9,0 dB pendant le chant, −3,1 dB entre 0,2 et 0,7 s après, −0,5 dB en fin de silence (test SP 32) : l'effet laisse la place aux mots et s'ouvre dans les trous |
| Niveau automatique | mesure la puissance moyenne des deux canaux (milieu² + côté²), entrée et sortie, avant l'ajout de l'ambiance | les copies du doubleur, presque absentes de la somme mono, comptent dans le volume stéréo : le niveau reste juste en stéréo (SP 19 : +0,5 à +1,4 dB pour les 12 presets), la somme mono baisse d'autant (−0,7 dB à DOUBLE 100 %). L'ambiance, elle, est ajoutée après la mesure : sinon le niveau automatique baisserait la voix à mesure que la réverbe remplit les silences ; elle suit ensuite le gain de la voix (leur rapport ne bouge pas) |
| Traîne déclarée à l'hôte | 10,1 s | la plus longue des deux : plaque 3 s, ou l'écho à 1,5 s jusqu'à −60 dB (1,5 × (1 + 60 / 10,5)) |
| Coût | 0,8 % d'un cœur (stéréo, 48 kHz, SPOTLIGHT 100 %, test SP 9), contre ~0,6 % avant | |

## Panneau « ⋯ » (réglages fins)

Chaque réglage agit par-dessus la courbe du grand knob ; sa valeur par défaut laisse la courbe telle quelle (double-clic pour y revenir). Les décalages d'EQ et le LOW CUT s'installent avec le knob sur les premiers 15 %, comme le reste.

| Réglage | Plage | Défaut | Effet |
|---|---|---|---|
| LEVEL | 0 – 200 % | 100 % | profondeur du leveler |
| COMP | 0 – 200 % | 100 % | dosage du compresseur parallèle (plafonné à 100 % de mix) |
| DRIVE | 0 – 200 % | 100 % | poussée de la saturation ; 0 = pas de saturation |
| HQ | marche / arrêt | arrêt | suréchantillonnage 4x (5 échantillons de latence au lieu de 3) |
| LOW CUT | AUTO, 20 – 300 Hz | AUTO | coupe-bas fixe ; AUTO = celui du preset (puis celui de la voix, étape 5) |
| BODY / PRESENCE / AIR | ±6 dB | 0 dB | ajoutés aux gains de la courbe |
| BODY FREQ | 80 – 400 Hz | 200 Hz | fréquence du shelf bas (point violet de la courbe) |
| PRESENCE FREQ | 1 – 8 kHz | 3,2 kHz | fréquence de la cloche (point rose) |
| AIR FREQ | 6 – 18 kHz | 12 kHz | fréquence du shelf haut (point or) |
| DE-ESS | 0 – 200 % | 100 % | profondeur du de-esser |
| S FREQ | AUTO, 3 – 12 kHz | AUTO | AUTO suit le « s » ; sinon coupe à cette fréquence |
| LISTEN | marche / arrêt | arrêt | n'écoute que ce que le de-esser retire (coupé à chaque changement de preset) |
| DELAY | 1/8, 1/8 pointée, 1/4, 1/4 pointée | 1/4 | division de l'écho, sur le tempo de l'hôte |
| ECHO | 0 – 200 % | 100 % | dosage de l'écho (0 = plaque seule) |
| DECAY | 0,4 – 3 s | 1,2 s | durée de la plaque (RT60) |
| DUCK | 0 – 100 % | 50 % | creusement de l'ambiance pendant le chant (jusqu'à 18 dB) |

La micro-EQ dessine la vraie réponse des filtres numériques (même calcul que l'audio, cut-off pré-déformé : écart mesuré < 0,001 dB de 60 Hz à 16 kHz) ; ses quatre points (LOW CUT, BODY, PRESENCE, AIR) se déplacent à la souris : gauche / droite = fréquence, haut / bas = gain. Le « s » coupé par le de-esser y apparaît en rose.

## Presets

Un preset règle TONE, SIBILANCE, CHARACTER et tous les réglages fins (ce qu'il ne précise pas revient au défaut) ; SPOTLIGHT et OUTPUT restent ceux du joueur. Un état de session rechargé garde ses propres réglages.

Doubleur et ambiance (poids `"double"`, `"plate"`, `"echo"` de la chaîne, 1 = courbe de référence) : Airy Backs double le plus (1,8, DOUBLE 50 %, SPACE 30 %, plaque 1,8 s, peu de ducking) ; Disco Silk la plaque la plus large (1,5, 1,6 s) ; French Filtered l'écho le plus présent (1,4, en 1/8) ; Chop Punchy écho en 1/8 et plaque courte ; Pop Shine écho en 1/8 pointée ; Rap Front double un peu plus, plaque courte et ducking 70 % ; Natural, Radio et Podcast Clear presque sec (Podcast : DOUBLE 0, SPACE 10 %, pas d'écho) ; Telephone sans double, petit écho en 1/8.

| Preset | Pour | Caractère | Points forts |
|---|---|---|---|
| House Lead | lead house | Tube | présence 3,5 kHz, compression nette |
| Pop Shine | pop moderne | Console | air à 13 kHz, de-esser plus ferme |
| Disco Silk | disco, voix soyeuses | Tape | corps 180 Hz, air 14 kHz +1 dB |
| Soul Warm | soul, voix chaudes | Tube | corps 220 Hz appuyé, plus sombre, drive 120 % |
| French Filtered | french touch | Tape | présence 2,5 kHz, air −2 dB, drive 130 % |
| Chop Punchy | voix découpées | Console | compression 130 %, leveler 70 % |
| Rap Front | rap, voix parlées devant | Console | compression forte, présence 3 kHz, corps 160 Hz |
| Airy Backs | chœurs | Tape | coupe-bas 140 Hz, corps −2 dB, air 15 kHz |
| Natural | correction discrète | Tape | tout en retrait |
| Podcast Clear | voix parlée | Console | leveler fort, saturation à 50 % |
| Radio | voix radio | Console | présence 2,2 kHz, compression et drive appuyés |
| Telephone | effet téléphone | Console | coupe-bas 300 Hz, corps et air −6 dB, drive 160 % |

## Paramètres
SPOTLIGHT (le knob), TONE 50 %, SIBILANCE 50 %, DOUBLE 25 %, SPACE 20 %,
CHARACTER Tube, OUTPUT 0 dB, HQ (suréchantillonnage 4x, sinon 2x) : arrêt.
Depuis l'étape 4, tous agissent ; DOUBLE et SPACE dosent le doubleur et l'ambiance (réglages fins dans la rangée SPACE du panneau « ⋯ »).
