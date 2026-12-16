FR = """# EN DEUX MOTS
Daft Chunk découpe un sample en tranches et te les fait jouer au clavier (tranche 1 sur Do1).
Il crée aussi des boucles à partir de ces tranches, que tu glisses ensuite dans ton morceau.

# CHOP (LE GRAND BOUTON)
De ORDER à WILD : à fond à gauche, la boucle garde l'ordre d'origine du sample.
En montant : échanges de tranches, stutters, inversions, notes sur la gamme, puis découpe sauvage.
Quand tu le lâches, la boucle qui joue est refaite à ce réglage (même graine : revenir en arrière redonne la même boucle).
Glisse haut/bas, Maj = fin, double-clic = 35 %, molette OK.

# PRESETS
En haut à droite : les flèches pour avancer, un clic sur le nom pour la liste.
Chaque preset règle CHOP, le style, la longueur, le swing et les effets, et crée tout de suite une boucle si un sample est chargé.
Du plus sage (Disco Loop, MPC Mode, Chunky Funk) au filtre (One More Chop, Filter Sunrise) et au plus fou (Stutter House, Robot Glitch...).

# CHARGER ET CALER
LOAD ouvre un fichier (WAV, AIFF, FLAC, MP3, 60 s au plus) ; tu peux aussi le déposer sur le plug-in.
Clic sur le nom : Collect sample (une copie à envoyer avec la session) ou retrouver un fichier perdu.
Le BPM est estimé : clique pour le taper, /2 ou x2 s'il est à moitié ou au double, TAP pour le taper en rythme (3 coups au moins). À côté : la tonalité trouvée.
TEMPO : les tranches au tempo du morceau sans changer la hauteur (STRETCHING… pendant le calcul). VINYL : au tempo par la vitesse, la hauteur suit. FREE : la vitesse du sample.
TO KEY : clic sur la tonalité pour transposer tout le sample dans celle de ton morceau (même mode, même tempo), par le plus court chemin (de -6 à +5 demi-tons) : « Am → Cm +3 ». Le PITCH des tranches et les hauteurs de SEQUENCE s'ajoutent, les exports WAV et KIT sont transposés. En VINYL, ce que la vitesse ajoute est repris : tu entends la tonalité choisie. Grisé quand le sample n'a pas de tonalité claire (une batterie seule).

# DÉCOUPE ET FORME D'ONDE
TRANSIENTS coupe à chaque coup, GRID en 1/4, 1/8 ou 1/16 depuis le temps 1, MIXED suit la grille en se collant au coup le plus proche.
SENS : à gauche seulement les coups forts, à droite les plus petits.
Sur la forme d'onde : clic sur une tranche = l'entendre et la choisir. Glisse une coupe pour la déplacer, double-clic = une coupe de plus, clic droit (ou alt-clic) = l'enlever. Le drapeau 1 se glisse pour placer le temps 1.
Molette ou pincement = zoom, Maj + molette = avancer ; - , + et ALL, ou la barre du dessous (double-clic = tout).
En bas, le clavier des tranches : un clic la joue et la choisit, les flèches font défiler.

# LOOP CREATOR
LOOP CREATOR invente une boucle, la met dans une case libre et la joue, calée sur le morceau.
ENCORE : 4 variantes proches de la boucle choisie.
AUTO / 1 BAR / 2 BARS / 4 BARS : la longueur (change aussi la boucle choisie).
Le style : FILTER TOUCH, DISCO LOOP, VOCAL CHOP, STUTTER HOUSE, REVERSE PARTY, PITCH PARTY.
SWING (0 à 75 %), UNDO / REDO ; dessous, le numéro de la boucle et sa graine.
MIDI CAPTURE : la boucle envoie aussi ses notes en sortie MIDI, pour les enregistrer sur une piste MIDI.

# LES 8 BOUCLES
La bande du bas garde 8 boucles : lecture, étoile (la garder), croix (la jeter). Un clic l'ouvre dans SEQUENCE.
Attrape une boucle et glisse-la dans ton DAW, au format choisi dans DRAG AS : WAV (la boucle au tempo), MIDI (les notes) ou KIT (les tranches, pour un Drum Rack).
Les fichiers vont dans Musique/Daft Chunk.

# SOUND ET SLICE
SOUND règle toutes les tranches : ATTACK, DECAY, SUSTAIN, RELEASE, PITCH (±24 demi-tons), FILTER (à gauche passe-bas, à droite passe-haut, au milieu ouvert), RESO, VEL (part de la vélocité), VOLUME.
MODE : CHOKE (une note coupe la précédente, comme un pad de MPC) ou POLY. PLAY : ONE SHOT (jusqu'au bout) ou GATE (lâcher la touche lance le RELEASE).
SLICE règle la tranche choisie : PITCH, GAIN, FILTER, START et END (rognage), REVERSE, LOCK (LOOP CREATOR ne la déplace plus), RESET, TO ALL (copie sur toutes).

# SEQUENCE ET FX
SEQUENCE montre les pas de la boucle, mesure par mesure (1 à 4). Clic = la tranche choisie sur ce pas (encore = vide). Molette = autre tranche, Maj + molette = hauteur. Clic droit : inverser, répéter, hauteur, couper.
FX : PHASER et FLANGER (un balayage toutes les RATE mesures), PUMP (le son baisse sur chaque temps), CRUSH (grain), MIX (effets contre son sec).
SWEEP : un passe-bas qui s'ouvre sur 4, 8 ou 16 mesures ; IDEA suit la boucle. Les barres le montrent en direct.

# À SAVOIR
C'est un instrument : mets-le sur une piste MIDI. Pas de latence.
Quand tu lances la lecture du DAW, la boucle du plug-in s'arrête ; relance-la avec son bouton lecture.
Chaque sample est copié dans Musique/Daft Chunk/Samples : la session le retrouve.

# ASTUCES
Sur une boucle de batterie : TRANSIENTS, puis LOOP CREATOR plusieurs fois, et garde les meilleures avec l'étoile.
Sur une voix : style VOCAL CHOP, CHOP vers 50 %.
"""

EN = """# IN A NUTSHELL
Daft Chunk cuts a sample into slices you play from your keyboard (slice 1 on C1).
It also builds loops out of those slices, ready to drag into your track.

# CHOP (THE BIG KNOB)
From ORDER to WILD: fully left, the loop keeps the sample's original order.
Turning up adds swapped slices, stutters, reversals, notes on the scale, then wild chopping.
When you let go, the playing loop is rebuilt at the new setting (same seed: going back gives the same loop).
Drag up/down, Shift = fine, double-click = 35 %, wheel works.

# PRESETS
Top right: arrows to step through, click the name for the list.
Each preset sets CHOP, style, length, swing and effects, and creates a loop right away if a sample is loaded.
From tame (Disco Loop, MPC Mode, Chunky Funk) to filter moves (One More Chop, Filter Sunrise) and wild (Stutter House, Robot Glitch...).

# LOADING AND TEMPO
LOAD opens a file (WAV, AIFF, FLAC, MP3, up to 60 s); you can also drop it on the plug-in.
Click the file name: Collect sample (a copy to send with your session) or locate a missing file.
The BPM is estimated: click to type it, /2 or x2 if it's half or double, TAP to tap it in (3 taps or more). Next to it: the detected key.
TEMPO: slices at your song's tempo, same pitch (STRETCHING… while it computes). VINYL: in tempo by speed, the pitch follows. FREE: the sample's own speed.
TO KEY: click the key to transpose the whole sample to your song's key (same mode, same tempo), the shortest way (-6 to +5 semitones): "Am → Cm +3". The slices' PITCH and the SEQUENCE pitches add on top; WAV and KIT exports are transposed. In VINYL, what the speed adds is taken back: you hear the key you chose. Greyed out when the sample has no clear key (drums alone).

# SLICING AND WAVEFORM
TRANSIENTS cuts at every hit, GRID at 1/4, 1/8 or 1/16 from beat 1, MIXED follows the grid but snaps to the nearest hit.
SENS: left only the hard hits, right every small one.
On the waveform: click a slice to hear and select it. Drag a cut to move it, double-click to add one, right-click (or alt-click) to remove it. Drag the 1 flag to set beat 1.
Wheel or pinch = zoom, Shift + wheel = scroll; - , + and ALL, or the bar below (double-click = everything).
At the bottom, the slice keys: click to play and select, arrows to scroll.

# LOOP CREATOR
LOOP CREATOR invents a loop, puts it in a free slot and plays it, in time with your song.
ENCORE: 4 close variations of the selected loop.
AUTO / 1 BAR / 2 BARS / 4 BARS: the length (also changes the selected loop).
The style: FILTER TOUCH, DISCO LOOP, VOCAL CHOP, STUTTER HOUSE, REVERSE PARTY, PITCH PARTY.
SWING (0 to 75 %), UNDO / REDO; below, the loop's number and seed.
MIDI CAPTURE: the loop also sends its notes to the MIDI output, so a MIDI track can record them.

# THE 8 LOOPS
The bottom strip keeps 8 loops: play, star (keep it), cross (throw it away). Click one to open it in SEQUENCE.
Grab a loop and drag it into your DAW, in the format chosen under DRAG AS: WAV (the loop at tempo), MIDI (the notes) or KIT (the slices, for a Drum Rack).
Files go to Music/Daft Chunk.

# SOUND AND SLICE
SOUND shapes every slice: ATTACK, DECAY, SUSTAIN, RELEASE, PITCH (±24 semitones), FILTER (left low-pass, right high-pass, centre open), RESO, VEL (how much velocity matters), VOLUME.
MODE: CHOKE (a new note cuts the last one, like an MPC pad) or POLY. PLAY: ONE SHOT (to the end) or GATE (releasing the key starts the RELEASE).
SLICE edits the selected slice: PITCH, GAIN, FILTER, START and END (trim), REVERSE, LOCK (LOOP CREATOR never moves it), RESET, TO ALL (copy to every slice).

# SEQUENCE AND FX
SEQUENCE shows the loop's steps, bar by bar (1 to 4). Click = the selected slice on that step (again = empty). Wheel = another slice, Shift + wheel = pitch. Right-click: reverse, repeat, pitch, cut.
FX: PHASER and FLANGER (one sweep every RATE bars), PUMP (the sound ducks on every beat), CRUSH (grit), MIX (effects against the dry sound).
SWEEP: a low-pass opening over 4, 8 or 16 bars; IDEA follows the loop. The bars show the filter and the pump live.

# GOOD TO KNOW
It's an instrument: put it on a MIDI track. No latency.
When you press play in your DAW, the plug-in's loop stops; restart it with its play button.
Each sample is copied to Music/Daft Chunk/Samples, so your session finds it again.

# TIPS
On a drum loop: TRANSIENTS, then hit LOOP CREATOR a few times and star the best ones.
On a vocal: VOCAL CHOP style, CHOP around 50 %.
"""

NOTES = """config built in: plugins/daft_chunk/Source/DaftChunkProcessor.cpp:makeConfig (anonymous namespace)
unsure:
- Big knob caption assumed to be "CHOP" (amountParamName = "Chop"; the editor is OneKnobEditor with placeMascotAndKnob); low/high labels ORDER / WILD confirmed.
- Big-knob gestures (right-click reset menu etc.) assumed from the shared editor; double-click default = 0.35 (cfg.defaultAmount).
- Preset bar placed top right (getPresetBar().setBounds (534, 8, ...)); assumed arrows + click on name like the other plug-ins.
- The LENGTH pill shows AUTO / 1 BAR / 2 BARS / 4 BARS (no "LENGTH" caption on screen); the STYLE pill shows only the style name; the TEMPO pill (SYNC) shows TEMPO / VINYL / FREE. I named them by what is displayed.
- "Back to the automatic cuts" is in the slicing-mode pill's menu (the pill reads TRANSIENTS, GRID or MIXED).
- Ableton play stopping the plug-in's loop: from DECISIONS (test6, checkTransport), not re-checked in the processor code.
- Without a host tempo (standalone), TEMPO behaves as FREE: not mentioned in the text.
- The SEQUENCE bar buttons are drawn as 1..4 (barButton); assumed they switch the visible bar.
- Max 64 slices, 50 undo steps, 16 voices: not mentioned (kept short)."""
