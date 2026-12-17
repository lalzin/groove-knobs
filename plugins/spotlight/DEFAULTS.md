# Spotlight — valeurs par défaut et pourquoi

À retoucher à l'oreille sur tes prises. Toutes les courbes du knob sont dans
`Source/MacroMapper.h` ; les constantes de chaque étage en tête de sa classe
(`Source/stages/`). Chaque preset pondère les étages dans son JSON
(`"chain": { "leveler", "deess", "comp", "hpfHz", "res", ... }`, 1 = courbe de référence).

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
| HPF | 20 Hz à 0 %, coupe-bas AUTO (celui de la voix, étape 5) dès 15 %, 12 → 18 dB/oct au-delà de 50 % | ne rien couper quand le knob dort ; le passage à 18 dB/oct propre la voix « produite » |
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
| Niveau automatique, moyenne | puissances moyennées sur le glissement (seulement pendant le chant), gain = leur rapport | en régime établi, ±0,2 dB de l'entrée pour les 12 presets à 50 et 100 % (phrase de 32 s, seconde moitié) ; les premières secondes, le temps que leveler et mise à niveau se posent, la sortie peut être ~1 dB plus forte |
| Niveau automatique, mode rapide | dès qu'un réglage bouge (knob, preset, CHARACTER, réglage fin ; pas OUTPUT) : mesure sur 200 ms et glissement de 250 ms pendant 1 s | saut du knob de 15 à 100 % : −0,1 dB de l'entrée une seconde après, contre −3 dB sans ce mode |
| Limiteur | anticipation 1,5 ms + 8 échantillons d'interpolateur (80 à 48 kHz, en latence), plafond −1 dBTP (true peak, détection suréchantillonnée 8x), relâchement 80 ms, stéréo lié | crêtes entre échantillons comprises : sinus à fs/4 décalé de 45° (+3 dB entre les échantillons) sorti à −1,01 dBTP ; bruit jusqu'à 18 kHz : −0,89 dBTP. Au-dessus de ~20 kHz l'interpolateur court peut rater jusqu'à 1 dB (pas de voix là). Lumi transpire au-delà de 3 dB de réduction |
| LISTEN près de 0 % | le cadre joue le chemin traité seul (OneKnobEngine::wantsFullWet) | sinon le fondu son direct / traité des premiers pourcents faisait entendre la voix |
| LISTEN | pas de niveau automatique (il gonflerait ce que retire le de-esser) | |
| Latence totale | 83 échantillons à 48 kHz (85 en HQ) | saturation 3 (5) + limiteur 72 + interpolateur 8 |

## Étape 5 — moteur adaptatif

L'analyse (`Source/analysis/Analyzer`) mesure la hauteur de la voix et sa
brillance ; le coupe-bas AUTO et le suppresseur de résonances s'en servent.
Aucun de ces étages n'ajoute de latence. CPU de toute la chaîne mesuré par
SP 9 : 0,83 à 0,92 % d'un cœur M1 (stéréo, 48 kHz, knob à 100 %), contre
~0,6 % avant cette étape.

| Réglage | Valeur | Pourquoi |
|---|---|---|
| Hauteur : méthode | YIN sur la voix passée en passe-bas 1,8 kHz (4e ordre) et décimée vers ~8 kHz ; fenêtre 32 ms toutes les 16 ms ; 60 à 1000 Hz | léger (une fenêtre de 256 points à 8 kHz), sans FFT ; mesuré (SP 40) : erreur médiane < 0,2 %, pire trame < 0,7 % à 110, 220 et 330 Hz, à 44,1, 48 et 96 kHz |
| Hauteur : voisé / non voisé | creux du CMNDF sous 0,2 (premier creux), retenu s'il descend sous 0,3 ; trames sous −55 dBFS ignorées ; médiane des 3 dernières trames voisées | bruit blanc : aucune trame voisée sur 2 s (SP 41, le test tolère 2 %), silence : aucune ; la médiane élimine les sauts d'octave isolés |
| Note la plus basse | 10e centile de la hauteur voisée, sur log2 : descend vite (~1,7 octave/s), remonte lentement (~5 s par octave) | suit le bas de la tessiture sans réagir à une note isolée ; mesuré à ±1,5 % de la note tenue (SP 40) |
| Brillance (`centroidHz`) | fréquence quadratique moyenne du spectre, exacte par l'énergie de la dérivée : 2·asin (√(E[d²] / 4E[x²])), sur 300 ms | quasi gratuit ; mesurée mais pas encore utilisée par la chaîne |
| Coupe-bas AUTO | 0,65 × note la plus basse × (hpfHz du preset / 90 Hz), borné à 70–120 Hz (jusqu'au hpfHz du preset s'il est plus haut : Airy Backs 140) ; avant toute voix : hpfHz du preset | sous la fondamentale la plus grave, jamais dessus ; le preset garde sa couleur (Soul Warm plus bas, Radio plus haut) ; mesuré avec House Lead (SP 42) : 78,8 Hz pour une voix à 110 Hz, 120 Hz pour une voix à 330 Hz |
| Coupe-bas AUTO : glissement | 1 s (en plus du glissement du filtre) | jamais de saut : au plus 0,23 Hz de variation par bloc de 512 (SP 42) |
| Résonances : détection | FFT de ~21 ms (1024 points à 48 kHz, ~47 Hz par bin) toutes les ~11 ms ; enveloppe des sommets des harmoniques (max puis moyenne sur ±0,6 f0) comparée au plus haut de ses deux côtés (±25 % de la fréquence, sans le milieu) ; excès moyenné sur 250 ms | le peigne des harmoniques ne compte pas, une pente ou la fin des harmoniques non plus ; seul ce qui dépasse des deux côtés et dure est une résonance |
| Résonances : bandes | 4 cloches Q 6 entre 200 Hz et 8 kHz, à au moins 1/4 d'octave l'une de l'autre, la fondamentale exclue ; seuil 3 dB d'excès ; coupe = profondeur × (excès − 3) / 4, au plus la profondeur | |
| Résonances : profondeur | 6 dB × knob × RESO × poids `res` du preset (3 dB à 50 %) | discret à mi-course ; mesuré (SP 43) : une résonance de +10 dB (Q 10) à 2,5 kHz est trouvée à 2,51–2,52 kHz et l'harmonique la plus proche baisse de 4,6 à 5,4 dB (profondeur 6 dB), une harmonique à 720 Hz bouge de 0,02 dB ; la même voix sans résonance : aucune coupe |
| Résonances : temps | attaque 40 ms, relâchement 250 ms, glissement de fréquence 80 ms ; une bande envoyée loin s'efface avant de bouger | pas de clic, pas de cloche qui balaie le spectre |
| Résonances : place | après le de-esser, avant le FET | voir DECISIONS.md |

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
| LOW CUT | AUTO, 20 – 300 Hz | AUTO | coupe-bas fixe ; AUTO = celui de la voix (étape 5), le point LOW CUT de la courbe le suit |
| BODY / PRESENCE / AIR | ±6 dB | 0 dB | ajoutés aux gains de la courbe |
| BODY FREQ | 80 – 400 Hz | 200 Hz | fréquence du shelf bas (point violet de la courbe) |
| PRESENCE FREQ | 1 – 8 kHz | 3,2 kHz | fréquence de la cloche (point rose) |
| AIR FREQ | 6 – 18 kHz | 12 kHz | fréquence du shelf haut (point or) |
| DE-ESS | 0 – 200 % | 100 % | profondeur du de-esser |
| S FREQ | AUTO, 3 – 12 kHz | AUTO | AUTO suit le « s » ; sinon coupe à cette fréquence |
| LISTEN | marche / arrêt | arrêt | n'écoute que ce que le de-esser retire (coupé à chaque changement de preset) |
| RESO | 0 – 200 % | 100 % | profondeur du suppresseur de résonances ; ses bandes apparaissent en traits violets sur la courbe |

| DELAY | 1/8, 1/8 pointée, 1/4, 1/4 pointée | 1/4 | division de l'écho, sur le tempo de l'hôte |
| ECHO | 0 – 200 % | 100 % | dosage de l'écho (0 = plaque seule) |
| DECAY | 0,4 – 3 s | 1,2 s | durée de la plaque (RT60) |
| DUCK | 0 – 100 % | 50 % | creusement de l'ambiance pendant le chant (jusqu'à 18 dB) |

La micro-EQ dessine la vraie réponse des filtres numériques (même calcul que l'audio, cut-off pré-déformé : écart mesuré < 0,001 dB de 60 Hz à 16 kHz) ; ses quatre points (LOW CUT, BODY, PRESENCE, AIR) se déplacent à la souris : gauche / droite = fréquence, haut / bas = gain. Le « s » coupé par le de-esser y apparaît en rose.

## Scène (vumètres, projecteurs, spectre, A/B)

| Élément | Valeur | Pourquoi |
|---|---|---|
| Vumètres IN / OUT | crête en dBFS, échelle −48 → 0 dB (repères −6, −12, −24, −36), à gauche (IN) et à droite (OUT) de la scène | la voix vit entre −30 et 0 ; plus bas n'apprend rien |
| Retombée | barre : 24 dB/s ; crête maintenue 1,5 s puis 12 dB/s | lisible à 30 images/s sans clignoter |
| Plafond | trait clair à −1 dBFS (plafond du limiteur) ; crête au-dessus = rose | OUT ne doit jamais le dépasser (OUTPUT à 0 dB) |
| OUT | crête du moteur + OUTPUT (dB) | le niveau qui sort ; le fondu sec / traité des faibles positions du knob n'est pas compté |
| Crêtes | chaque bloc audio monte une crête « tenue » que l'éditeur relit et remet à zéro | aucun bloc n'échappe au vumètre entre deux images |
| Knob à 0 % / bypass | le moteur ne tourne pas : vumètres vides, projecteurs éteints | |
| Projecteurs (gauche) | LEVEL (violet), DE-ESS (rose), COMP (or), dans l'ordre de la chaîne | |
| Projecteurs (droite) | AUTO (crème, gain du niveau automatique, ±), LIMIT (rose) | |
| Allumage | √(réduction / pleine échelle) : LEVEL 6 dB, DE-ESS 8 dB, COMP 10 dB, LIMIT 6 dB, AUTO 6 dB (en valeur absolue) | la racine montre les petites réductions ; la pleine échelle = la plage habituelle de l'étage |
| Faisceau | longueur 16 → 74 px, retombée 0,3 s ; valeur en dB sous le nom | |
| Spectre (micro-EQ) | sortie mono après le limiteur, FFT 2048 points (Hann) à 30 images/s, colonnes au maximum par tranche log 20 Hz – 20 kHz, inclinaison +3 dB/oct autour de 1 kHz, adouci sur ±3 colonnes, montée rapide / descente lente ; échelle −90 → −6 dB | la sortie montre ce que l'EQ fait vraiment à la voix ; l'inclinaison rend une voix « à plat » à l'œil |
| File audio → écran | `SpectrumFifo` (AbstractFifo, 16 384 échantillons préalloués) ; pleine = les échantillons en trop sont perdus | rien n'attend ni n'alloue sur le fil audio (SP 7, SP 51) ; FFT calculée seulement panneau ouvert |
| Clavier sur la micro-EQ | Tab / Maj-Tab ou 1-4 : point (LOW CUT, BODY, PRESENCE, AIR) ; ← → fréquence 1/6 d'octave (1/48 avec Maj) ; ↑ ↓ gain 0,5 dB (0,1) ; Entrée / Effacement : valeur d'origine | Tab après le dernier point passe au contrôle suivant |
| A / B | sous OUTPUT : A, B, COPY (le slot courant dans l'autre) ; B au premier clic = copie de A | |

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
