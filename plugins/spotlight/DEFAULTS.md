# Spotlight — valeurs par défaut et pourquoi

À retoucher à l'oreille sur tes prises. Toutes les courbes du knob sont dans
`Source/MacroMapper.h` ; les constantes de chaque étage en tête de sa classe
(`Source/stages/`). Chaque preset pondère les étages dans son JSON
(`"chain": { "leveler", "deess", "comp", "hpfHz" }`, 1 = courbe de référence).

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
TONE, DOUBLE, SPACE, CHARACTER et HQ n'agissent qu'à partir des étapes 2 et 4.
