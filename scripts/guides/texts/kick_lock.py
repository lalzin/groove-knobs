FR = """# EN DEUX MOTS
À poser sur la piste de basse. Kick Lock creuse la basse à chaque kick (le sidechain) et, avec LOCK, remet le sub en phase avec le kick : plus de trou ni d'annulation dans le grave.

# LE GROS BOUTON : MIX
De DRY (0 % : la basse intacte, au bit près) à WET (100 %, par défaut) : la part du traitement, ducking et LOCK compris.
Glisser haut / bas, Maj = fin, double-clic = 100 %, molette, clic droit = menu.
Pas de presets ici : RESET en bas à droite remet tout par défaut (TRIGGER et LINK restent), puis UNDO RESET pendant 10 s.

# LE KICK : KICK LOCK SEND
Kick Lock Send est fourni avec Kick Lock. Pose-le sur la piste du kick, avec le même numéro LINK (0 à 10, 1 par défaut) des deux côtés.
Il envoie la place de chaque kick et sa forme d'onde : aucun routage sidechain à faire dans le DAW. Le DAW doit être en lecture.
Son gros bouton PUNCH sculpte le kick : vers PUNCH plus d'attaque, vers SOFT moins, au centre rien. SUSTAIN allonge ou raccourcit la queue. SENS règle la détection des kicks (monte-le si rien ne part).
Son voyant : LINKED → KICK LOCK quand un Kick Lock l'écoute, WAITING sinon, LINK n ALREADY USED si deux Send ont le même numéro (donne-leur des numéros différents).
Plusieurs Kick Lock (basse, sub...) peuvent écouter le même Send.

# TRIGGER ET LINK : CE QUI DÉCLENCHE
TRIGGER Auto (par défaut) : les kicks du Send sur ton LINK ; sans Send, les temps du morceau (une noire).
Link : le Send seul. Beat : le tempo seul. Sidechain : le routage sidechain du DAW (en VST3), réglé par THRESHOLD (-40 à 0 dBFS).
Sans kick (intro, break) avec un Send ou en Sidechain : pas de ducking. L'écran dit pourquoi : PRESS PLAY, WAITING FOR KICKS, NO KICK ON THE SIDECHAIN...

# L'OSCILLOSCOPE ET LA COURBE
Au centre : un temps après le dernier kick. En orange le kick, en vert la basse telle qu'on l'entend, et la courbe de ducking par-dessus. Un voyant flashe à chaque kick.
Zone rouge, avec une barre rouge dessous : là, le kick et la basse s'annulent (plus de 2 dB perdus). Plus le rouge est foncé, plus la perte est forte. LOCK, OFFSET ou FOLLOW la font disparaître.
Glisse un point pour le déplacer, double-clic pour en ajouter ou en ôter un, glisse l'anneau au milieu d'un segment pour le courber.
Toucher la courbe passe SHAPE en Custom. Clic droit : les courbes de base, SAVE CURVE et LOAD CURVE.
Survole TARGET, OFFSET, SUB CUT ou WAVE START : l'écran montre ce qu'ils font.

# LE DUCKING
SHAPE : Expo, Linear, S-curve (par défaut), Bounce ou Custom (ta courbe, gardée avec le projet).
RELEASE : la durée du retour, au tempo, de 1/16 à 1/2 (1/8 par défaut).
FOLLOW : le ducking dure exactement le temps du kick. Sa longueur est mesurée sur chaque kick entendu (Kick Lock Send ou sidechain) et la courbe s'étire dessus ; l'écran affiche « FOLLOW 182 ms ». RELEASE sert tant qu'aucun kick n'est mesuré, et avec TRIGGER Beat.
DEPTH : la profondeur du creux (100 % par défaut).
DUCK BELOW : ne baisse que le grave de la basse, sous 60 à 200 Hz ; ses médiums et ses aigus restent. Full (par défaut) : toute la piste baisse.

# LA PHASE
PHASE (allumé) : mesure la phase du sub à chaque kick. Éteins-le pour un pad ou un synthé : le ducking seul, statut DUCKING.
LOCK (éteint par défaut) : tourne la phase de la fondamentale (sous SUB CUT) pour qu'elle colle au kick, sur toute la durée du kick (jusqu'à 600 ms) en tenant compte du ducking. Le reste de la basse n'est jamais touché.
ACCORD : en bas de l'oscilloscope, la note de fin du kick et celle de la basse, par exemple « KICK 50 Hz · BASSE 55 Hz → accorde le kick de +1,6 demi-ton ». Deux notes différentes dérivent l'une contre l'autre : aucun LOCK ne les garde en phase sur tout le kick. Accorde le kick (pitch du sample) et le rouge disparaît.
TARGET : la phase visée (0° = en phase). OFFSET : le sub décalé de -20 à +20 ms. SUB CUT : 80 à 150 Hz (120). WAVE START : tourne le cycle du sub, même sans LOCK (une couleur).
MONO BELOW : rend le grave mono sous 60 à 200 Hz (Off par défaut).
À gauche, la jauge (vert = moins de 5°) et Phaze ; en haut, le statut : LOCKED, LOCKING, UNSTABLE, LOW SUB, MONO LOSS, NO KICK. En bas, les chiffres.

# LATENCE : LIVE OU PRECISE
PRECISE (par défaut) : le meilleur calage, ~50 ms de latence compensée par le DAW : pour le mixage. PRECISION : 35, 50, 65 ou 340 ms.
LIVE : ~32 ms, pour jouer en direct. La latence s'affiche sous le mot.
Avec un gros buffer audio, un peu plus : Kick Lock attend les vrais kicks du Send, il n'en devine jamais.

# ASTUCES
Basse funk : LOCK allumé, S-curve en 1/8, et écoute le grave se tenir.
Une note glissée ou très modulée donne UNSTABLE : la correction est gelée, c'est normal.
Pour un pad : PHASE éteint, Beat, une courbe Bounce.
"""

EN = """# IN A NUTSHELL
Put it on your bass track. Kick Lock ducks the bass on every kick (sidechain) and, with LOCK on, turns the sub back in phase with the kick: no more hole or cancellation in the low end.

# THE BIG KNOB: MIX
From DRY (0 %: the bass untouched, bit for bit) to WET (100 %, the default): how much of the processing you hear, ducking and LOCK included.
Drag up / down, Shift = fine, double-click = 100 %, mouse wheel, right-click = menu.
No presets here: RESET at the bottom right sets everything back to default (TRIGGER and LINK stay), then UNDO RESET for 10 s.

# THE KICK: KICK LOCK SEND
Kick Lock Send comes with Kick Lock. Put it on the kick track, with the same LINK number (0 to 10, 1 by default) on both.
It sends each kick's position and waveform: no sidechain routing to set up in your DAW. The DAW must be playing.
Its big PUNCH knob shapes the kick: towards PUNCH more attack, towards SOFT less, centred nothing. SUSTAIN makes the tail longer or shorter. SENS sets the kick detection (raise it if nothing gets through).
Its status: LINKED → KICK LOCK when a Kick Lock listens, WAITING otherwise, LINK n ALREADY USED when two Sends share a number (give each its own).
Several Kick Locks (bass, sub...) can listen to the same Send.

# TRIGGER AND LINK: WHAT FIRES IT
TRIGGER Auto (default): the Send's kicks on your LINK; with no Send, the song's beats (every quarter note).
Link: the Send only. Beat: the tempo only. Sidechain: your DAW's sidechain routing (VST3), detected with THRESHOLD (-40 to 0 dBFS).
No kick (intro, break) with a Send or in Sidechain: no ducking. The screen says why: PRESS PLAY, WAITING FOR KICKS, NO KICK ON THE SIDECHAIN...

# THE SCOPE AND THE CURVE
In the middle: one beat after the last kick. The kick in orange, the bass as you hear it in green, the ducking curve on top. A light flashes on each kick.
Red zone, with a red bar under it: there the kick and the bass cancel each other (more than 2 dB lost). The deeper the red, the bigger the loss. LOCK, OFFSET or FOLLOW make it go away.
Drag a point to move it, double-click to add or remove one, drag the ring in the middle of a segment to bend it.
Touching the curve switches SHAPE to Custom. Right-click: the stock curves, SAVE CURVE and LOAD CURVE.
Hover TARGET, OFFSET, SUB CUT or WAVE START: the screen shows what they do.

# THE DUCKING
SHAPE: Expo, Linear, S-curve (default), Bounce or Custom (your curve, saved with the project).
RELEASE: how long it takes to come back, in tempo, 1/16 to 1/2 (1/8 by default).
FOLLOW: the ducking lasts exactly as long as the kick. Its length is measured on every kick heard (Kick Lock Send or the sidechain) and the curve stretched over it; the screen shows "FOLLOW 182 ms". RELEASE is used until a kick is measured, and with TRIGGER Beat.
DEPTH: how deep the dip goes (100 % by default).
DUCK BELOW: ducks only the bass's low end, under 60 to 200 Hz; its mids and highs stay. Full (default): the whole track ducks.

# THE PHASE
PHASE (on): measures the sub's phase at each kick. Turn it off for a pad or a synth: ducking only, status DUCKING.
LOCK (off by default): turns the phase of the fundamental (below SUB CUT) so it lines up with the kick, over the whole kick (up to 600 ms), the ducking taken into account. The rest of the bass is never touched.
TUNING: at the bottom of the scope, the note the kick ends on and the bass's, e.g. "KICK 50 Hz · BASS 55 Hz → tune the kick +1.6 st". Two different notes drift apart: no LOCK keeps them in phase over the whole kick. Tune the kick (the sample's pitch) and the red goes away.
TARGET: the phase aimed at (0° = in phase). OFFSET: the sub moved -20 to +20 ms. SUB CUT: 80 to 150 Hz (120). WAVE START: rotates the sub's cycle, even without LOCK (a colour).
MONO BELOW: makes the lows mono below 60 to 200 Hz (Off by default).
On the left, the gauge (green = within 5°) and Phaze; at the top, the status: LOCKED, LOCKING, UNSTABLE, LOW SUB, MONO LOSS, NO KICK. At the bottom, the numbers.

# LATENCY: LIVE OR PRECISE
PRECISE (default): the best alignment, ~50 ms of latency that your DAW compensates: for mixing. PRECISION: 35, 50, 65 or 340 ms.
LIVE: ~32 ms, for playing live. The latency is shown under the word.
With a large audio buffer, a bit more: Kick Lock waits for the Send's real kicks, it never guesses one.

# TIPS
Funk bass: LOCK on, S-curve at 1/8, and hear the low end hold together.
A gliding or heavily modulated note shows UNSTABLE: the correction is frozen, that's normal.
For a pad: PHASE off, Beat, a Bounce curve.
"""

NOTES = """config built in: plugins/kick_lock/Source/KickLockProcessor.cpp:makeConfig (anonymous namespace); Send: plugins/kick_lock_send/Source/KickSendProcessor.cpp:makeConfig
unsure:
- Length: both texts are over the 3200-char target (~3900 FR) because the Send section was required; trim TIPS if needed.
- Kick Lock has no preset bar (hasPresetParameter = false, only a hidden "Default"); the guide points to RESET / UNDO RESET (labels drawn as "Reset" / "Undo reset", written in capitals here).
- The menu items are "Save curve..." / "Load curve..." on screen (written SAVE CURVE / LOAD CURVE).
- Big-knob double-click: assumed it goes back to the parameter default (MIX 100 %).
- MODE (Hold / Transition) still exists as a parameter but is not in the window (DECISIONS 2026-10-22): not mentioned. README still mentions it (stale).
- THRESHOLD: in the DSP the sidechain detector only triggers with TRIGGER = Sidechain, so I tied THRESHOLD to Sidechain mode.
- Auto with a Send connected never falls back to the beats (no kick = no ducking); Auto without Send = quarter notes while playing.
- Send latency: it delays the kick by Kick Lock's LIVE-side latency (KickLockDsp::latencyFor) so the DAW keeps both tracks aligned; not mentioned in the text (transparent to the user).
- Sidechain routing in Live: README says VST3 only (AU does not offer it in Live); text says "(VST3)" / "(en VST3)".
- PHASE also switches itself off when no kick is heard (beats) or there is no bass under SUB CUT (status DUCKING); only the manual case is in the text.
- Status words also include IN PHASE / OFF PHASE (LOCK off) and DUCKING, BYPASS; suffix · LINK / · BEAT. Text lists the main ones.
- Send's SENS: threshold -6 to -42 dBFS, default 0.5; SUSTAIN -1..+1 default 0; PUNCH bipolar shown as "S n %" / "P n %"."""
