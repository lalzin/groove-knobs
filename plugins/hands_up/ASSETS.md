# HANDS UP — provenance des sons et des images

Aucun son de HANDS UP ne vient d'une banque tierce ni d'un enregistrement :
les 30 sons des pads et les 4 impacts sont **synthétisés par le plug-in**
(`Source/SoundBank.cpp`, `Source/SnareSynth.h`), une fois par fréquence
d'échantillonnage, à l'ouverture. Ils sont déterministes (graines fixes) et
normalisés à la même crête (0,89).

Le pad 4 (SAMPLE) joue le fichier que l'utilisateur y glisse : ce son-là est
à lui, il est gardé dans le projet (PCM 16 bits, 4 s au plus).

## Les 30 sons

| # | Nom | Famille | Synthèse |
|---|-----|---------|----------|
| 0 | Classic Snare | snare | deux partiels (185 et 330 Hz) qui plongent, bruit passe-haut 1,2 kHz puis passe-bas 8 kHz, clic, saturation douce |
| 1 | Tight Snare | snare | même modèle, corps court, bruit sec |
| 2 | Fat Snare | snare | corps grave et long, bruit large |
| 3 | Disco Snare | snare | corps moyen, bruit brillant, queue moyenne |
| 4 | Snappy Snare | snare | bruit très présent, clic fort |
| 5 | Rim Snare | snare | partiels aigus, très court (rimshot) |
| 6 | Lo-Fi Snare | snare | caisse claire sombre réduite à 5 bits et sous-échantillonnée (bitcrush) |
| 7 | Noise Snare | snare | surtout du bruit, très peu de corps |
| 8 | Big Clap | clap | 4 rafales de bruit en bande (900 Hz – 2,6 kHz), queue de pièce |
| 9 | Tight Clap | clap | 3 rafales serrées, sans queue |
| 10 | Room Clap | clap | 4 rafales, longue queue |
| 11 | Finger Snap | clap | deux résonances aiguës + bruit très court |
| 12 | Group Clap | clap | 7 rafales décalées au hasard (plusieurs mains) |
| 13 | Low Clap | clap | rafales en bande grave (500 Hz – 1,6 kHz) |
| 14 | Hey | voix | synthèse par formants : dent de scie + souffle à travers 3 passe-bandes, voyelle « é » précédée d'un « h » |
| 15 | Ho | voix | formants « o » |
| 16 | Yeah | voix | glissement de formants « i » → « é » → « a » |
| 17 | Woo | voix | formants « ou », hauteur qui monte |
| 18 | Hey Crowd | voix | 8 voix « hey » désaccordées et décalées |
| 19 | Uh | voix | formants « eu », court |
| 20 | Disco Tom Hi | tom | sinus 230 → 170 Hz, corps court |
| 21 | Disco Tom Mid | tom | sinus 160 → 115 Hz |
| 22 | Disco Tom Lo | tom | sinus 110 → 78 Hz |
| 23 | Syn Tom Down | tom | balayage synthé 330 → 75 Hz (« pew » disco) |
| 24 | Syn Tom Up | tom | balayage 110 → 280 Hz |
| 25 | White Burst | bruit | bruit blanc filtré 300 Hz – 14 kHz, court |
| 26 | Pink Burst | bruit | bruit plus sombre (150 Hz – 3 kHz) |
| 27 | Noise Sweep | bruit | bruit dont le filtre s'ouvre de 600 Hz à 9 kHz |
| 28 | Hat Burst | bruit | bruit aigu très court (charleston) |
| 29 | Shaker | bruit | deux grains de bruit aigu (va-et-vient) |
| 30 | User Sample | — | le fichier glissé sur le pad (CHOP : sa tranche la plus percussive, une croche au tempo de l'hôte) |

## Les impacts du drop

| Impact | Synthèse |
|--------|----------|
| Crash | 48 partiels en modulation de fréquence + bruit passe-haut, 2,6 s |
| Sub Kick | sinus 42 Hz avec une chute depuis 120 Hz, 1,4 s |
| Reverse | un souffle d'une seconde qui enfle et finit pile sur le drop |
| Hands Up | « hands up » crié par 6 voix de synthèse (formants) |

Pas de vraie voix enregistrée pour l'instant : les voix sont synthétiques.
Si Alan enregistre de vrais « hey », « yeah », « hands up », ils pourront
remplacer les voix 14 à 19 et l'impact vocal (fichiers WAV en BinaryData,
une ligne de plus dans ce tableau).

## La mascotte Hype

Les 16 poses viennent d'une planche 4 × 4 sur fond vert fournie par Alan le
04/12/2026 (`Assets/source/hype_poses.png`). `scripts/make_hype_frames.sh`
les découpe avec `tools/sprites.py` : détourage du vert, suppression du
débordement vert, recentrage sur les pieds, même échelle pour toutes →
`Assets/hype_0.png` à `hype_15.png` (385 × 400). Ordre des poses : celui de la
fiche `Assets/concept/hype_concept.png`. Si ces fichiers manquent, le plug-in
dessine un mégaphone de remplacement (`HypeMascot::drawMegaphone`).

La police d'affichage (Lilita One, SIL OFL 1.1) est celle de la suite.
