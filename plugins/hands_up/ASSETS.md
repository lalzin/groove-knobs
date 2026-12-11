# HANDS UP — provenance des sons et des images

## Les sons des pads et du drop

Depuis le 11/12/2026, les 26 sons des pads sont **les échantillons de LALZIN**
(Alan), fournis dans `groove-knobs/sample/handups/` (WAV stéréo 24 bits,
48 kHz). Ils sont intégrés au plug-in en FLAC mono 24 bits
(`Assets/sounds/`, conversion `afconvert -f flac -d flac -c 1 --mix`), puis
décodés une fois, rééchantillonnés à la fréquence de l'hôte et normalisés à
la même crête (0,89) (`Source/SoundBank.cpp`). **Aucune voix** (choix d'Alan) :
les anciennes voix synthétisées (Hey, Ho, Yeah…) et l'impact « Hands Up » ont
été retirés.

Les impacts du drop viennent des mêmes fichiers : CRASH = Crash, KICK BLOW =
Kick Blow, REVERSE = le Crash à l'envers (il finit sur le drop).

Le pad 4 (SAMPLE) joue le fichier que l'utilisateur y glisse : ce son-là est
à lui, il est gardé dans le projet (PCM 16 bits, 4 s au plus).

| # | Nom | Famille | Fichier |
|---|-----|---------|---------|
| 0 | Classic Snare | snare | `classic_snare.flac` |
| 1 | Tight Snare | snare | `tight_snare.flac` |
| 2 | Huge Snare | snare | `huge_snare.flac` |
| 3 | Disco Snare | snare | `disco_snare.flac` |
| 4 | Snappy Snare | snare | `snapy_snare.flac` |
| 5 | Rim Snare | snare | `rim_snare.flac` |
| 6 | Lo-Fi Snare | snare | `lofi_snare.flac` |
| 7 | Noise Snare | snare | `noise_snare.flac` |
| 8 | Classic Clap | clap | `classic_clap.flac` |
| 9 | Tight Clap | clap | `tight_clap.flac` |
| 10 | Reverb Clap | clap | `reverb_clap.flac` |
| 11 | Finger Clap | clap | `finger_clap.flac` |
| 12 | Group Clap | clap | `group_clap.flac` |
| 13 | Low Clap | clap | `low_clap.flac` |
| 14 | Snap Clap | clap | `snap_clap.flac` |
| 15 | 909 Tom | tom | `909_tom.flac` |
| 16 | High Tom | tom | `hightlitle_tom.flac` |
| 17 | Real Tom | tom | `real_tom.flac` |
| 18 | Big Tom | tom | `big_tom.flac` |
| 19 | Real Big Tom | tom | `real_big_tom.flac` |
| 20 | Low Tom | tom | `low_tom.flac` |
| 21 | Lo-Fi Tom | tom | `lofi_tom.flac` |
| 22 | Tom Break | tom | `tom_break.flac` |
| 23 | Clap Tom | tom | `clap_tom.flac` |
| 24 | Crash | coup | `classic_crash.flac` |
| 25 | Kick Blow | coup | `kick_blow.flac` |

## La mascotte Hype

Les 16 poses viennent d'une planche 4 × 4 sur fond vert fournie par Alan le
04/12/2026 (`Assets/source/hype_poses.png`). `scripts/make_hype_frames.sh`
les découpe avec `tools/sprites.py` : détourage du vert, suppression du
débordement vert, recentrage sur les pieds, même échelle pour toutes →
`Assets/hype_0.png` à `hype_15.png` (385 × 400). Ordre des poses : celui de la
fiche `Assets/concept/hype_concept.png`. Si ces fichiers manquent, le plug-in
dessine un mégaphone de remplacement (`HypeMascot::drawMegaphone`).

La police d'affichage (Lilita One, SIL OFL 1.1) est celle de la suite.
