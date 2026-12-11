FR = """# EN DEUX MOTS
Head Spin fait tourner ton son autour de ta tête, vue de dessus.
Choisis un trajet et une vitesse calée sur le tempo : le point lumineux autour de Kiko te montre où est le son.

# LE GROS BOUTON
C'est le MIX, de DRY à SPIN.
À 0 %, ton son est intact ; à 100 % (par défaut), il ne reste que le son qui tourne.
Glisse haut / bas, Maj = fin, double-clic = valeur par défaut.

# PRESETS
7 trajets : tours lents (Merry-Go-Round, Reverse Ride), rapides (Ping Pong Club, Triangle Trance, Headspin), Behind You (le son passe derrière), Figure Eight.
Flèches de la barre du bas, ou clic sur le nom pour la liste.
Un preset règle le mouvement ; LEVEL, RENDER et RETRIGGER restent les tiens.
CUSTOM (en bas à gauche) s'allume si tu changes le mouvement : un clic remet celui du preset.

# LA VUE ET SHAPE
FRONT en haut, L et R sur les côtés.
Tire la forme pour l'étirer. Tire la poignée de l'anneau (ou avec Alt) pour la tourner. Double-clic : remise à zéro.
SHAPE : rond, ovale, triangle, carré, huit, étoile. Glisse sur les icônes pour passer de l'une à l'autre.
Le crayon : dessine ton trajet autour de Kiko d'un seul trait, il devient CUSTOM. Clic droit sur CUSTOM ou le crayon : sauver ou charger une forme.
L → R / R → L : le sens du tour.

# LE MOUVEMENT
MODE : Sync (un tour = DIVISION, de 8 mesures à 1/32) ou Hz (RATE, 0,01 à 20 tours par seconde).
START : le point de départ sur le trajet.
GROOVE : le son s'arrête sur chaque temps, puis repart.
DISTANCE : le son s'éloigne et prend de la salle quand il passe loin.
ROTATION, WIDTH, DEPTH : tournent et étirent la forme.
FOLLOW : plus ton son est fort, plus il tourne vite (jusqu'à 4 fois).
3D : pousse l'effet devant / derrière (derrière = plus sourd, plus loin).

# SOUS LA VUE
RETRIGGER : Off, MIDI (chaque note remet le son sur START) ou Transient (chaque attaque de ton son).
RENDER : Speakers (enceintes) ou Headphones (casque, binaural).
LEVEL : volume de sortie, de -12 à +6 dB.
MONO OK : témoin mono. Un clic active MONO SAFE : si ça se creuse en mono, l'effet se resserre tout seul.

# À SAVOIR
Latence nulle. Entrée mono ou stéréo, sortie stéréo.
Pour RETRIGGER MIDI, envoie une piste MIDI vers le plugin dans ton DAW.

# ASTUCES
Sur un charley : Ping Pong Club, puis GROOVE vers 50 %.
Sur un pad : Merry-Go-Round et DISTANCE haute.
Au casque : RENDER sur Headphones, le derrière devient bien plus net.
Sur une boucle de batterie : RETRIGGER Transient pour repartir à chaque coup.
"""

EN = """# IN A NUTSHELL
Head Spin moves your sound around your head, seen from above.
Pick a path and a tempo-synced speed: the glowing dot around Kiko shows where the sound is.

# THE BIG KNOB
This is MIX, from DRY to SPIN.
At 0 % your sound is untouched; at 100 % (the default) you only hear the spinning sound.
Drag up / down, Shift = fine, double-click = default value.

# PRESETS
7 paths: slow turns (Merry-Go-Round, Reverse Ride), fast ones (Ping Pong Club, Triangle Trance, Headspin), Behind You (the sound goes behind you), Figure Eight.
Use the arrows in the bottom bar, or click the name for the list.
A preset sets the motion; LEVEL, RENDER and RETRIGGER stay yours.
CUSTOM (bottom left) lights up when you change the motion: click it to get the preset's motion back.

# THE VIEW AND SHAPE
FRONT is at the top, L and R on the sides.
Drag the shape to stretch it. Drag the handle on the ring (or hold Alt) to turn it. Double-click: reset.
SHAPE: circle, oval, triangle, square, eight, star. Drag across the icons to morph between them.
The pencil: draw your own path around Kiko in one stroke; it becomes CUSTOM. Right-click CUSTOM or the pencil to save or load a shape.
L → R / R → L: the direction of travel.

# THE MOTION
MODE: Sync (one turn = DIVISION, from 8 bars to 1/32) or Hz (RATE, 0.01 to 20 turns per second).
START: the starting point on the path.
GROOVE: the sound stops on every beat, then moves on.
DISTANCE: the sound gets farther and roomier on the far parts of the path.
ROTATION, WIDTH, DEPTH: turn and stretch the shape.
FOLLOW: the louder your sound, the faster it spins (up to 4 times).
3D: pushes the front / back effect (behind = duller, farther).

# UNDER THE VIEW
RETRIGGER: Off, MIDI (every note sends the sound back to START) or Transient (every hit in your sound).
RENDER: Speakers or Headphones (binaural).
LEVEL: output volume, -12 to +6 dB.
MONO OK: the mono check. Click it to turn on MONO SAFE: if the mono sum gets hollow, the effect narrows by itself.

# GOOD TO KNOW
Zero latency. Mono or stereo in, stereo out.
For RETRIGGER MIDI, route a MIDI track to the plug-in in your DAW.

# TIPS
On hi-hats: Ping Pong Club, then GROOVE around 50 %.
On a pad: Merry-Go-Round with DISTANCE up high.
On headphones: set RENDER to Headphones, behind gets much clearer.
On a drum loop: RETRIGGER Transient restarts the turn on every hit.
"""

NOTES = """config built in: plugins/headspin/Source/HeadSpinProcessor.cpp:hs::(anonymous namespace)::makeConfig  (editor layout: HeadSpinEditor.cpp:HeadSpinEditor::HeadSpinEditor)
unsure: the big knob shows only DRY / SPIN on screen (the word MIX is the host parameter name and the README's name; no MIX caption drawn) - the guide calls it MIX.
unsure: RETRIGGER MIDI - DECISIONS.md (0.1.12 notes) says the AU is aufx, so no MIDI in Logic; the guide only says 'route a MIDI track in your DAW' and does not mention Logic. Alan may want a line 'in Logic (AU), use Transient'.
unsure: the rotation handle is grabbed on the ring / outside the shape (TopView::turnsAt: Alt, right-button, the handle, or r > 1.5); 'drag the handle on the ring (or hold Alt)' simplifies this.
unsure: preset families grouped by me from their JSON (Merry-Go-Round 2 bars, Reverse Ride 2 bars + GROOVE 0.5, Ping Pong Club 1/4, Triangle Trance 1/8, Headspin 8 Hz, Behind You = oval turned 90 deg with 3D 100 %).
unsure: tips are suggestions, not tested settings."""
