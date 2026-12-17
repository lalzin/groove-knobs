# Changelog

## Prochaine version — en préparation

### Spotlight (nouveau, en développement, pas dans l'installateur)
- Chaîne voix à un knob : étape 2, EQ tonal (corps, présence, air, TONE) et saturation suréchantillonnée 2x/4x (Tube, Tape, Console, HQ) ; Lumi, la mascotte (112 poses dessinées par Alan : sommeil, réveil, chant, danse sur le tempo, yeux plissés sur les « s », sueur du limiteur, dos tourné en bypass), faisceau et paillettes ; knob aux couleurs de Lumi ; panneau « ⋯ » complet : micro-EQ avec courbe et points à déplacer, de-esser (DE-ESS, S FREQ, LISTEN), dynamique (LEVEL, COMP), saturation (DRIVE, HQ) ; 12 presets qui règlent tous les potards ; étape 3 : niveau de sortie automatiquement égal à l'entrée et limiteur à anticipation true-peak (−1 dBTP), niveau qui se recale en une seconde quand on bouge un réglage, LISTEN sans son direct près de 0 % ; étape 1, mise à niveau de la voix, passe-haut, leveler optique, de-esser adaptatif split-band, compresseur FET en parallèle ; étape 5, moteur adaptatif : détection de la hauteur de la voix, coupe-bas AUTO qui suit la note la plus basse (70–120 Hz), suppresseur de résonances à 4 bandes dynamiques (réglage RESO, bandes affichées sur la courbe) ; scène : vumètres IN / OUT (crête, maintien, plafond −1 dBFS), projecteurs qui s'allument avec la réduction de chaque étage (LEVEL, DE-ESS, COMP, AUTO, LIMIT), spectre de la sortie en direct derrière la micro-EQ, points de l'EQ au clavier, comparaison A/B (deux slots enregistrés avec la session) ; étape 4 : doubleur compatible mono (DOUBLE : deux copies accordées de ±5 à 12 cents, retards de 8 à 25 ms qui dérivent au hasard, presque absentes de la somme mono) et ambiance (SPACE : plaque courte et écho sur le tempo de l'hôte, 1/8 ou 1/4, creusés pendant le chant) ; rangée SPACE dans le panneau « ⋯ » (DELAY, ECHO, DECAY, DUCK) ; presets dosés (Airy Backs double, Disco Silk plaque, French Filtered écho en 1/8…).

**Kick Lock**
- **FOLLOW** (sous RELEASE) : le ducking dure exactement le temps du kick. Sa longueur est mesurée sur chaque kick entendu (Kick Lock Send ou sidechain) et la courbe s'étire dessus ; l'oscilloscope affiche « FOLLOW 182 ms ». RELEASE reprend la main tant qu'aucun kick n'est mesuré.
- **Zone rouge sur l'oscilloscope** : là où le kick et la basse s'annulent (plus de 2 dB perdus), avec une barre rouge dessous ; plus c'est foncé, plus la perte est forte.
- **Accord du kick et de la basse** : en bas de l'oscilloscope, la note de fin du kick et celle de la basse, et de combien accorder le kick (« KICK 50 Hz · BASSE 55 Hz → accorde le kick de +1,6 demi-ton »).
- **LOCK sur tout le kick** : la phase est choisie sur toute la durée du kick mesurée (jusqu'à 600 ms, pour les 808), plus seulement sur ses 300 premières ms.
- **DUCK BELOW** : ne baisse que le grave de la basse (sous 60 à 200 Hz), ses médiums et ses aigus restent ; Full (par défaut) garde le sidechain habituel.
- Les nouveaux textes (bulles d'aide, accord) sont en français ou en anglais selon la langue du Mac ; le guide « ? » dans les deux langues.

**Toute la suite**
- **En français ou en anglais selon la langue du Mac** : bulles d'aide, messages à l'écran, menus et alertes de tous les plugins (Backwash l'était déjà). Restent en anglais les noms des paramètres vus par le logiciel hôte, les étiquettes courtes des boutons (MIX, VOL, LOCK…), les valeurs des sélecteurs et les noms de presets.

**Crackle**
- **RADIO AUTO marche enfin** : éteint, le knob RADIO est entendu (jusqu'ici la radio suivait toujours GRAIN). Les presets sonnent exactement comme avant : leur RADIO reste sur AUTO.
- **AGE** (bouton en bas à gauche) : pendant la lecture, le son vieillit avec le morceau, GRAIN monte de 0 à ta valeur sur 8, 16, 32 ou 64 mesures depuis le début du morceau, ou l'inverse avec CLEAN (de ta valeur au son propre). Toujours le même grain à la même mesure, même en boucle ; un point clair sur l'anneau montre où en est GRAIN. Off par défaut.

**French Filter**
- **DROP** : le potard revient au centre pile sur le prochain temps, la prochaine mesure ou les 2 prochaines mesures (DROP AT, mesure par défaut), au tempo du DAW ; transport arrêté : tout de suite ; rappuyer annule. Pendant l'attente le bouton clignote avec le compte à rebours (DROP 2), une flèche montre où le potard retombe, la mascotte fait son drop. Assignable en MIDI.

**Pew Pew**
- **ROLL dessiné** (MORE, sous PLAY) : une barre par coup du roulement, son niveau (0–100 %, 0 = silence) et sa hauteur (±12 demi-tons) à la souris ; double-clic remet un coup, clic droit propose des formes (Fade in/out, Accent 1, Rise +12, Fall −12, Reset). RUSH et HUMAN par-dessus ; à plat, le roulement sonne exactement comme avant.

**Slapper**
- **PATTERN** (OFF par défaut) : tiens une note ou un accord, Slapper joue une ligne de basse au tempo (OCTAVES, FUNK, DISCO, BOOGIE, SLAP, WALK), calée sur les mesures du DAW (le 1 sur le temps fort) ou partant sur ta touche transport arrêté. La note la plus grave est la fondamentale, la tierce de l'accord choisit mineur ou majeur ; les doubles croches jouées s'allument sous PATTERN.

**Daft Chunk**
- **TO KEY** : clique sur la tonalité pour transposer tout le sample dans celle de ton morceau (même mode, plus court chemin de −6 à +5 demi-tons, « Am → Cm +3 »), sans changer le tempo ; en TEMPO, FREE et VINYL ; le PITCH des tranches et les hauteurs de SEQUENCE s'ajoutent ; exports WAV et KIT transposés. Tonalité incertaine : grisé. Changer de tonalité (ou de tempo en TEMPO) pendant qu'une note joue ne coupe plus : fondu enchaîné de 3 ms.

**Hands Up**
- **AUTO RISE LOOP** : la montée va de la note jusqu'à la fin de la boucle de ton séquenceur, le drop tombe pile dessus ; boucle déplacée pendant la montée : elle se recale sans saut. Sans boucle donnée par l'hôte : 8 mesures, et l'anneau l'affiche (« PAS DE BOUCLE : 8 MESURES »). En RENDER, LOOP = les N mesures du rendu.

## Groove Knobs Connect 0.1.1

- **Connect se met à jour elle-même** : quand une nouvelle version est annoncée, « Mettre à jour » télécharge son installateur, vérifie son empreinte signée (manifeste du site), l'ouvre et ferme Connect pour qu'il la remplace. Sans empreinte signée pour cette version, le bouton ouvre la page de Connect comme avant.
- Les images de Hands Up (icône, mascotte, capture) sont dans l'app.

## 0.2.0 — en préparation (toute la suite, douze plugins + Groove Knobs Connect)

**Groove Knobs Connect** (nouveau, 0.1.0) : l'application qui installe, met à jour et désinstalle les plugins de la suite (Mac et Windows). Pas de compte : ton e-mail est vérifié une seule fois par un code. Sur Mac, les mises à jour se font sans installateur (signature vérifiée). L'installateur de la suite l'installe aussi.

**Toute la suite**
- Bouton **« ? »** en haut de chaque plugin : le guide complet, en français ou en anglais.
- La pastille de mise à jour ouvre Groove Knobs Connect sur le plugin (sinon sa page de téléchargement).
- Vérification des mises à jour réduite au minimum : une fois par semaine pour toute la suite, plus rien quand une mise à jour est déjà connue.
- Les flèches de preset suivent toujours le vrai preset (le nom ne restait parfois pas à jour, et la flèche de droite se bloquait).

**Hands Up** (nouvel instrument) : la montée avant le drop.
- **Pads** : « ADDED TO MY SOUNDS » s'efface après 3 s et dès que le pad change de son (un preset, les flèches).
- **HYPE** : pousse la montée d'AUTO RISE jusqu'au bout ; tourné seul (main ou automation), il lance la montée et la lâche au repos.
- **Flèches de preset** : le nom suit toujours le vrai preset et la flèche de droite ne reste plus bloquée après un changement de son (Live) ; les presets ne sont plus des « programmes » du DAW.
- **MIDI pour Hands Up** : la poignée MIDI rejoue la montée sur la piste de Hands Up (la touche tenue, la molette sans AUTO RISE) ; les coups pour un drum rack dans _drums.mid.
- **Onglets en haut** : MAIN, FX, ROLL, PADS, MIX, RENDER toujours visibles au-dessus du panneau central (plus de bouton FX en bas).
- **Une ligne par pad** : le séquenceur a 4 lignes (snare, clap, tom, sample), chaque pad son propre rythme ; un voyant pour éteindre ou allumer chaque ligne en un clic ; menu par ligne ; déposer un fichier audio sur une ligne le charge sur ce pad. 19 presets passés en lignes, 8 nouveaux (42).
- **Nouvelle mascotte** : une fusée de feu d'artifice ; couleurs bleu nuit et jaune.
- **MIX** : le volume de chaque élément (4 pads, riser, bruit, impact, master) dans FX > MIX ; riser et bruit plus forts par défaut (+6 dB) ; interrupteurs RISER / NOISE et note du riser (KEY) sur la page principale.
- **10 types de riser** : HOOVER, PULSE, CHORD, ORGAN, WOBBLE, LASER en plus. **START** et 4 courbes de plus (EARLY, S-CURVE, STEPS, WOBBLE) pour chaque effet. **34 presets** (12 nouveaux).
- **MY SOUNDS** : tes propres sons dans chaque pad. Glisse un ou plusieurs fichiers sur un pad (ou « Add sounds... » dans son menu) : ils sont rangés dans Musique/Hands Up/My Sounds et proposés dans le menu de tous les pads, sous-dossiers compris.
- **Les sons de LALZIN** : les 26 sons des pads (caisses claires, claps, toms, crash, kick) sont des échantillons maison ; plus aucune voix. Le pad 3 devient TOM, l'impact « Hands Up » disparaît (CRASH, KICK BLOW, REVERSE).
- Tiens n'importe quelle touche à partir de Do3 : un roulement de caisse claire accélère (1/4 → 1/32 ou 1/64, par paliers ou en continu), ou garde une division (FIXED), une vitesse (FREE) ou suit un séquenceur 16 pas. HYPE (ou AUTO RISE, sur 1 à 16 mesures) fait monter filtre, hauteur, réverb, souffle et riser.
- Lâche la note : le drop. Coupure franche, silence optionnel (GAP), impact (crash, kick sub, souffle inversé, « hands up »), queues qui se referment. ON BAR cale le drop sur le prochain temps 1.
- Sous Do3 : DOWNLIFTER, la même chose à l'envers. La note jouée donne la note du riser : joue dans la tonalité du morceau.
- 4 pads (snare, clap, voix, ton sample avec CHOP), 30 sons inclus synthétisés par le plugin, 22 presets.
- RENDER : la montée en WAV 24 bits au tempo, à glisser dans Ableton ; MIDI : le même roulement en notes (pad 1 = Ré1, 2 = Ré#1, 3 = Mi1, 4 = Fa1) pour le rejouer avec tes propres sons.
- Séquenceur 16 pas toujours visible, avec un générateur de pas (GROOVE, FOUR, GALLOP, BROKEN, TRAP, CRESCENDO), 4 motifs, CLEAR et FILL. Gros bouton HYPE au centre, entouré d'un arc qui suit la montée.
- Chaque pas a sa chance de jouer (clic droit sur le pas) ; LENGTH enchaîne les motifs sur 32 ou 64 pas ; SWING et HUMAN sous les pas.
- 4 risers (SUPERSAW, SQUARE, SINE, SIREN) et 4 souffles (WASH, SWEEP, DARK, GATED), choisis sous Hype ; chaque preset a les siens. KEY peut aussi fixer la note du riser. PUMP : chaque coup fait respirer le riser, le souffle et la réverb.
- Le riser joue la touche : octave comprise (Do3 à Si3 = OCTAVE, Do4 une octave au-dessus), glisse vers une deuxième touche tenue et revient à la première. La pression (aftertouch) et la molette de modulation poussent la montée.
- RELEASE : ce que fait le son de la montée au drop : CUT (coupure nette), ECHO (il part dans l'écho), BRAKE (arrêt de platine), SPIN (retour arrière). Le drop reste à la relâche.
- PAD ROLL : tiens un pad dans la fenêtre, il roule sur la grille du morceau (1/4 à 1/32, 1/8T), montée en cours ou non, comme les pads d'une table d'effets.
- Hype, la mascotte : 32 poses ; il compte les 4 dernières mesures sur ses doigts, applaudit, crie ou lève le poing selon le pad, réagit aux presets, au rendu et aux fichiers glissés.

**Backwash 2**
**Backwash 2 : le STUDIO.** La fenêtre s'agrandit : à gauche, Backwash comme avant ; à droite, un studio qui fabrique des WAV prêts à glisser dans le DAW.
- **GRAB** capture les 1, 2, 4 ou 8 dernières mesures jouées (ou dépose un fichier audio). Les mots sont détectés tout seuls : clique un mot, Maj+clic pour en ajouter, glisse pour un passage.
- **RISER** : une reverb inversée de la sélection qui monte jusqu'au temps fort (1 temps à 8 mesures), avec CURVE, TONE, REWIND, CHOP, WIDTH et LAND (le mot retombe sur le temps fort).
- **STUTTER** : la sélection répétée sur la grille jusqu'au temps fort (1 à 16 fois, 1/4 à 1/32 et triolets), avec ACCEL, PITCH, GATE, FILTER, FADE IN, REVERSE et LAND.
- **Aperçu** du WAV avant l'export (mesures et temps fort « DROP »), **PLAY** pour l'écouter, et la poignée **DRAG WAV** : le fichier commence sur une barre de mesure et le drop tombe sur une barre de mesure.
- **THROW** : la fin de phrase qui part en échos au tempo (ping-pong, de plus en plus sombres, la bande qui descend) ou en reverb figée (FREEZE), sur 1 à 8 mesures ; le mot reste à sa place dans la mesure.
- **CHAIN** : riser, puis stutter, puis le mot, en un seul WAV.
- **23 presets** répartis entre les quatre modes (menu PRESETS), et Swell qui inspire jusqu'au drop pendant l'écoute.
- **FX**, pour tous les modes : PITCH (la hauteur de la sélection, sans changer sa durée), FILTER, PHONE (effet téléphone), DRIVE, LO-FI, ECHO au tempo (ping-pong, grille au choix), REVERB, RAMP (montée de volume) ; FX ON DROP pour les garder après le temps fort, RESET FX.
- **Deux pages** : EFFECT (le Backwash habituel) et STUDIO (pleine fenêtre), au choix en haut à gauche.
- **Mode SWELL** dans le studio : l'effet de Backwash rendu en WAV sur un mot.
- **EXPORT ALL / FX ONLY** : avec ou sans le son d'origine, même longueur.
- CHAIN retiré.
- **Types d'effets** : REVERB (HALL, ROOM, PLATE, SHIMMER, DARK), ECHO (PING, MONO, TAPE), DRIVE (WARM, FUZZ, TAPE).
- **Aide intégrée** : une ligne explique le réglage survolé, et le bouton « ? » ouvre le guide complet.
- **Un seul export WAV** : la puce WAV de gauche disparaît, tout passe par le studio.
- GRAB marche aussi après avoir arrêté la lecture, et refuse les mesures où la lecture a sauté (boucle, déplacement).
- **FX en bas de chaque page** : plus d'onglet FX dans le studio, le bandeau d'effets est sous les réglages de chaque mode (RISER, STUTTER, THROW, SWELL).
- **FX sur la page EFFECT, en direct** : les mêmes effets (PITCH, FILTER, PHONE, DRIVE, LO-FI, ECHO, REVERB, RAMP et leurs types) s'appliquent au souffle en temps réel, sous les presets ; ton son d'origine n'est jamais touché. ON HIT pour garder les traînes après le coup, RESET. Gardés dans la session, et repris par le mode SWELL du studio.
- **5 presets avec FX** sur la page EFFECT : Tape Dub (écho de bande, drive, lo-fi), Heaven Rise (reverb shimmer qui monte), Phone Call (téléphone, écho mono), Dark Dive (une octave en dessous, reverb sombre), Fuzz Slam (fuzz, petite pièce). Choisir un preset règle aussi les FX (les anciens presets les remettent à zéro) ; une session rouverte garde les FX tels que tu les avais laissés.
- **Page STUDIO = effet en direct coupé** : tant que la page STUDIO est choisie, les souffles de la page EFFECT (et leurs FX) ne jouent plus (fondu de 20 ms), même fenêtre fermée ou cachée par le DAW ; tu entends ton son tel quel, pour GRAB, REC et PLAY. Ils reviennent quand tu repasses sur la page EFFECT. Une session enregistrée sur STUDIO se rouvre ainsi.
- **REC** (à côté de GRAB) : enregistre ce qui entre à partir de la prochaine barre de mesure ; **STOP** quand tu veux, et ce qui est enregistré devient la prise (en mesures entières, la dernière complétée de silence ; 8 mesures au plus). Arrêter la lecture ou boucler garde aussi ce qui est fait.
- **Formes d'onde en couleur** : dans le studio, la capture et l'aperçu ont des dégradés, un reflet et un halo ; le souffle de l'aperçu passe du bleu au corail jusqu'au DROP, l'atterrissage est crème et or, la traîne de THROW vire au violet.
- **En anglais** : les aides au survol, les messages et le guide « ? » sont en anglais quand le Mac n'est pas en français.
- La prise et les réglages sont gardés dans la session, et le DAW sait que la session a changé.

## 0.1.12 — 2026-12-01 (toute la suite, onze plugins)
Une révision de chaque plugin : corrections, interface plus simple, nouveautés. Le son des presets existants ne change pas, sauf là où c'est dit.

**Toute la suite**
- Les bulles d'aide s'affichent enfin (elles n'apparaissaient dans aucun plugin).
- Animations à la même vitesse quel que soit l'écran (60, 120, 144 Hz…) ; les mascottes se redessinent au plus 30 fois par seconde, interface plus légère.
- Nouvelle option **Reduce animations** (clic droit sur « made by LALZIN ») : mascottes plus calmes, 15 images/s, réglage commun à toute la suite.
- Windows : tous les plugins utilisent le moteur d'affichage qui corrigeait le scintillement de Daft Chunk.
- Menu et bulle de mise à jour en anglais (les accents s'affichaient mal) ; pastille « NEW x.y.z ». Fermer la fenêtre d'un plugin ne fige plus l'hôte pendant la vérification des mises à jour.
- Un plugin contourné (bypass) ne fait plus de petit creux quand un réglage qui change la latence est automatisé. Un état d'un autre plugin Groove Knobs n'est plus chargé par erreur.

**French Filter**
- **Devient aussi un outil de montée.** Six nouveaux presets (Soft Build, Festival Build, Barber Pole, Noise Wash, Snare Roll, Drop Ready) font monter un passage avec un seul knob : filtre qui monte, phaser qui semble monter sans fin, roulement qui accélère, souffle qui grandit, échos au tempo, réverb et image plus large. À gauche, chacun redescend (down-lifter). Les 16 presets existants ne changent pas.
- Option **TAIL** (coupée par défaut) : la réverb continue de sonner quand on ramène le knob au centre.
- Au survol du knob, la fréquence de coupure s'affiche en Hz. Le phaser suit la signature rythmique (3/4, 7/8…). L'hôte garde 8 s de queue : la réverb n'est plus coupée net à l'export.

**Boogie Trio**
- **La réverb sonne enfin en stéréo** (Lush Pad, Dream Hall, le knob SPACE) ; elle ne marchait qu'en mono.
- Plus de clic du trémolo, du gate ou du phaser quand une boucle repart ou que la lecture démarre (Disco Gate et Chop Shop à 100 % : fronts du gate un peu adoucis).
- Panneau MORE : bouton RESET, croix, fermeture d'un clic à côté, knobs grisés quand le gros knob est à 0. La vitesse du chorus peut se caler sur le tempo (RATE). Deux instances avec VINTAGE n'ont plus le même souffle. Queue de 6,5 s.

**Crackle**
- VOL agit aussi quand GRAIN est à 0. Chaque instance a sa propre poussière (deux pistes ne craquent plus en même temps) ; **NEW DUST** en tire une autre ; **LISTEN: NOISE ONLY** pour n'écouter que ce que Crackle ajoute.
- Plus de craquement isolé après avoir coupé VINYL ; CRUSH sonne pareil à toutes les fréquences d'échantillonnage ; re-choisir le preset en cours le remet à zéro ; boutons AUTO plus faciles à cliquer ; TYPE affiche XFMR.

**Backwash**
- Le WAV glissé n'a plus de « fantômes » sur une boucle très forte. Clic droit sur WAV : 1, 2 ou 4 mesures, souffles seuls ou avec la mesure, ouvrir le dossier ; HITS et SWELL dans le nom du fichier. La petite flèche à côté de WAV réécoute une nouvelle mesure (même avec LOCK). Puce grisée à 0 %, « FAILED » si l'export rate ; un simple clic ne lance plus d'export ; un glisser abandonné ne crée plus de fichier.
- Passer HITS sur 1 / 2 BARS (ou changer de mesure) ne joue plus la mémoire au ralenti, une octave en dessous.

**Pew Pew**
- ALL SOUND OFF coupe aussi la réverb et l'écho ; les rolls s'arrêtent avec le transport et suivent le tempo ; plus de clic quand beaucoup de notes arrivent d'un coup.
- MORE gagne **BEND** (amplitude du pitch bend) et **HUMAN** (répétitions d'un roll un peu désaccordées), un bouton RESET et un point sur « ⋯ » quand un réglage a bougé. Nouvelle puce **WAV** : glisse la dernière note jouée dans ton set ou un sampler.

**Slapper**
- Plus de notes bloquées en passant de POLY à MONO touches enfoncées ; plus de clic sur trois notes très rapprochées ; changer de preset garde BEND, OCTAVE et VEL.
- **Pédale de sustain** ; les touches sous si0 jouent des **notes mortes**.

**Sing It Back**
- Interface et noms des paramètres en anglais ; les anciennes sessions se rechargent à l'identique.
- **LISTEN** trouve la tonalité ; l'harmonie peut suivre les **notes MIDI tenues** (VST3 ; pas dans Logic) ; **SOLO** par voix, panneau VOICES plus lisible.
- RESPONSE « 1 bar » jusqu'à 8 s, sans saut quand on la change ; un chant stéréo ne dépasse plus le plafond ; deux bounces identiques donnent le même son.

**Head Spin**
- L'automation de SHAPE est exacte dans un export. **FOLLOW** fait tourner le son plus vite quand c'est fort ; **MONO SAFE** (clic sur le témoin mono) ; enregistrer et charger ses formes (clic droit sur CUSTOM ou le crayon) ; **CUSTOM** rétablit le mouvement du preset ; poignée de rotation visible.

**Ballroom**
- **FREEZE sur la face** : clic marche / arrêt, appui long = figé tant qu'on maintient ; sur du silence, il attend le prochain son. FREEZE n'est plus perdu quand on change de mode, de taille ou de preset.
- **PREDELAY** synchronisable au tempo (1/64 à 1/8) ; option **TAIL ON BYPASS** (la queue sonne après le bypass).
- L'automation de SPACE est exacte dans un export ; un preset ne passe plus par les valeurs par défaut ; deux bounces identiques donnent le même son ; zones de clic de CUSTOM et ROOM plus grandes.

**Kick Lock (+ Kick Lock Send)**
- Un voyant clignote à chaque kick reçu ; le nom du Kick Lock Send suivi s'affiche dans LINK ; la latence s'affiche sous PRECISE / LIVE ; les bulles disent pourquoi PRECISE ou PRECISION sont grisés.
- Reset ne touche plus à TRIGGER ni à LINK, et propose « Undo reset » pendant 10 s. Clic droit sur la courbe : **Save curve… / Load curve…**
- L'oscilloscope ne se redessine plus en continu quand rien ne bouge et suit un changement de fréquence d'échantillonnage. Plus de plantage quand la fréquence d'échantillonnage change (Windows). Le lien ne se coupe plus si l'heure du système change. **Mettre à jour Kick Lock et Kick Lock Send ensemble** (le lien a changé de format).

**Daft Chunk**
- Les versions de test wav1 à wav3 : WAV compressés (µ-law, A-law, ADPCM, MP3 dans un WAV) ; glisser une boucle en entier avec un seul choix DRAG AS ; une session rouvre toujours le bon sample (copie dans Musique/Daft Chunk/Samples) ; Windows : tête de lecture seule redessinée, 30 fois par seconde.
- Une session dont le sample a disparu ne joue plus le sample chargé avant ; un clic sur le message permet de le retrouver (**Locate…**) en gardant boucles et coupes. Clic sur le nom du fichier : **Collect sample…** (une copie du sample où tu veux, pour envoyer la session).
- L'export ou le gel d'une piste juste après un chargement ou un changement de tempo rend bien le sample calé au tempo.

## Daft Chunk 0.1.11-wav3 — 2026-12-01 (version de test)
- **Une session rouvre toujours le bon sample.** Un abonné rouvrait une session FL Studio avec un autre sample que celui importé : Daft Chunk ne gardait que le chemin du fichier, et rechargeait ce qui s'y trouvait à la réouverture (un fichier temporaire réutilisé par le logiciel, une nouvelle prise enregistrée sous le même nom, un fichier remplacé). Daft Chunk garde maintenant une copie de chaque sample chargé dans **Musique/Daft Chunk/Samples**, nommée d'après son contenu, et la session rouvre cette copie. Si la copie a été supprimée et que le fichier d'origine a changé, Daft Chunk le dit (« This file changed since the session was saved »). Les sessions plus anciennes se rouvrent comme avant, puis gardent leur copie.
- Contient aussi wav1 et wav2 (ci-dessous).

## Daft Chunk 0.1.11-wav2 — 2026-11-29 (version de test)
- **Glisser une boucle, plus simple.** Toute la carte d'une boucle se glisse dans Ableton (sauf ses boutons lecture, étoile et croix). Les trois petits boutons WAV / MIDI / KIT répétés sur chaque carte sont remplacés par un seul choix, **DRAG AS** (WAV, MIDI ou KIT) à gauche des boucles, gardé avec le set ; WAV par défaut. Sous la souris, la carte s'éclaire et indique ce qu'elle donne (« WAV ↗ »). La miniature des pas est plus grande. Un clic sur une carte la sélectionne toujours (page SEQUENCE).
- Contient aussi wav1 (ci-dessous).

## Daft Chunk 0.1.11-wav1 — 2026-11-29 (version de test)
- **Les WAV compressés se chargent** : µ-law, A-law, ADPCM (IMA et Microsoft) et MP3 dans un WAV, fréquents dans les packs de samples et les sons de vieilles boîtes à rythmes. Sous Windows, Daft Chunk disait « Unknown format » ; sur Mac, Core Audio les lisait déjà. Ils sont maintenant décodés par Daft Chunk lui-même, à l'identique de ffmpeg.
- **Windows : contre le scintillement.** La forme d'onde n'est plus redessinée en entier à chaque image de l'écran pendant la lecture : seule la bande de la tête de lecture l'est, 30 fois par seconde au plus. Daft Chunk utilise le moteur d'affichage logiciel de JUCE au lieu de Direct2D. À confirmer sur Windows.

## Kick Lock — correctif (non publié) — 2026-11-28
- **Kick Lock ne plante plus quand la fréquence d'échantillonnage change.** Après un passage à une fréquence plus haute (96, 192 ou 384 kHz) puis un retour plus bas, l'oscilloscope écrivait hors de sa mémoire. Sur Windows, Kick Lock plantait (trouvé par le validateur officiel de Steinberg et pluginval, 17 plantages sur 20). Sur Mac, la mémoire était corrompue sans plantage visible. Le son ne change pas.
- La CI valide désormais les 12 VST3 sur Windows (validateur Steinberg + pluginval niveau 10) à chaque push.

## Backwash 0.1.11-bounce2 — 2026-11-25 (version de test)
- **Backwash : glisse les souffles dans ton set, puis zéro latence.** Dès que Backwash a entendu une mesure, la nouvelle puce **WAV** (sous LIVE / LOCK) devient **DRAG** : glisse-la dans Ableton et tu obtiens les souffles seuls de cette mesure, en WAV d'une mesure, avec les réglages en cours. Pose-le sur une piste, sur une barre de mesure, en boucle : tu peux retirer Backwash. Fichiers dans Musique/Backwash.
- (bounce1, même jour : il fallait déposer un fichier sur Backwash pour le récupérer avec ses souffles ; remplacé.)

## 0.1.11 — 2026-11-19 (toute la suite, onze plugins)
- **Kick Lock : PRECISE passe de ~360 ms à ~50 ms de latence.** Kick Lock voit les 25 premières ms après chaque kick et prédit la suite de la basse (jusqu'à 300 ms) pour choisir la rotation ; la rotation arrive juste après le kick, pendant que le ducking tient le sub bas. Son analyse part de la basse elle-même et tourne la phase avec un filtre plus court. Sur tes fichiers de test, le résultat reste à 2 % de l'ancien PRECISE ; une note tenue, une mélodie legato ou un kick long, pareil. LIVE reste à 32 ms.
- **PRECISION** (sous PRECISE) : choisis la latence de PRECISE, 35, 50 (par défaut), 65 ou 340 ms. À 65 ms la rotation est en place avant le kick ; à 340 ms Kick Lock voit toute la collision.
- Les autres plugins passent en 0.1.11 sans changement de son (le cadre commun donne maintenant les menus au moteur avant les interrupteurs).
- Visuels du site : ceux de Kick Lock (le sélecteur PRECISION), la bannière et l'image de partage de la suite.
- Versions de test de Kick Lock : 0.1.10-latency1 (~160 ms), latency2 (~100 ms), latency3 (PRECISION), latency4 (~65 ms), latency5 (~50 ms).

## 0.1.10 — 2026-11-13 (toute la suite, onze plugins)
- **Daft Chunk** entre dans la suite : le découpeur de samples qui crée tes boucles, en instrument. Il trouve le tempo, le premier temps, la tonalité et les attaques, et découpe le sample en tranches jouables en MIDI. LOOP CREATOR invente des boucles dans six styles, de ORDER à WILD, calées sur le tempo d'Ableton, à glisser dans Ableton en WAV, MIDI ou KIT. Effets SWEEP, PHASER, FLANGER, PUMP, CRUSH. 10 presets. Chunky le robot en mascotte. (Le détail de son développement est dans les versions de test ci-dessous.)
- L'installateur de la suite (macOS et Windows) contient les onze plugins. Les autres plugins passent en 0.1.10 sans changement de son.
- Visuels du site : ceux de Daft Chunk, et la bannière et l'image de partage de la suite refaites avec onze fenêtres (Head Spin et Daft Chunk, les deux fenêtres larges, au premier plan).

## Daft Chunk 0.1.0-test11 — 2026-11-13 (version de test, hors suite)
- Étape 1 de **Daft Chunk**, l'instrument qui découpe un sample. Glisse un WAV, AIFF, FLAC ou MP3 (60 s au plus) : il trouve le tempo (÷2, ×2, TAP, ou tapé au clavier), le temps 1 (que tu peux déplacer), la tonalité et les attaques. Il découpe en TRANSITOIRES, GRILLE (1/4, 1/8, 1/16) ou MIXTE, chaque tranche colorée selon son type (KICK, SNARE, HAT, VOIX, TONAL, BRUIT). Tu peux déplacer, ajouter ou retirer les coupes à la souris ; un clic sur une tranche la fait entendre, et les tranches se jouent en MIDI à partir de Do1. Le son se règle sur deux pages. **SON** (automatisable) : ATTACK, DECAY, SUSTAIN, RELEASE, PITCH, FILTER, RESO, VEL, VOLUME, COUPE ou POLY (16 voix), ONE SHOT ou GATE. **TRANCHE**, pour la tranche cliquée : pitch, gain, filtre, début et fin fins, INVERSER, et l'application à toutes les tranches. **SYNC** : les tranches suivent le tempo d'Ableton, en TEMPO (même hauteur), en VINYLE (la hauteur suit) ou en LIBRE. **Le générateur** : LOOP CREATOR crée une boucle de 1, 2 ou 4 mesures selon CHOP (de l'ordre d'origine à la découpe sauvage) et le style (FILTER TOUCH, DISCO LOOP, VOCAL CHOP, STUTTER HOUSE, REVERSE PARTY, PITCH PARTY), jouée tout de suite au tempo d'Ableton, avec du SWING. ENCORE en fait 4 variantes proches. Il y a 8 emplacements avec étoile et croix, une page SÉQUENCE pour corriger les pas à la main, un VERROU par tranche, et ANNULER / RÉTABLIR. La même graine redonne la même boucle. **Vers Ableton** : chaque idée se glisse en **WAV** (la boucle au tempo, N mesures exactes), en **MIDI** (les notes qui la rejouent) ou en **KIT** (les tranches, pour un Drum Rack) ; les fichiers vont dans Musique/Daft Chunk. **MIDI CAPTURE** envoie les notes de l'idée en sortie MIDI. **Les effets** (page FX) : SWEEP, le filtre qui s'ouvre sur 4, 8 ou 16 mesures ; PUMP, qui pompe sur les temps ; CRUSH et MIX. **Les 10 presets** : One More Chop, Disco Loop, Vocal Chop, Stutter House, Reverse Party, Pitch Party, MPC Mode, Chunky Funk, Robot Glitch et Filter Sunrise ; chacun crée tout de suite une boucle dans son style. Chunky allume un bloc à chaque tranche jouée. L'interface passe en anglais. **LENGTH** (AUTO, 1, 2 ou 4 mesures). **FILTER** passe-bas à gauche, passe-haut à droite. Le PLAY d'Ableton arrête la boucle jouée dans le plugin. **CHOP agit en direct** : tourner ORDER → WILD transforme l'idée qui joue (même graine, même style). **Le zoom** sur la forme d'onde (molette, pincement, barre d'aperçu) permet de caler les coupes jusqu'à l'échantillon. **LOOP CREATOR ne refait plus la même boucle** : il essaie plusieurs graines et garde celle qui ressemble le moins aux boucles déjà présentes (et aux 16 dernières). DISCO LOOP varie un peu chacune de ses mesures, pas seulement la dernière, et FILTER TOUCH ne répète plus une tranche seule sur chaque temps. Le CHOP des presets les plus sages est remonté (One More Chop et Filter Sunrise 0,35, Disco Loop 0,3, MPC Mode 0,25) et CHOP vaut 0,35 par défaut. **PHASER et FLANGER** (page FX) : le phaser fait balayer ses creux de 150 Hz à 4,5 kHz, le flanger produit l'effet « jet » avec du retour ; leur cycle (**RATE**) dure 1, 2, 4 ou 8 mesures, calé sur les mesures d'Ableton. Chunky Funk a du phaser, Robot Glitch du flanger. Le bouton lecture des boucles est redessiné : rond, avec un triangle et un carré stop bien proportionnés.

## 0.1.9 — 2026-11-05 (toute la suite, dix plugins)
- **Ballroom** entre dans la suite : la réverbe qui fait de la place à ta musique. SPACE va du sec (0 % : aucune réverbe) au mouillé (100 % : la réverbe seule, au niveau du son d'origine). Sept salles (Studio, Club, Ballroom, Plate, Mirror, Space, Gate) ; early et late réglables séparément ; FREEZE. **CLEAR** : la queue s'efface bande par bande là où la musique joue et revient dans les silences. CUSTOM d'un clic pour retrouver la salle du preset. 22 presets. Mira la boule disco en mascotte.
- La 0.1.8 (Head Spin) n'a pas été publiée : la 0.1.9 l'inclut. L'installateur de la suite (macOS et Windows) contient les dix plugins. Les autres plugins passent en 0.1.9 sans changement de son.
- macOS : les installateurs sont environ 30 % plus légers (la suite passe de 323 à 232 Mo). Les images des mascottes sont désormais stockées une seule fois dans chaque plugin au lieu de deux. Le son et l'apparence ne changent pas.
- Visuels du site : la bannière et l'image de partage de la suite sont refaites. Les neuf fenêtres en portrait forment un arc, et Head Spin (fenêtre large) est au premier plan, éclairé aux couleurs de chaque plugin.

## Ballroom 0.1.0-test1…test4 — 2026-11-05 (versions de test, hors suite)
- Le FDN à 8 lignes (RT60 par bande), les early, DEPTH, les six modes, FREEZE. Mira et ses scintillements. SPACE devient un vrai dry/wet avec le wet au niveau du dry. Diffusion dans la boucle, mode Gate, CLEAR, CUSTOM cliquable, 22 presets.

## 0.1.8 — 2026-11-04 (toute la suite, neuf plugins)
- **Head Spin** entre dans la suite : le son tourne autour de ta tête, vue de dessus, sur une forme (six formes et le dessin libre au crayon, morphing, étirer / tourner à la souris), calé sur le tempo ou en Hz ; modèle de tête pour les enceintes ou le casque (binaural), 3D, GROOVE, RELANCE ; 7 presets ; Kiko le b-boy en mascotte. L'installateur de la suite (macOS et Windows) contient les neuf plugins. Les autres plugins passent en 0.1.8 sans changement de son.

## Head Spin 0.1.0-test1…test4 — 2026-11-04 (versions de test, hors suite)
- Le moteur de trajectoire (abscisse curviligne : vitesse constante), le mode Enceintes d'après le modèle de tête sphérique (Woodworth, ombre Brown-Duda par oreille, pavillon, distance, Doppler), les six formes et leur morphing, Sync calé sur la mesure, GROOVE, RELANCE ; l'interface façon Kick Lock avec Kiko ; la forme libre (crayon) ; le knob 3D.

## 0.1.7 — 2026-10-23 (toute la suite, huit plugins)
- **Crackle** entre dans la suite : le grain lo-fi en un knob (voir les versions de test ci-dessous). L'installateur de la suite (macOS et Windows) contient les huit plugins.
- **French Filter** : 7 presets de plus (16) — Clean Cut (le filtre DJ propre), Sub Diver, Dub Wash, Stereo Swirl, Hard Pump, Crunch Loop, Laser Riser.
- **Kick Lock** : la S-curve et MIX 100 % par défaut.
- **Boogie Trio** : « ⋯ » (en bas à droite) ouvre MORE — VOICES (RATE, DEPTH, VIBRATO, DRIFT), COLOUR (TONE, LOW CUT, FEEDBACK, SPACE), MOTION (TREMOLO, PHASER, MIX, WIDTH) ; réglages neutres par défaut (le son d'avant). 7 presets de plus (15) : Tape Flutter, Leslie Spin, Glass Flanger, Autopan Groove, Dream Hall, Chop Shop, Dark Ensemble.
- **Pew Pew** : « ⋯ » (à gauche, au-dessus de ROOM) ouvre MORE — WAVE (PRESET, SINE, TRI, SQUARE, FM, METAL), TOM (TUNE, DECAY, GLIDE, DETUNE), COLOUR (DRIVE, CLICK, NOISE : le souffle d'une caisse claire Simmons, TONE), FX (WOBBLE : le vibrato soucoupe volante, SPACE, FEEDBACK, WIDTH), PLAY (VEL, KEY TRACK, et le roulement : HITS, RUSH) ; réglages neutres par défaut (le son d'avant). Pitch bend (±2 demi-tons, sur les notes qui sonnent) et molette (pousse PEW vers 100 % pour les coups suivants). 8 presets de plus (18) : Simmons Tom, 8-bit Coin, UFO Wobble, Disco Snare Zap, Zap Burst, Metal Ping, Reverse Riser, Dub Siren, tous au même volume.
- La mascotte de chaque plugin en icône de son application (macOS, Windows) et de ses installateurs Windows.
- **Sing It Back** : les notes en lettres (C D E…) ou en solfège (Do Ré Mi…), au choix dans le menu de la tonalité.
- **Slapper** : FUNK répond tout de suite, y compris sur les notes qui sonnent déjà (avant : l'ancien réglage restait un instant) ; Pluck ne bouge plus qu'avec FUNK ; plus de notes oubliées en MIDI (une touche rejouée avant d'être relâchée est toujours jouée) ; « ⋯ » (sous MONO / POLY) ouvre SLIDE (le portamento, coupé par défaut : chaque note est pincée), GHOST (le seuil des ghost notes), HUMAN, VEL (la sensibilité à la vélocité), PICK, STRING, BODY, RELEASE, SUB, BEND (l'ampleur du pitch bend), OCTAVE.

## Crackle 0.1.0-test5 — 2026-10-23 (version de test, hors suite)
- GRAIN a une face en pixels tramés (lilas qui se dissout dans le sombre), le capuchon du knob par-dessus.

## Crackle 0.1.0-test4 — 2026-10-23 (version de test, hors suite)
- Hiss ne bouge plus qu'avec GRAIN (sa pose, ses bobines, son double pixellisé en haut de course).
- Bruits subtils (souffle, statique, fond du vinyle nettement plus bas) ; chaque preset règle son NOISE ; plusieurs presets avec le vinyle sans souffle.
- 12 presets bien distincts (nouveaux : Dust Only, Fold Fuzz).

## Crackle 0.1.0-test2 — 2026-10-23 (version de test, hors suite)
- Hiss vivant : les bobines tournent (plus vite avec le wow et GRAIN) et s’arrêtent net sur une coupure ; de la poussière s’envole sur les craquements ; un double pixellisé de lui clignote derrière quand CRUSH mord. L'anneau de GRAIN brille avec le bruit ajouté.

## Crackle 0.1.0-test1 — 2026-10-23 (version de test, hors suite)
- **Crackle** (nouveau, en test) : le grain lo-fi en un knob, GRAIN — vinyle (craquements naturels), cassette (wow, flutter, souffle, coupures), saturation (six types façon RC-20, FOCUS), radio, bitcrush. Chaque effet a son knob (AUTO : il suit GRAIN tant qu'on ne le touche pas), NOISE règle le niveau des bruits, MIX, VOL. 10 presets au volume de l'entrée. Hiss la cassette en mascotte.

## 0.1.6 — 2026-10-22 (toute la suite, sept plugins)
- **Slapper** entre dans la suite (validé par Alan : « ça marche bien ») : la basse funk en un knob, instrument MIDI — corde modélisée (doigt, slap, pop, ghost notes, glissés) et trois moteurs synthé (ANALOG, FM, PULSE), 24 presets au même volume, MONO / POLY, Pluck en mascotte. Voir les versions de test ci-dessous.
- L'installateur de la suite (macOS et Windows) contient les sept plugins. Les autres plugins passent en 0.1.6 sans changement de son.

## Slapper 0.1.0-test3 — 2026-10-22 (version de test, hors suite)
- **Même volume pour tous les presets**, quel que soit le moteur (calibré, ±0,4 dB) ; les synthés ne sonnent plus plus gros ni plus graves que la corde : BODY renforce la fondamentale de la note au lieu d'ajouter l'octave en dessous.
- **24 presets** : nouveaux Acid Funk, Velvet Sub, Square Strut (ANALOG), Bell Bottom, Wood Block (FM), Roller Disco, Night Drive, Hot Wire (PULSE).

## Slapper 0.1.0-test2 — 2026-10-22 (version de test, hors suite)
- **Plus de grésillement** quand on tourne un réglage (TONE, FUNK surtout) pendant qu'une note sonne.
- **ENGINE** : STRING (la basse modélisée), **ANALOG** (basse mono-synthé, filtre résonant), **FM** (basse FM des années 80), **PULSE** (basse boogie / disco de polysynthé). Chaque preset choisit le sien ; sélecteur à gauche de Pluck.
- **16 presets** sur les quatre moteurs (nouveaux : Mothership, Rubber Band, Floor Pedal, Solid FM, FM Slap, Glass Bass, Boogie Pulse, Mirrorball).
- Interface : en anglais, façon Pew Pew (FUNK au centre ; ATTACK, MUTE, DRIVE, TONE, VOL ; MONO | POLY).

## Slapper 0.1.0-test1 — 2026-10-22 (version de test, hors suite)
- **Slapper** (nouveau, en test) : une basse funk modélisée — une corde (une résonance par harmonique, chacune son amortissement : des aigus qui meurent vite, une fondamentale qui tient), trois attaques mélangées par ATTACK (doigt, slap du pouce avec son rebond, pop), la corde qui tape les frettes (le clac), un micro de P-bass, un sub calé sur la fondamentale, un ampli (saturation suréchantillonnée, baffle modal). FUNK, de la basse ronde au slap agressif. MONO (glissés legato, ghost notes) / POLY 6 cordes, HUMAIN, pitch bend. 12 presets. Pluck la basse en mascotte.

## 0.1.5 — 2026-10-22 (toute la suite, six plugins)
- Toute la suite en 0.1.5 (la 0.1.3 n'était jamais sortie) : **Kick Lock** + Kick Lock Send (voir Kick Lock 0.1.5 et 0.1.4 ci-dessous), **Sing It Back** en chœur (voir 0.1.3), la pastille de valeur du grand knob à la largeur de son texte. L'installateur de la suite (macOS et Windows) contient les six plugins, Kick Lock avec Kick Lock Send.

## Kick Lock 0.1.5 — 2026-10-22 (Kick Lock seul) : PRECISE, en phase là où le kick et le sub se rencontrent
- **L'oscilloscope** montre tout le signal de la piste quand il n'y a pas d'analyse de phase (PHASE éteint, pas de basse, pas de kick entendu : un sidechain simple) ; le sub sinon. L'en-tête le dit (« sub » / « full signal »).
- **PRECISE par défaut** (Alan : « le résultat est vraiment satisfaisant ») ; le choix LIVE / PRECISE prend la place de MODE, sous LOCK (Hold / Transition retiré : tout est en Hold ; le paramètre reste pour les anciennes sessions). En PRECISE avec LOCK, la jauge montre la **correction** faite à chaque kick (« CORRECTION ON KICK » ; l'écart restant est nul par construction) et l'oscilloscope le bas de la basse tourné, tel qu'on l'entend.
- **LIVE / PRECISE** (nouveau, sous LOCK) : PRECISE ne détecte aucune note. Il tourne le bas de la basse (sous SUB CUT, filtre raide) avec sa transformée de Hilbert — la même bande tournée de 90°, quoi qu'elle contienne : legato, glissés, saw — et choisit la rotation sur la collision elle-même, vue à l'avance : le kick (celui du sidechain, ou le dernier de Kick Lock Send) contre le sub qui revient, pondéré par la courbe, sur toute la queue du kick (300 ms au plus). Latence ~360 ms (compensée par le DAW : pour le mixage) ; moins de CPU que LIVE ; aucun clic. LIVE (32 ms) reste le mode par défaut, pour jouer.
- La collision se juge sur toute la queue du kick (jusqu'au kick suivant, 300 ms au plus), plus seulement pendant la release : après elle le sub est revenu en entier alors que le kick sonne encore.
- **PHASE** (nouveau bouton, au-dessus de LOCK) : l'analyse de phase oui / non. Éteinte, Kick Lock est un sidechain simple (LOCK grisé, pas de calcul de phase). Elle s'éteint aussi d'elle-même — statut « DUCKING » — quand aucun kick n'est entendu (Auto ou Beat sur le tempo seul, sans Kick Lock Send ni sidechain) et quand la piste n'a pas de basse (rien sous SUB CUT : un pad, un synthé sidechainé).
- **Hold sur une mélodie de basse** : une nouvelle note qu'on ne peut pas mesurer n'hérite plus de la correction de la note d'avant (elle reste telle quelle) ; la stabilité se juge sur la phase de la fondamentale, plus sur la forme d'onde (un filtre qui se referme pendant la note la faisait juger instable) ; une note qui démarre sur le kick est mesurée et calée aussi (un oscillateur libre n'y est pas en phase). Kick Lock attend jusqu'à 25 ms après le kick (le sub y est baissé) pour mesurer une nouvelle note.
- **Clics et CPU** (Alan : « des clics sur le CPU et au rendu ») : deux causes. (1) Un pic de calcul à chaque kick (l'analyse dans un seul échantillon : jusqu'à 23 ms de calcul dans un bloc de 10,7 ms) — l'analyse coûte maintenant ~25 fois moins (pire bloc ~0,65 ms en blocs de 128, ~1 ms en 512). (2) Un vrai saut dans le son (donc au rendu aussi) : le suivi de la fondamentale changeait de hauteur pendant qu'une rotation était appliquée — il ne change plus qu'avec la rotation à 0 (elle y revient en 5 ms, puis repart). Sur une mélodie de sub legato, le son ne contient plus rien au-dessus de la basse elle-même (170 fois trop avant).
- **Valeur du grand knob** : la pastille s'élargit avec son texte (French Filter aussi, à sa prochaine version : « HP 100 % » finissait en « … ») ; Kick Lock Send affiche « P 35 % » / « S 35 % » (PUNCH / SOFT restent écrits sous le knob).
- **MONO BELOW** (nouveau, sous Phaze, à la place de l'onde « SUB » qui n'apprenait rien — Alan) : Off / 60 / 80 / 100 / 120 / 150 / 200 Hz. Le bas de la basse passe en mono sous la fréquence choisie (entièrement dessous, en douceur jusqu'à ~180 Hz au-dessus), sans déphasage (filtre à phase linéaire, dans la latence existante) ; la stéréo des aigus intacte ; Off = la basse au bit près. La barre du bas mesurait déjà la perte en mono : ce réglage la corrige.
- **La cible du LOCK** (Alan : « c'est au niveau de la collision des deux que c'est important ») : le sub n'est plus calé sur une phase fixe au début du kick, mais **en phase avec le kick là où le sub revient sous la courbe de ducking** (un kick n'est pas une sinusoïde : sa hauteur tombe, sa phase bouge). Kick Lock prend la forme du dernier kick (sidechain ou Kick Lock Send), la pondère par la courbe, et vise sa phase à la fréquence de la note. Mesuré : kick + sub additionnés sur la release jusqu'à +35 % d'énergie par rapport à l'ancienne cible, au niveau du meilleur réglage possible. TARGET devient un décalage par rapport à cette cible (0 = en phase). La barre du bas affiche « kick at collision ».
- **Mélodies legato** (Alan : « phase on kick à +30 à 80° », Hold qui n'arrive pas à 0) : une note qui change sans silence, sur le kick ou juste avant, est reconnue (la hauteur se mesure sur la note entendue après le kick — Kick Lock attend jusqu'à 20 ms pendant que le sub est baissé —, la fondamentale est ré-extraite) : < 5° au lieu de 30–170°.

## Kick Lock 0.1.4 — 2026-10-21 (Kick Lock seul) : le même verrouillage à chaque fois
- **LOCK identique pour une note identique** (Alan : « parfois le recalage est parfait, mais pour la même note ... un résultat différent ») : la phase est mesurée sur le cycle de la basse qui suit le kick (Kick Lock l'entend en avance), plus sur les cycles d'avant. Même note, même attaque : la même correction à chaque kick, à moins de 3° près, que la note démarre 120 ms avant le kick, dessus ou juste après. Latence 16 → ~32 ms (Live la compense).
- **Basses riches en harmoniques (saw)** : la hauteur, la phase et la stabilité se mesurent sur le bas du spectre de la basse seulement (filtré sans déphasage), la correction s'applique à la basse entière ; plus de « 3e harmonique prise pour la note », plus de UNSTABLE dû aux harmoniques. L'oscilloscope montre la fondamentale de la basse telle qu'on l'entend (une sinusoïde nette face au kick).
- Windows : compilation réparée (`near`, une macro de windows.h).
- **Dans une loop** (Alan, dans Live : « à la reprise de la loop le plugin oublie le link ») : les kicks de Kick Lock Send sont replacés sur le bon passage de la loop, même quand la piste du kick et celle de la basse ne reprennent pas au même bloc ; plus aucun kick perdu après une reprise.
- **Une mélodie de sub** (une note différente avant chaque kick) : chaque note verrouillée à ~1° près, qu'elle démarre 120 ms ou 10 ms avant le kick (avant : jusqu'à 170° d'erreur pour une note démarrée 10 à 60 ms avant le kick — la hauteur de la note d'avant était utilisée). Une note qui démarre sur le kick ou après est laissée telle quelle (pas de clic).

## 0.1.3 — 2026-10-21 (six plugins)
- **Kick Lock** (nouveau) : sur la basse, le ducking de sidechain (courbe éditable façon LFOTool sur l'oscilloscope, préréglages Exponential / Linear / S-curve / Bounce, RELEASE au tempo, DEPTH) et **LOCK** : la phase de la fondamentale de la basse est tournée pour repartir en phase avec chaque kick (erreur < 2° mesurée de 40 à 110 Hz), sans toucher au reste de la basse ; MODE Hold / Transition ; TARGET, OFFSET, SUB CUT, WAVE START expliqués à l'écran. TRIGGER Auto / Link / Beat / Sidechain. Latence 16 ms (plus avec un gros buffer et Kick Lock Send).
- **Kick Lock Send** (nouveau, livré avec Kick Lock) : sur la piste du kick, il envoie ses kicks à Kick Lock sans aucun routage (LINK 0 à 10, plusieurs Kick Lock par Send) et sa forme d'onde pour l'oscilloscope ; transient shaper PUNCH / SUSTAIN, SENS.
- **Sing It Back** : un chœur plutôt qu'un harmoniseur — HARMONY « Unisson » par défaut (tout le monde chante la mélodie, dans le registre du chanteur ; tierces / quintes au choix) ; plus de grésillement (marques d'analyse alignées par corrélation : 12 à 15 dB de bruit en moins entre les harmoniques sur une voix aiguë) ; consonnes discrètes dans la foule et gardées par la voix principale ; un timbre par voix.
- Installateurs : Kick Lock (+ Send) dans la suite macOS et Windows.
- Kick Lock, avant la sortie : basses graves (~44 Hz) et basses en notes courtes reconnues (plus de « UNSTABLE » permanent), pas de clic au début des notes, premier temps à la lecture, une seule détection par kick, kick et basse chacun à son échelle dans l'oscilloscope.

## 0.1.2 — 2026-10-20 (les cinq plugins)
- **Vérification des mises à jour** : une fois par jour, chaque plugin lit `lalzin.com/plugins/versions.json` et affiche un badge « MAJ x.y.z » s'il existe une version plus récente (clic = page de téléchargement ; rien n'est installé automatiquement). Clic droit sur « made by LALZIN » pour la désactiver ou vérifier tout de suite.
- **macOS** : installateurs signés (Developer ID) et notarisés par Apple, plugins et application notarisés eux aussi.
- **Numéro de version** partout : noms des installateurs, paquets, plugins (VST3 / AU / application), installateurs Windows ; un tag de release qui ne correspond pas aux versions des plugins est refusé par le build.
- **Sing It Back** : panneau VOIX (partie, niveau, pan, timbre de chaque voix), foule plus naturelle (voir plus bas).
- **Pew Pew** : MODE SOLO / MULTI.
- **Installateur de la suite** : `GrooveKnobs-0.1.2` (macOS signé et notarisé, Windows) — les cinq plugins en une fois, chacun décochable.

## [Unreleased] — Sing It Back 0.1.0 (nouveau)
- Panneau **VOIX** façon harmoniseur : partie, niveau, pan et timbre de chacune des 12 voix (48 paramètres automatisables), voyants d'activité, réinitialisation.
- Plus naturel : contour de hauteur lissé (plus d'escalier « auto-tune »), jitter / shimmer par voix, harmonie qui glisse en ~90 ms, vibrato qui dérive, voix à l'octave basse en retrait ; la hauteur du chanteur est gardée (plus d'auto-tune involontaire), consonnes doublées au lieu de coupées, gestes humains (scoops, vibrato tardif).
- Plus de grésillement (grains allongés en descendant, plafond de sortie à anticipation, grains jamais tronqués) ; interface allégée (fond en cache, Sugar à 30 i/s) ; knob **VOL** ; foule plus présente à 100 %.
- Une foule qui chante avec la voix : knob CROWD (SOLO → CROWD, 25 % par défaut), jusqu'à 12 voix dans le ton et la gamme (6 gammes, SNAP, harmonies Auto / octaves / tierces / quintes / quartes), la voix d'origine intacte jusqu'à 40 % puis en retrait (−10 dB à 100 %).
- Détection YIN, pitch shift TD-PSOLA maison (juste à ±2 cents, formants gardés, latence 21,3 ms à 48 kHz) — Signalsmith Stretch évaluée puis écartée (15 à 25 cents trop haut à cette latence).
- Anti-robotique : retards, désaccord, vibratos, niveaux, panoramique et envois propres à chaque voix, décrochages (DROPS), porte de voisement ; reverb de la foule seule (Petite / Club / Stade).
- STYLE (Club, Gospel, Stade, Chorale, Enfants, Géants, Robots) et RÉPONSE (la foule renvoie la phrase 1/2 mesure ou 1 mesure plus tard, au tempo).
- UI « Stage » (orange / turquoise / prune) : barre de gamme (ton, gamme, SNAP, note chantée en solfège), sélecteurs STYLE / RÉPONSE / HARMONIE / VOIX, panneau « ⋯ » ; mascotte Sugar (33 poses) et sa foule dessinée, une silhouette par voix.
- 19 tests (`sib_tests`), `sib_render`, `sib_screenshots`, pluginval 10 et `auval -v aufx SItB Lalz` OK ; installateurs macOS (`make_installer_mac.sh SIB`) et Windows.

## [Unreleased] — Pew Pew : MODE SOLO / MULTI
- Nouveau bouton **MODE** en bas à droite : MULTI (défaut, 8 voix superposées comme avant) ou SOLO (un seul pew à la fois, chaque note coupe la précédente en 2 ms). Test 20.

## Installateurs Windows
- Corrigé : tous les installateurs utilisaient l'identifiant d'installation de French Filter (`AppId`) — installer Boogie Trio ou Backwash passait pour une mise à jour de French Filter. Chaque plugin a maintenant le sien ; Pew Pew et Sing It Back ajoutés (script, Inno Setup, CI).

## [Unreleased] — Pew Pew 0.1.0 (nouveau, premier instrument)
- SYNC avec les triolets (1/16 T, 1/8 T) ; petit knob **VOL** (−∞ … +6 dB) : un instrument n'a pas de signal sec à doser, il lui faut un niveau.
- Tom « pew » disco : 8 voix, glissement exponentiel ou régulier (le *disco lazer*), tenue, désaccord, saturation douce, clic laser ; ROOM (reverb) et ECHO (écho stéréo calé sur le tempo, SYNC) ; 5 presets, Laser Pew calé sur une référence d'Alan.
- UI « Mirror » : knob PEW en peau de tambour (anneaux indigo / or, bord cerise) qui se soulève avec le pitch, halo à chaque coup au-delà de 80 %, petits knobs ROOM / ECHO, sélecteur SYNC ; mascotte Tomi (19 poses, tambour vectoriel, ondes de ROOM, fantômes d'ECHO, sommeil en bypass).
- `gb_render` (rendu et analyse MIDI), 16 tests, pluginval 10 et auval OK.
- Chips UP (glissement qui monte), LONG (tenue et décroissance ×2), ROLL (roulement de doubles-croches au tempo) ; la vélocité règle la profondeur du glissement ; 5 presets de plus (Syndrum 76, Bubble Pop, Arcade Zap, Disco Cowbell, Siren Sweep), niveaux recalés ; tests 17-18.

## [Unreleased] — Backwash 0.1.0 (nouveau)
- Corrigé : en LIVE, seul le premier changement de SWELL s'appliquait (le fondu du convolueur, arrêté en LIVE, mettait les IR suivantes en attente pour toujours).
- HITS : nouvelle option « 1 2 3 4 » ; niveleur sur l'envoi (coups faibles jusqu'à +12 dB vers le plus fort) : ALL et BEAT 1 donnent enfin des souffles audibles devant les kicks. SWELL renommé en temps (1/4 BEAT … 2 BEATS, 1 BAR).
- Presets plus contrastés et 3 nouveaux (Reverse Echo, Stutter Suck, Dusty Tape) : texture d'échos inversés, rembobinage (hauteur qui monte jusqu'au coup), hachage rythmique, filtre résonant montant, panoramique, saturation, lo-fi.
- Installateurs : pages d'accueil macOS de Backwash et Boogie Trio corrigées (le texte de French Filter s'y était glissé) ; textes Backwash à jour (LIVE / LOCK, SWELL / HITS), note Windows idem.
- **Temps** : SWELL (longueur 1/16 → 1 mesure, ou celle du preset) et HITS (tous / temps 1 / 2 + 4 / dernier temps / 1er temps toutes les 2 mesures), dans les deux modes ; LIVE et LOCK activés par défaut, LOCK sur mémoire vide écoute d'abord une mesure complète.
- **LIVE** (zéro latence) et **LOCK** : mémoire de la dernière mesure, souffle rendu en arrière-plan (FFT) et lu à la position musicale ; mémoire conservée à l'arrêt et dans l'état du projet ; LOCK la fige. Commutation LIVE avec fondu de 10 ms et nouvelle latence annoncée à l'hôte.
- UI : vague sans marche à la crête ni coupure en haut (hauteur plafonnée en douceur), rouleau redessiné sans couture ; Swell garde une pose stable par zone (euphorique en permanence à 100 %), le rythme ne fait plus que l'effleurer.
- Reverb inversée en temps réel, calée sur le tempo, lookahead fixe de 2 s ; convolueur partitionné maison (`gk::PartitionedConvolver`) ; IR générées en arrière-plan avec fondu de 50 ms ; focus sur les attaques ; SHIMMER (octave haute) ; limiteur sur le wet seul.
- 5 presets (Snare Swell, Vocal Suck, Clap Rewind, Ghost Pad, Big Inhale), chips LONG et SHIMMER.
- UI « surf rétro » : knob aux bords ondulés dans les bleus de Swell, arc qui « respire » avant chaque coup, vague vectorielle qui suit le knob et le rythme, mascotte Swell (12 poses) qui inspire en même temps que le souffle.
- Tests `bw_tests` (null, alignement, latence, longueur, stabilité, clics, blocs, état, focus, données UI, CPU), `bw_render`, `bw_screenshots`.

## [Unreleased] — Boogie Trio 0.1.0 (nouveau)
- Chorus triple de string machine : 3 voix (Hermite), LFO chorus / vibrato à 0 / 120 / 240°, stéréo façon Wider (centre intact), basse sèche, VINTAGE et WIDE.
- 8 presets avec effets en plus (feedback, dérive de bande, trémolo / gate synchronisés, reverb, ton, phaser).
- UI « 70s sunset » et mascotte Velvet avec ses clones.

## groove_core (suite)
- Instruments (`isInstrument` : sortie seule, MIDI au moteur, pas de chemin sec), petits knobs globaux (`knobs`, `SmallKnob`), knob en peau de tambour (`Palette::knobRings` / `knobRim`, `BigKnob::setSkinLift`), `gk::MidiRenderer` ; `asset_prep` : régions de planche, grilles par planche, mise à l'échelle sur la première planche, effacement des lignes de grille.
- « made by LALZIN » cliquable dans les trois plugins : ouvre www.lalzin.com/links (curseur main, soulignement au survol, `OneKnobConfig::companyUrl`).
- Choix globaux (`OneKnobConfig::choices`, sélecteurs légendés `ChoiceChips`, `OneKnobEngine::setChoices`), interrupteurs activables par défaut ; interrupteurs globaux (`OneKnobConfig::switches`, chips en colonne), latence variable selon ces interrupteurs (`latencyForSwitches` / `setSwitches`), état additionnel par plugin (`saveExtraState` / `loadExtraState`), signature rythmique dans `BlockTiming`, `IntegerDelay` à délai variable.
- Toggles avec valeurs par défaut par preset, bus mono → stéréo, makeup par combinaison de toggles, moteur toujours actif, télémétrie en sortie, mode hors temps réel, convolueur partitionné, chips cliquables, libellés d'extrémité, knob aux bandes ondulées et lueur qui « respire », hooks de mascotte, outil `gk_render` commun, `asset_prep` (fond uni, grilles irrégulières, fragments voisins).


## [Unreleased] — 0.1.0
### Modifié (2026-10-13)
- Knob bipolaire : centre neutre, gauche = passe-bas, droite = passe-haut ; presets à deux côtés ; zone morte au centre ; affichage LP / HP ; migration des sessions v1.
- Mascotte : 17 poses (deuxième planche + poses inutilisées de la première), danse au centre, échelles d'émotions par côté, séquence du drop qui finit en lunettes de soleil.
- Nouveau preset **Space** (façon Pioneer DJM) : reverb filtrée qui monte, signal intact.
- Moteur : passe-haut 12 dB, filtre d'envoi de la reverb, niveau de reverb par côté.

### Modifié (après les premiers tests d'Alan)
- Moteur : résonance qui sature (growl), suiveur d'enveloppe (squelch), grain de sampler, pump déclenché par le kick, pentes 12 / 24 dB, mode passe-haut (riser), room / wash.
- Les 8 presets refaits, chacun avec sa signature (étiquettes affichées sous le knob).
- Mascotte : modèle d'émotions tension / relâchement (danse filtre ouvert, inquiète filtre fermé, euphorie au drop).
- Métrique anti-zipper refaite (rafale HF sur 5 ms, seuil −80 dB) ; calibration du makeup avec garde de pic.

### Ajouté
- Monorepo CMake (JUCE 8.0.15, C++20) : French Filter en VST3 / AU / Standalone, binaire universel macOS, signature ad hoc, copie dans les dossiers système.
- Module `groove_core` : `OneKnobProcessor` (paramètres versionnés amount / preset / bypass, état versionné, zone de transparence, makeup calibré, soft clip, bypass sans clic, télémétrie lock-free pour l'UI), `OneKnobEngine`, `PresetManager`, `HostSync`, utilitaires DSP (TPT SVF, saturation, DC blocker, phaser, lisseurs, K-weighting, signaux de test, rendu hors ligne).
- Moteur French Filter : suréchantillonnage 2x FIR (latence entière), drive asymétrique, passe-bas 24 dB/oct (2 SVF TPT), phaser 4 étages calé sur le tempo.
- 4 presets JSON avec tables de makeup calibrées.
- `ff_render` : render, sweep, gen-loop, gen-pink, calibrate, measure.
- Tests Catch2 : null test, stabilité, anti-zipper, changement de preset, tailles de bloc, état, makeup, latence.
- UI : éditeur générique `gk::OneKnobEditor` (en-tête, mascotte, gros knob, barre de presets, On/Off), 420×520 redimensionnable de 75 à 200 %, palette et police Lilita One (OFL).
- BigKnob : glisser vertical (250 px), réglage fin avec Shift ou Cmd/Ctrl, molette, double-clic, flèches du clavier, menu de l'hôte au clic droit, gestes d'automation, accessibilité.
- Mascotte French Filter : 8 poses bitmap (outil `asset_prep`), animations audio et tempo, sommeil en bypass.
- `ff_screenshots` : captures 100 % et 200 % de chaque preset, plus une planche contact.
- 4 presets French Touch : Touch 98, Robot Funk, Sounds Better, Lady Groove (8 au total).
- Crédit « made by LALZIN » dans l'en-tête.
- Installateurs : `.pkg` macOS (make_installer_mac.sh), Inno Setup pour Windows (make_installer_win.ps1), workflow GitHub Actions, licence freeware et mentions tierces.
- Scripts : build_mac.sh, build_win.ps1, run_pluginval.sh, run_auval.sh, calibrate_makeup.sh.
