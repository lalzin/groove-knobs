FR = """# EN DEUX MOTS
Backwash est une reverb inversée calée sur le tempo.
Avant chaque coup (caisse claire, clap, voix), un souffle monte vers lui et s'arrête pile sur le coup.

# LE GROS BOUTON
De CALM à TSUNAMI : le volume du souffle, sa brillance et sa largeur stéréo. Il ne change pas sa longueur.
À 0 %, tu n'entends que ton son, sans effet.
Glisse vers le haut ou le bas ; Shift = réglage fin ; double-clic = valeur par défaut.

# LES PRESETS
Snare Swell (par défaut) : le classique, un temps de souffle avant chaque snare ou clap.
Vocal Suck, Ghost Pad : pour les voix et les nappes. Ghost Pad aspire tout le son, pas seulement les attaques.
Clap Rewind, Dusty Tape : la hauteur monte comme une bande rembobinée ; Dusty Tape est sombre et lo-fi.
Big Inhale (avant le drop), Reverse Echo (échos inversés), Stutter Suck (souffle haché).
Flèches en bas pour avancer, clic sur le nom pour la liste.

# LONG ET SHIMMER
LONG double la longueur du souffle. SHIMMER ajoute une octave au-dessus, plus présente dans la moitié haute du knob.
Chaque preset choisit s'ils sont allumés.
Point jaune sur LONG : tempo trop lent, le souffle est raccourci (un peu moins de 2 s au plus).

# SWELL ET HITS
À droite du knob. Clic = liste, molette ou flèches = pas à pas.
SWELL : la longueur du souffle. PRESET (celle du preset), de 1/4 BEAT à 1 BAR. LONG la double encore.
HITS : quels coups ont un souffle. ALL, 1 2 3 4 (chaque temps), BEAT 1, 2 + 4 (le backbeat), LAST (dernier temps), 1 / 2 BARS (le 1er temps une mesure sur deux).
Ils restent quand tu changes de preset.

# LIVE ET LOCK
À gauche du knob, allumés par défaut.
Sans LIVE, Backwash écoute 2 s à l'avance : exact sur tout, mais ton logiciel retarde le set de 2 s.
LIVE : zéro latence. Backwash retient la dernière mesure et rejoue le souffle de chaque coup une mesure plus tard. La lecture doit tourner.
LOCK fige cette mémoire. Mémoire vide : il écoute d'abord une mesure entière.
Point jaune = mémoire vide ou écoute en cours. Change LIVE plutôt à l'arrêt.

# WAV
Sous LIVE / LOCK. Après une mesure entendue, la puce affiche DRAG : glisse-la dans ton set.
Tu obtiens les souffles seuls de cette mesure en WAV, avec les réglages du moment (dossier Musique/Backwash).
Pose-le sur une barre de mesure, en boucle : tu peux retirer Backwash.
Clic = montrer le dernier fichier. Petite flèche ronde = écouter une nouvelle mesure. Clic droit : 1, 2 ou 4 mesures, avec ou sans ton son.

# ASTUCES
Clap au 2 et au 4 : Snare Swell, HITS sur 2 + 4.
Avant un drop : Big Inhale, SWELL sur 1 BAR, HITS sur 1 / 2 BARS.
Une note tenue ne déclenche rien : seules les attaques ont un souffle (sauf Ghost Pad).
Si chaque mesure est différente, coupe LIVE pour un résultat exact.
"""

EN = """# IN A NUTSHELL
Backwash is a reverse reverb locked to the tempo.
Before every hit (snare, clap, vocal), a swell rises into it and stops dead on the hit.

# THE BIG KNOB
From CALM to TSUNAMI: the swell's level, brightness and stereo width. It does not change its length.
At 0 % you only hear your sound, no effect.
Drag up or down; Shift = fine; double-click = default.

# PRESETS
Snare Swell (default): the classic, one beat of swell before each snare or clap.
Vocal Suck, Ghost Pad: for vocals and pads. Ghost Pad sucks in the whole sound, not just the attacks.
Clap Rewind, Dusty Tape: the pitch rises like rewinding tape; Dusty Tape is dark and lo-fi.
Big Inhale (pre-drop), Reverse Echo (reversed echoes), Stutter Suck (chopped swell).
Arrows at the bottom step through them, click the name for the list.

# LONG AND SHIMMER
LONG doubles the swell length. SHIMMER adds an octave up, stronger in the top half of the knob.
Each preset decides whether they are on.
Yellow dot on LONG: the tempo is too slow, the swell is shortened (just under 2 s at most).

# SWELL AND HITS
Right of the knob. Click = list, wheel or arrows = step.
SWELL: the swell length. PRESET (the preset's own), from 1/4 BEAT to 1 BAR. LONG still doubles it.
HITS: which hits get a swell. ALL, 1 2 3 4 (every beat), BEAT 1, 2 + 4 (the backbeat), LAST (last beat), 1 / 2 BARS (beat 1 every other bar).
They stay put when you change presets.

# LIVE AND LOCK
Left of the knob, both on by default.
Without LIVE, Backwash looks 2 s ahead: exact on anything, but your DAW delays the set by 2 s.
LIVE: zero latency. Backwash remembers the last bar and plays each hit's swell one bar later. The transport must be running.
LOCK freezes that memory. Empty memory: it first listens to one whole bar.
Yellow dot = empty memory or still listening. Best to switch LIVE while stopped.

# WAV
Under LIVE / LOCK. Once a bar has been heard, the chip shows DRAG: drag it into your set.
You get the swells alone of that bar as a WAV, with the current settings (folder Music/Backwash).
Put it on a bar line and loop it: you can remove Backwash.
Click = show the last file. Small circular arrow = listen to a new bar. Right-click: 1, 2 or 4 bars, with or without your sound.

# TIPS
Clap on 2 and 4: Snare Swell, HITS on 2 + 4.
Before a drop: Big Inhale, SWELL on 1 BAR, HITS on 1 / 2 BARS.
A held note triggers nothing: only attacks get a swell (except Ghost Pad).
If every bar is different, turn LIVE off for an exact result.
"""

NOTES = """config built in: plugins/backwash/Source/BackwashProcessor.cpp:makeConfig  (anonymous namespace, bw::)
unsure:
- Big knob at 0 %: in LIVE mode the output is the input as is; with LIVE off it is the input delayed by 2 s (compensated by the DAW). Written as "tu n'entends que ton son".
- SHIMMER level follows the knob only above 50 % (shimmerMix = 0.5 * smoothstep(0.5, 1, amount)): written as "plus présente dans la moitié haute du knob". At low knob values SHIMMER may be nearly inaudible.
- Max swell = lookahead - partition - grain, about 1.95 s ("un peu moins de 2 s"). The LONG yellow-dot tooltip says "Tempo trop lent : souffle raccourci" (it also triggers with SWELL 1 BAR / 2 BEATS + LONG at slow tempos, not only with LONG).
- "Ghost Pad aspire tout le son" is from focus = 0.0 in its JSON (focus off = sustained sound also swells); other presets have focus 0.3-1.0 (Vocal Suck 0.3 is partly sustained too). The tip "seules les attaques" is therefore approximate for Vocal Suck.
- Location of LONG / SHIMMER chips not stated (generic ToggleChips, presumably in the knob opening); LIVE/LOCK left, SWELL/HITS right, WAV under LIVE/LOCK per editor code + DECISIONS.
- "Change LIVE plutôt à l'arrêt" comes from DECISIONS.md (latency change), not enforced by the code.
- WAV right-click menu also has "Listen again", "Show last file", "Open folder" (only 1/2/4 bars and swells / swells + dry mentioned). "With your sound" = "Swells + dry (the bar heard, mono)": the dry part is the mono memory.
- WAV chip is dimmed when the knob is at 0 (nothing to export); not mentioned.
- No STUDIO / Backwash 2 features exist in this worktree; none described."""
