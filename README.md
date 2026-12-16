# Groove Knobs — French Filter, Boogie Trio, Backwash, Pew Pew, Sing It Back, Kick Lock, Slapper, Crackle, Head Spin, Ballroom, Daft Chunk

La suite **Groove Knobs** (LALZIN) : des plugins à un seul knob pour la funky house et la disco. **French Filter** (le filtre French Touch), **Boogie Trio** (chorus triple de string machine), **Backwash** (reverb inversée calée sur le tempo), **Pew Pew** (le pew disco, instrument) et **Sing It Back** (une foule qui chante avec ta voix).
VST3 / AU / Standalone, macOS (universel) et Windows.

> État : DSP, presets, calibration, interface et mascotte faits (étapes 1–5). Reste la finalisation après validation des captures.

## Build

Prérequis : CMake ≥ 3.22, Ninja ou Xcode (macOS), Visual Studio 2022 (Windows). JUCE et Catch2 sont récupérés automatiquement (tags figés).

```bash
scripts/build_mac.sh            # universel arm64 + x86_64, tests compris → build-release/
scripts/build_mac.sh --native   # plus rapide pour le développement → build/
```

Windows : `powershell -ExecutionPolicy Bypass -File scripts\build_win.ps1`.

Le build ne copie plus les plugins nulle part (une copie pendant que Live tourne le perdait : « plugin introuvable »). Pour tester dans Live : installer le `.pkg` (`scripts/make_installer_mac.sh`), ou configurer avec `-DGK_COPY_PLUGINS=ON` (copie dans `~/Library/Audio/Plug-Ins`, à éviter avec Live ouvert). Dans Ableton : Préférences → Plug-ins → Rescan.

Identifiants (nom, codes, bundle ID, version) : un seul fichier, `cmake/GrooveIds.cmake`.

## Installateurs (téléchargement gratuit)

```bash
scripts/make_installer_mac.sh                      # → dist/FrenchFilter-<v>-macOS.pkg (+ .zip avec les licences)
```

Windows (sur un PC avec Visual Studio 2022 et Inno Setup 6) :
`powershell -ExecutionPolicy Bypass -File scripts\make_installer_win.ps1` → `dist\FrenchFilter-<v>-Windows-Setup.exe`.
Sans PC, le workflow GitHub Actions (`.github/workflows/build.yml`) construit les deux installateurs dès que le dépôt est sur GitHub.

**Avant de publier sur ton site :** sans signature, macOS (Gatekeeper) bloque le `.pkg` téléchargé et Windows (SmartScreen) affiche un avertissement.
- macOS : compte Apple Developer (99 $/an), certificats « Developer ID Application » et « Developer ID Installer », puis
  `DEV_ID_APP=... DEV_ID_INSTALLER=... NOTARY_PROFILE=... scripts/make_installer_mac.sh` (signature + notarisation + agrafage).
- Windows : un certificat de signature de code (Authenticode), via `WIN_SIGN_CERT` / `WIN_SIGN_PASSWORD`.

Licence : `installer/common/LICENSE.txt` (freeware, à relire) et `THIRD_PARTY_NOTICES.txt`.

## Validation

```bash
ctest --test-dir build --output-on-failure   # ou build/tests/ff_tests_artefacts/Release/ff_tests
scripts/run_pluginval.sh build 10            # VST3 + AU, strictness 10
scripts/run_auval.sh                         # auval -v aufx FrFl Lalz
```

## Le son

**Un knob bipolaire.** Au centre (défaut), le plugin est transparent : la sortie est l'entrée exacte, retardée de la latence. Vers la **gauche**, le côté passe-bas (LP), vers la **droite**, le côté passe-haut (HP). Chaque preset a deux personnalités, une par côté. Une zone morte de ±1 % au centre absorbe le CC 64 d'un contrôleur MIDI.

Chaîne wet, suréchantillonnée 2x : drive asymétrique → grain de sampler → DC blocker → filtre (passe-bas ou passe-haut, 12 / 24 dB, résonance qui sature, cutoff poussé par un suiveur d'enveloppe) → phaser calé sur le tempo → pump déclenché par le kick → reverb (avec son propre filtre d'envoi) → makeup calibré. Les étiquettes sous le knob rappellent la signature du côté actif.

| Preset | ◀ côté LP | côté HP ▶ |
|---|---|---|
| **Filtered Disco** (défaut) | le French Touch classique : 24 dB, résonance qui grogne, léger pump, phaser | passe-haut résonant qui grogne + phaser |
| **Sunrise Sweep** | 12 dB doux + nappe de reverb | **riser** jusqu'à 1,4 kHz + grande reverb qui monte |
| **Muffled Club** | très sombre (110 Hz) + petite pièce mate : « derrière le mur » | « radio » : passe-haut + grain + petite pièce |
| **Acid Disco** | squelch (le filtre s'ouvre à chaque coup), résonance au max, drive 15 dB | squelch passe-haut, même mordant |
| **Touch 98** | grain de sampler 9 bits / 9 kHz + pump | sampler 8 bits sur le haut du spectre + pump |
| **Robot Funk** | filtre 12 dB qui « parle » (enveloppe +3,5 oct) + grain | passe-haut qui parle |
| **Sounds Better** | gros pump sur le kick + phaser lent (8 mesures) | pump + phaser large, passe-haut 12 dB |
| **Lady Groove** | 12 dB doux qui garde de l'air, phaser, un peu de pièce | passe-haut soyeux, phaser large, de l'air |
| **Space** | façon « Space » des DJM Pioneer : le signal reste intact, une reverb sombre (filtrée en passe-bas) monte | même chose avec une reverb aérienne (filtrée en passe-haut) |

## L'interface

Un gros knob tricolore, un personnage à béret qui change de pose avec le knob (8 poses), une barre de presets, un bouton On/Off.

- **Knob** : centre = neutre, gauche = LP, droite = HP · glisser verticalement (250 px pour toute la course, petit aimant au centre) · **Shift** ou **Cmd/Ctrl** pour un réglage ×10 plus fin · molette = 1 % par cran · **double-clic = retour au centre** · flèches du clavier · clic droit = menu de l'hôte (MIDI learn, automation). Saisie texte : `LP 40`, `HP 20`, `-40`, `+20`, `0`.
- **Presets** : ◀ ▶ ou clic sur le nom.
- **Fenêtre** : coin en bas à droite, de 75 à 200 % ; la taille est sauvegardée avec le projet.
- **Mascotte** (17 poses tirées des deux planches) : au centre avec de la musique, elle **danse** (une pose par temps) ; côté LP, elle devient sceptique, puis inquiète, puis abattue quand c'est étouffé ; côté HP, elle s'excite avec la montée (poings levés) puis **se bouche les oreilles** tout au bout ; quand tu reviens vite au centre (le **drop**), elle enchaîne yeux en étoile, saut bras en l'air, doigts pistolets, puis termine avec les **lunettes de soleil**. En bypass, elle dort.
- **DROP** (French Filter) : appuie pendant que le potard est tourné, il revient au centre pile sur le prochain temps / la prochaine mesure / les 2 prochaines mesures (DROP AT) ; clignote avec le compte à rebours, rappuie pour annuler, assignable en MIDI.

Captures : `build/tests/ff_screenshots_artefacts/Release/ff_screenshots screenshots` (une planche contact est incluse).
Assets de la mascotte : `scripts/make_mascot_frames.sh` régénère `plugins/french_filter/Assets/mascot_*.png` depuis les deux planches de `Assets/source/` (détourage, alignement, mise à l'échelle commune) ; l'ordre des frames correspond aux rôles définis dans `FrenchFilterMascot::poses()`.

## ff_render

```bash
FF=build/tools/ff_render/ff_render_artefacts/Release/ff_render
$FF sweep --out-dir renders                         # trajet centre → LP → centre → HP → centre sur 16 mesures à 124 BPM, chaque preset
$FF render in.wav out.wav --preset "Acid Disco" --automation curve.txt --beats --bpm 124
$FF gen-loop loop.wav --music                       # boucle de test (batterie + basse + accords)
$FF measure                                         # niveau K-weighted vs dry, par preset
scripts/calibrate_makeup.sh                         # régénère les tables makeupDb
```

Fichier d'automation : une paire `<temps> <amount>` par ligne (secondes, ou temps avec `--beats`), interpolation linéaire.

## Structure

`modules/groove_core` (code partagé de la suite) · `plugins/french_filter` (moteur, presets, assets) · `tools/ff_render` · `tests` · `scripts`. Choix et compromis : voir `DECISIONS.md`.

## Licence JUCE

JUCE 8 est sous double licence (AGPLv3 / commerciale). Vérifie la licence adaptée avant une distribution publique.

---

# Boogie Trio

Un chorus triple façon *string machine* des années 70 : à 0 % une seule voix, à 100 % un trio.

- **Stéréo façon « Wider »** : le centre reste exactement le signal d'origine (phase intacte), le chorus vit sur les côtés ; en mono, la somme L + R redonne l'entrée.
- **La basse reste sèche et mono** (passe-haut 24 dB sur l'envoi des voix).
- Chips **VINTAGE** (couleur BBD : passe-bas, saturation douce, souffle qui suit le signal) et **WIDE** (côtés plus larges). Chaque preset a ses valeurs par défaut, tes choix sont sauvegardés.
- Bus mono, stéréo et mono → stéréo. Latence nulle.

| Preset | Signature |
|---|---|
| Disco Strings | nappe de cordes disco, brillante, petite salle |
| Lush Pad | immense et lent, grande reverb, légère dérive de bande |
| Warble | instable, façon cassette : forte dérive, un peu de feedback, sombre |
| Velvet | épaississement discret et propre (bus, voix) |
| Funk Keys | Rhodes / clavinet : autopan en croches calé sur le tempo |
| Jet Set | flanger « jet » à feedback |
| Disco Gate | cordes hachées en doubles croches, calées sur le tempo |
| Moon Phaser | phaser sur 2 mesures + salle |

Mascotte : **Velvet**, le violoniste disco ; des clones apparaissent à partir de 50 % et se balancent sur la vraie phase du LFO.

Outils : `bt_render` (mêmes commandes que `ff_render`), captures `bt_screenshots`, installateur `scripts/make_installer_mac.sh BT`.

---

# Backwash

Une **reverb inversée en temps réel, calée sur le tempo** : chaque coup (snare, clap, voix, accord) est précédé d'un souffle qui « aspire » vers lui et s'arrête pile au moment du coup. Ce qui demandait plusieurs minutes (bounce, reverse, reverb, re-bounce, re-reverse, recalage) se fait en un knob, en lecture, sur n'importe quelle piste.

> **Deux modes de latence.** Par défaut, Backwash « voit » 2 s à l'avance pour préparer le souffle : c'est exact sur n'importe quel son, mais Ableton retarde tout le set de 2 s (≈ 1 mesure à 120 BPM : lecture, knobs et entrées monitorées répondent en retard).
>
> **LIVE (zéro latence)** : Backwash garde en mémoire la dernière mesure jouée et rejoue, avant chaque coup, le souffle du même coup une mesure plus tôt (calculé en arrière-plan, lu à la position musicale). Sur une boucle, c'est identique au mode 2 s ; le premier coup après lecture a déjà son souffle, la mémoire est gardée à l'arrêt et enregistrée avec le projet. Un coup qui change d'une mesure à l'autre reçoit le souffle de l'ancien ; il faut que le transport tourne.
>
> **LOCK** fige la mémoire : le souffle continue sur la grille même si la piste change ou s'arrête (break, drop), jusqu'au déverrouillage. Si la mémoire est vide, LOCK écoute d'abord une mesure complète, puis la fige.
>
> **LIVE et LOCK sont activés par défaut** (point jaune = mémoire vide / écoute en cours) : lance la lecture, la première mesure est mémorisée, les souffles arrivent dès la suivante, et y restent.

> **WAV (glisser vers Ableton, puis zéro latence)** : dès que Backwash a entendu une mesure (la mémoire de LIVE, point jaune éteint), la puce **WAV** sous LIVE / LOCK devient **DRAG**. Glisse-la dans ton set : tu obtiens **les souffles seuls de cette mesure**, en WAV d'une mesure, calculés au moment du glisser dans le mode 2 s (exact) avec le preset, le knob, LONG, SHIMMER, SWELL et HITS en cours. Pose-le sur une nouvelle piste, sur une barre de mesure, et mets-le en boucle : les souffles tombent pile sur tes claps, et tu peux retirer Backwash — plus aucune latence. Les fichiers vont dans Musique/Backwash (WAV 32 bits flottants, jamais écrits par-dessus un ancien) ; un clic sur DRAG montre le dernier dans le Finder.

**Le temps** (à droite du knob) :
- **SWELL** : longueur du souffle — PRESET (celle du preset), 1/4 BEAT, 1/2 BEAT, 1 BEAT, 2 BEATS, 1 BAR ; LONG la double toujours (plafond ~1,95 s, point jaune sur LONG au-delà).
- **HITS** : quels coups reçoivent un souffle — ALL (tous), 1 2 3 4 (chaque temps, sans les contretemps), BEAT 1, 2 + 4 (le backbeat), LAST (le dernier temps de la mesure), 1 / 2 BARS (le premier temps une mesure sur deux, pour les drops). Fenêtre de 1/8 de temps avant à 3/8 après chaque temps visé (claps en avance, swing). Un niveleur rapproche les coups faibles (kick, hats) du plus fort, pour que chaque coup visé ait un souffle audible.

- Longueur du souffle = beats du preset × (2 avec **LONG**) au tempo de l'hôte (120 BPM sans tempo), bridée à ~1,95 s ; à tempo trop lent, un point s'affiche sur le chip LONG.
- **SHIMMER** : une octave haute dans le souffle.
- Le knob règle le niveau (courbe douce), la brillance et la largeur du souffle ; il ne change pas sa longueur.
- À 0 %, la sortie est exactement l'entrée retardée de 2 s.

| Preset | Pour quoi |
|---|---|
| Snare Swell (défaut) | le classique : un souffle d'un temps vers chaque snare / clap |
| Vocal Suck | la voix « aspirée » avant chaque phrase, qui monte un peu en hauteur et bouge dans la stéréo |
| Clap Rewind | court (½ temps), la hauteur grimpe de 7 demi-tons comme une bande rembobinée, un peu saturé |
| Ghost Pad | tout le signal s'aspire en nappe fantôme qui tourne lentement dans la stéréo ; LONG par défaut |
| Big Inhale | énorme, avec SHIMMER et un filtre résonant qui monte jusqu'au coup : l'effet « avant le drop » |
| Reverse Echo | pas de nappe : des échos inversés à la double-croche, en ping-pong, qui arrivent sur le coup |
| Stutter Suck | souffle de 2 temps haché à la double-croche, ouvert juste avant chaque pas de la grille |
| Dusty Tape | sombre, saturé, lo-fi (échantillonnage réduit), hauteur qui monte de 3 demi-tons |

Mascotte : **Swell**, le surfeur. La vague derrière lui suit le knob et le rythme ; grâce au lookahead, il **inspire avant chaque coup**, en même temps que le vrai souffle, et l'arc du knob s'illumine pendant le souffle puis s'éteint d'un coup sur le coup.

Outils : `bw_render` (rendus à 100 %), captures `bw_screenshots`, installateur `scripts/make_installer_mac.sh BW`.

# Pew Pew

Le **pew disco** en instrument : chaque note MIDI joue un tom électronique qui glisse vers le bas, façon *disco lazer*. Le knob **PEW** va du tom plat (0 %) au pew le plus fou (100 %). Se charge sur une piste MIDI (instrument ou drum rack), **latence nulle**.

- **La note-off est ignorée** : chaque coup est un one-shot qui se joue jusqu'au bout de son enveloppe, comme un vrai tom. La longueur de la note MIDI ne change rien ; la vélocité règle la force du coup (courbe propre à chaque preset).
- La note règle la hauteur (le Do 60 = la hauteur de base du preset), 8 voix ; une 9e note reprend la plus ancienne avec un fondu de 2 ms.
- **MODE** (en bas à droite) : **MULTI** (défaut) laisse jusqu'à 8 pews se superposer ; **SOLO** n'en joue qu'un à la fois, chaque note coupe la précédente (fondu de 2 ms, sans clic). Les queues de ROOM et d'ECHO continuent.
- **ROOM** : la reverb (son mix maximal dépend du preset). **ECHO** : un écho stéréo calé sur le tempo, avec **SYNC** = 1/16 T, 1/16, 1/8 T, 1/8, 1/8 pointée (défaut) ou 1/4. **VOL** : le niveau de sortie, de −∞ à +6 dB (0 dB par défaut, aux trois quarts). Changer de preset ne touche ni ROOM, ni ECHO, ni SYNC, ni VOL.
- All Notes Off / reset : coupure propre en 5 ms.
- Chips (sous ROOM, chaque preset a ses valeurs par défaut) : **UP** retourne le glissement (le pew monte au lieu de descendre) ; **LONG** double la tenue et la décroissance ; **ROLL** transforme chaque note en roulement de doubles-croches au tempo (5 coups, chacun plus doux).
- La **vélocité** règle aussi la profondeur du glissement : un coup fort glisse plus loin (60 % de la profondeur au plus doux).
- **« ⋯ »** (à gauche, au-dessus de ROOM) ouvre MORE : **WAVE** (PRESET = l'oscillateur du preset, SINE, TRI, SQUARE, FM, METAL) ; **TOM** : TUNE (±12 demi-tons), DECAY, GLIDE, DETUNE ; **COLOUR** : DRIVE, CLICK, NOISE (le souffle d'une caisse claire Simmons), TONE ; **FX** : WOBBLE (vibrato de soucoupe volante), SPACE (taille de la reverb), FEEDBACK et WIDTH (l'écho) ; **PLAY** : VEL (sensibilité à la vélocité), KEY TRACK (0 % : toutes les touches à la même hauteur), HITS (2 à 16 coups dans ROLL) et RUSH (le roulement accélère ou ralentit). Par défaut, chaque réglage laisse le preset tel quel.
- **Pitch bend** ±2 demi-tons sur les notes qui sonnent ; la **molette** pousse PEW vers 100 % pour les coups suivants.
- **ROLL dessiné** (MORE, sous PLAY) : niveau et hauteur de chaque coup du roulement, à la souris ; formes au clic droit ; gardé avec le projet, les presets n'y touchent pas.

| Preset | Pour quoi |
|---|---|
| Laser Pew (défaut) | le pew disco de référence : la note tenue qui glisse doucement vers le bas, grosse reverb |
| Disco Tom | le tom disco : chute rapide, un peu de chaleur |
| Robo Zap | carré filtré qui glisse profond et régulier : effet robot, pour les fills |
| Space Toms | FM métallique à longue queue, pour les breaks et les nappes rythmiques |
| Deep Drop | un sub qui glisse lentement d'une octave et demie, pour les basses et les drops |
| Syndrum 76 | le tom électronique de la fin des années 70 : sinus pur, chute vive, court |
| Bubble Pop | un « bloop » court qui monte (UP par défaut), pour les fills funky |
| Arcade Zap | carré brillant, glissement rapide, lo-fi : le laser de jeu d'arcade |
| Disco Cowbell | deux carrés désaccordés (~540 / 800 Hz) : une cloche disco jouable en hauteur |
| Siren Sweep | glissement très long et lent avec un léger flottement : la sirène dub, pour les breaks |
| Simmons Tom | le tom électronique des années 80 : triangle, souffle de caisse claire, clic dur |
| 8-bit Coin | carré qui saute d'une octave : la pièce de jeu vidéo |
| UFO Wobble | longue descente qui vibre : la soucoupe volante |
| Disco Snare Zap | une caisse claire électronique courte, presque tout en souffle |
| Zap Burst | un blip FM aigu qui retombe vite |
| Metal Ping | une cloche métallique (WAVE METAL) |
| Reverse Riser | une montée lente d'une octave (UP + LONG), pour les transitions |
| Dub Siren | la sirène dub : carré qui vibre à fond, écho qui s'emballe |

Mascotte : **Tomi**, le batteur disco. Il frappe à chaque note, plus fort avec la vélocité ; sa pose suit le knob (coup tranquille à 0 %, tour de baguette, étincelles, baguettes en l'air, saut euphorique à 100 %). Son tambour (dessiné par le code) se soulève avec le pitch, des ondes au sol suivent ROOM, des « fantômes » de Tomi rejouent le coup aux temps de l'écho. En bypass, il s'endort à côté du tambour.

Outils : `gb_render` (rendu MIDI : `pattern`, `render`, `sweep`, `analyze`, `levels`), captures `pp_screenshots`, poses de Tomi `scripts/make_tomi_frames.sh`.

# Sing It Back

Une **foule qui chante avec ta voix**. Le knob **CROWD** va de **SOLO** (0 % : ta voix seule, bit à bit) à **CROWD** (100 % : jusqu'à 12 voix qui chantent avec toi, la foule devant, ta voix en guide). Pour une voix seule (monophonique) : effet audio sur une piste de voix.

- **Dans la gamme** : un détecteur de hauteur (YIN) suit ta voix ; chaque voix de la foule chante l'unisson, une harmonie (tierces, quintes, quartes, octaves, ou Auto = la tierce de la gamme) ou l'octave du dessous, dans le **ton** et la **gamme** choisis en bas (majeure, mineure, dorienne, mixolydienne, pentatoniques). **SNAP** cale chaque voix sur la note juste de la gamme ; sans SNAP, les intervalles sont fixes. La note que tu chantes s'affiche en solfège.
- **Justesse et formants** : pitch shift PSOLA maison (grains de deux périodes aux marques de hauteur), juste à ±2 cents ; le timbre (les formants) reste celui de ta voix — pas d'effet « Chipmunk ».
- **Jamais robotique** : chaque voix a son retard (3–40 ms), son léger désaccord, son vibrato, son niveau, sa place stéréo et son envoi de reverb ; elles décrochent de temps en temps (DROPS) ; rien ne chante sur les consonnes sourdes.
- **STYLE** : Club (défaut), Gospel (accords empilés), Stade (une foule qui scande), Chorale (serrée et juste), Enfants (une octave au-dessus, petites voix), Géants (une octave en dessous), Robots (accords raides, voulu).
- **RÉPONSE** : Ensemble, ou la foule te renvoie ta phrase **une demi-mesure ou une mesure plus tard**, au tempo de l'hôte : le *call & response*.
- Panneau **VOIX** (comme un harmoniseur) : pour chacune des 12 voix, sa partie (Style, Unisson, Tierce + / −, Quarte +, Quinte + / −, Octave + / −, Muette), son niveau, son pan et son timbre, avec un voyant quand elle chante.
- **HARMONIE**, **VOIX** (4 / 8 / 12) ; panneau **⋯** : SPREAD (largeur), HUMAN (humanisation), DROPS (décrochages), ROOM et ROOM SIZE (Petite / Club / Stade) — la reverb ne touche que la foule.
- Au-delà de 40 %, ta voix recule doucement (−10 dB à 100 %) pour laisser la foule devant.

| | |
|---|---|
| **Latence** | 1024 échantillons à 44,1 / 48 kHz (21,3 ms à 48 kHz), 2048 à 88,2 / 96 kHz ; annoncée à l'hôte, compensée par le DAW |
| **CPU** | ~2,5 % d'un cœur, 12 voix stéréo à 48 kHz (Mac Intel) |
| **Bibliothèques tierces** | aucune (JUCE seulement) |

Mascotte : **Sugar**, la diva disco. Elle chante quand tu chantes (une pose par syllabe), son énergie suit CROWD (bras tendu, doigt levé, sauts avec paillettes), elle invite la foule entre les phrases et la désigne pendant une RÉPONSE ; main sur le cœur après une longue phrase au maximum ; elle s'endort en bypass. Autour d'elle, une silhouette par voix qui chante vraiment ce que chante sa voix (et dont l'allure suit le STYLE).

Outils : `sib_render` (rendus d'écoute depuis la racine du dépôt → `renders/sing_it_back`), captures `sib_screenshots`, poses de Sugar `scripts/make_sugar_frames.sh`.

# Kick Lock

Sur la **piste de basse**. Deux choses en une :

- **Le ducking de sidechain** : à chaque kick la basse se creuse et revient selon une courbe — préréglages Exponential / Linear / S-curve / Bounce, ou **Custom** dessinée sur l'oscilloscope (glisser les points, double-clic pour en ajouter / ôter, l'anneau d'un segment pour le courber, clic droit = préréglages). RELEASE (1/16 … 1/2, au tempo), DEPTH, MIX.
- **LOCK** : au moment du kick, la phase de la **fondamentale** de la basse est tournée pour tomber sur TARGET (0° = le sub monte par zéro sur le kick) : plus de creux ni d'annulation entre le kick et le sub. Seule la fondamentale (sous SUB CUT) est touchée, le reste de la basse jamais. MODE **Hold** (la correction tient d'un kick au suivant) ou **Transition** (seulement autour du kick, retour à la basse d'origine après le release). OFFSET et WAVE START ajoutent un décalage voulu. Survoler ou tourner TARGET / OFFSET / SUB CUT / WAVE START : l'écran montre ce qu'ils font.

## Le kick : Kick Lock Send (fourni)

Pose **Kick Lock Send** sur la **piste du kick**, au même numéro **LINK** (0 à 10) que Kick Lock : il lui envoie la position de chaque kick (et sa forme d'onde pour l'oscilloscope) — **aucun routage** dans Live, VST3 ou AU. Plusieurs Kick Lock peuvent écouter le même Send (basse, sub...) ; deux Send sur un même numéro = conflit affiché. Son knob PUNCH et SUSTAIN sculptent le kick (transient shaper), SENS règle la détection.

TRIGGER : **Auto** (le Send de son LINK, sinon le tempo), **Link**, **Beat** (les temps de l'hôte), **Sidechain** (le routage sidechain de l'hôte, seulement si choisi : dans Live, section Sidechain à gauche de l'appareil, en VST3).

## Limites de la mesure de phase

- La fondamentale est mesurée (YIN, 35–160 Hz) puis projetée sur une période : juste pour une basse **monophonique** ; un accord grave ou des couches très désaccordées passent en partie avec elle.
- Une note qui démarre sur le kick est laissée telle quelle (elle démarre déjà en phase) ; une note qui démarre entre deux kicks repart sans correction jusqu'au kick suivant (pas d'attaque tournée, pas de clic).
- Glissés, FM large, bruit : statut UNSTABLE, la correction est gelée (Hold) ou absente (Transition).
- Statut : LOCKED / LOCKING / UNSTABLE / LOW SUB / MONO LOSS / NO KICK (· LINK / · BEAT selon la source) ; la phrase complète en info-bulle, les chiffres en bas.

## Latence

**PRECISE** (par défaut) : ~50 ms — Kick Lock voit les 25 premières ms de la collision et prédit la suite de la basse (la queue du kick, jusqu'à 300 ms) ; la rotation arrive juste après le kick, quand le ducking tient le sub bas; **PRECISION** règle ce compromis : 35, 50 (par défaut), 65 (rotation en place avant le kick) ou 340 ms (toute la collision vue, rien de prédit) et le bas de la basse, sans détection de note ; le DAW compense, c'est pour le mixage. **LIVE** : ~32 ms (le cycle de basse qui suit chaque kick est mesuré avant d'être entendu ; la note est suivie), pour jouer. Avec Kick Lock Send et un gros buffer audio, un peu plus pour attendre les kicks de l'autre piste : Kick Lock ne devine jamais un kick.

Tests : `kl_tests` (30 cas : phase, convergence, ducking, lien, détection, niveau...), `kl_render`, `kl_screenshots` (`--web` pour les visuels du site), pluginval 10 et auval (`aufx KkLk Lalz`, `aufx KkLs Lalz`).

## Installateurs de la suite

```bash
scripts/make_installer_mac.sh FF    # French Filter
scripts/make_installer_mac.sh BT    # Boogie Trio
scripts/make_installer_mac.sh BW    # Backwash
scripts/make_installer_mac.sh PP    # Pew Pew
scripts/make_installer_mac.sh SIB   # Sing It Back
scripts/make_suite_installer_mac.sh  # toute la suite en un seul installateur → dist/GrooveKnobs-<v>-macOS.pkg
```

Windows : `scripts\make_installer_win.ps1 -Plugin FF|BT|BW|PP|SIB|Suite|All` (Visual Studio 2022 + Inno Setup 6 ; `Suite` / `All` produisent aussi `GrooveKnobs-<v>-Windows-Setup.exe`), ou le workflow GitHub Actions, qui construit les cinq plugins, la suite et leurs installateurs Mac et Windows à chaque push.

# Slapper

Instrument MIDI : **la basse funk en un knob**. Pas de samples : une corde modélisée (chaque harmonique avec son amortissement, la corde qui tape les frettes), un micro de P-bass, un sub calé sur la fondamentale, un ampli (saturation suréchantillonnée, baffle modal). Mascotte : **Pluck**.

- **FUNK** (le knob) : de la basse ronde (0 %) au slap agressif (100 %) — dureté du pouce, clac des frettes, rebond, saturation, timbre.
- **ENGINE** : **STRING** (la corde), **ANALOG** (mono-synthé, filtre 24 dB résonant), **FM** (deux opérateurs, la basse FM des années 80), **PULSE** (impulsion à largeur modulée, la basse boogie / disco). Chaque preset choisit le sien.
- **ATTACK** (doigt → slap → pop ; sur les synthés : la vitesse de l'attaque), **MUTE** (paume, longueur des notes), **DRIVE**, **TONE**, **VOL**. PICK, STRING, BODY, HUMAN : réglés par les presets, automatisables.
- **MONO** (par défaut) : une note jouée par-dessus une autre glisse vers elle (30–80 ms) ; vélocité < 20 : ghost note. **POLY** : 6 voix. Pitch bend ±2 demi-tons. Latence nulle.
- 24 presets au même volume (`trimDb`, `scripts/calibrate_slapper_trims.py`). Tests : `ctest -R sl_` (accord ±2 cents, 60 s de jeu aléatoire, réglages tournés en jouant sans grésillement, presets distincts, CPU < 4 % pour 6 voix).
- **PATTERN** (OFF par défaut) : tiens une note ou un accord, Slapper joue une ligne de basse au tempo du DAW (OCTAVES, FUNK, DISCO, BOOGIE, SLAP, WALK). Fondamentale = la note la plus grave, la tierce de l'accord choisit mineur ou majeur ; calée sur les mesures du DAW, suit ta vélocité.

# Crackle

Effet : **le grain lo-fi en un knob**, GRAIN (0 = le son intact, au bit près). Mascotte : **Hiss**, la cassette.

- La chaîne : bande (HP 40→350 Hz, LP 18→3,5 kHz) → wow et flutter (ligne à retard modulée) → saturation ×2 (TYPE : Tube, Transformer, Speaker, Tape, Fold, Hard ; FOCUS : la bande saturée) → bitcrush (16→6 bits, maintien d'échantillon) → radio AM (bande, mono, évanouissement) → + souffle, vinyle (impulsions + dé-accentuation RIAA), statique → coupures → MIX → VOL. Latence 17 échantillons (la saturation suréchantillonnée), compensée par l'hôte.
- Chaque effet a son knob dans « ⋯ » (TAPE, VINYL, RADIO, SATURATION, DIGITAL), avec **AUTO** : il suit GRAIN (sa courbe, `GrainMap.h`) tant qu'on ne le touche pas. **NOISE** : le niveau des bruits ajoutés seulement.
- 12 presets, volume calibré sur de la musique (`cr_render calibrate`). Tests : `ctest -R cr_`.
- **AGE** : le son vieillit (8 à 64 mesures depuis le début du morceau) ou se nettoie (CLEAN 8 à 64), calé sur la position du morceau ; le point clair sur GRAIN montre le grain entendu.

# Head Spin

Effet : **le son tourne autour de ta tête**, vue de dessus, sur une forme ; **MIX** en knob principal (0 = le son intact, au bit près). Mascotte : **Kiko**, le b-boy (vu de dessus au centre, de face à gauche).

- **Formes** : rond, ovale, triangle, carré, huit, étoile, et **CUSTOM** — ton dessin au crayon dans la vue de dessus (remis dans le sens horaire, départ devant, lissé, hors de la tête, sauvé avec la session). Morphing continu entre voisines (glisser sur les icônes). Vitesse constante le long du trajet (abscisse curviligne, coins arrondis). À la souris : tirer la forme l'étire (LARGEUR / PROFONDEUR), tirer à l'extérieur ou avec alt la tourne (ROTATION), double-clic : remise à zéro.
- **Mouvement** : SENS (gauche → droite = horaire vu de dessus, le son passe devant), MODE Sync (8 mesures à 1/32, normal / pointé / triolet, calé sur la mesure) ou Hz (0,01–20), DÉPART, GROOVE (une pause sur chaque temps), RELANCE (une note MIDI ou une attaque ramène le son au départ, glissé de 12 ms).
- **Rendu** : modèle de tête sphérique (Woodworth, ombre de Brown-Duda par oreille, pavillon avant / arrière, distance 1/r et salle, Doppler limité à ±2 %) ; **RENDER** Enceintes (panoramique + indices) ou Casque (binaural) ; **3D** pousse l'avant / l'arrière et la distance au-delà du réel (devant : présence ; derrière : étouffé, plus de salle) ; DISTANCE, LEVEL ; indicateur de somme mono. Latence nulle, aucune allocation dans le traitement.
- 7 presets (Merry-Go-Round, Ping Pong Club, Triangle Trance, Behind You, Headspin, Figure Eight, Reverse Ride). Tests : `ctest -R hs_`. Prototype et rendus : `prototypes/headspin/render`. Poses de Kiko : `scripts/make_kiko_frames.sh`.

# Ballroom

Effet : **la réverbe qui fait de la place à ta musique** ; **SPACE** en knob principal, le dry / wet (0 % : l'entrée au bit près ; 100 % : la réverbe seule, au niveau du dry — lié au MIX du panneau). Mascotte : **Mira**, la boule disco (elle danse avec SPACE et le tempo, scintille avec la réverbe).

- **Salles** (MODE) : Studio, Club, Ballroom, Plate, Mirror, Space, Gate. FDN à 8 lignes (Hadamard / Householder), un allpasse dans chaque boucle (densité d'écho), modulation lente par ligne, RT60 par bande (BASS MULT / XOVER, HIGH MULT / XOVER) ; early : allpasses modulés, multi-tap sur EARLY SIZE, smear ; DEPTH (early ↔ late), EARLY SEND, PREDELAY, HIGH CUT, FREEZE.
- **CLEAR** : la queue recule bande par bande (5 bandes) là où le son sec joue, et revient en 250 ms dans les silences (`Clear.h`).
- **ROOM** (en bas à droite) : MAIN / EARLY / LATE et la courbe de décroissance ; **CUSTOM** s'allume quand la salle a été modifiée — un clic recharge celle du preset (SPACE gardé).
- 22 presets. Tests : `ctest -R bl_`. Prototype, rendus et calage des niveaux : `prototypes/ballroom/render` (`quick`). Poses de Mira : `scripts/make_mira_frames.sh`.

# Daft Chunk

Instrument : **le découpeur de samples qui crée tes boucles**. Mascotte : **Chunky**, le robot à tête d'écran (ses blocs s'allument à chaque tranche jouée).

- **Analyse** (`Analysis.cpp`) : flux spectral (total, grave, aigu), tempo par autocorrélation + peigne (une boucle d'un nombre entier de mesures verrouille le tempo), premier temps, tonalité (chroma + profils de Krumhansl), attaques affinées, YIN pour la hauteur ; types KICK, SNARE, HAT, VOICE, TONAL, NOISE.
- **Découpe** : TRANSIENTS, GRID (1/4, 1/8, 1/16) ou MIXED, 64 tranches au plus ; coupes déplaçables à la souris, zoom de la forme d'onde. **SYNC** : Free, Tempo (étirement Signalsmith Stretch, même hauteur), Vinyl.
- **Son** : 16 voix ADSR, filtre bipolaire (passe-bas à gauche, passe-haut à droite) global et par tranche, Choke / Poly, One shot / Gate ; tranches jouées en MIDI à partir de Do1.
- **LOOP CREATOR** (`Generator.cpp`) : 6 styles, CHOP de ORDER à WILD, LENGTH, jonglage de temps, formes (AB, AAAB…), rythmes euclidiens, règles (temps 1, gamme, relance), verrous ; ne refait pas une boucle déjà là. 8 emplacements, ENCORE, séquenceur, annuler / rétablir. Chaque sample chargé est copié dans `~/Music/Daft Chunk/Samples` (nommé d'après son contenu, SHA-256) : la session rouvre cette copie. Chaque boucle se glisse en entier (toute la carte) en WAV, MIDI ou KIT, au choix de DRAG AS (`~/Music/Daft Chunk`), MIDI CAPTURE.
- **Effets** : SWEEP (4 / 8 / 16 mesures ou celui de la boucle), PHASER, FLANGER (RATE 1–8 mesures), PUMP, CRUSH, MIX.
- 10 presets. Tests : `ctest -R dc_` (ou `dc_tests`). Captures : `dc_screenshots [dossier]`, visuels du site : `dc_screenshots --web web-assets`. Poses de Chunky : `scripts/make_chunky_frames.sh`.
- **TO KEY** : un clic sur la tonalité transpose tout le sample dans celle de ton morceau (même mode, même tempo, −6 à +5 demi-tons), en TEMPO, FREE ou VINYL ; les exports suivent.
