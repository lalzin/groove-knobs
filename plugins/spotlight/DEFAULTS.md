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

## Paramètres
SPOTLIGHT (le knob), TONE 50 %, SIBILANCE 50 %, DOUBLE 25 %, SPACE 20 %,
CHARACTER Tube, OUTPUT 0 dB, HQ (suréchantillonnage 4x, sinon 2x) : arrêt.
TONE, DOUBLE, SPACE, CHARACTER et HQ n'agissent qu'à partir des étapes 2 et 4.
