FR = """# EN DEUX MOTS
Un chorus triple façon string machine des années 70.
Ta piste devient un trio de voix qui ondulent autour du centre, sans toucher à la basse.

# LE GROS BOUTON
De SOLO (à gauche) à TRIO (à droite).
À 0 %, le son est intact. En montant, le chorus s'élargit et Velvet se fait rejoindre par ses deux clones.
Le reste du preset (salle, trémolo, phaser...) arrive aussi avec le bouton.
Glisser haut/bas ; Shift = réglage fin ; double-clic = valeur par défaut ; clic droit = menu.

# LES PRESETS
15 presets en bas : flèches pour avancer, clic sur le nom pour la liste.
Nappes : Disco Strings, Lush Pad, Dream Hall, Dark Ensemble, Velvet (discret).
Bande usée : Warble, Tape Flutter.
Flanger : Jet Set, Glass Flanger.
En rythme avec le tempo : Funk Keys et Autopan Groove (autopan), Disco Gate et Chop Shop (hachés), Moon Phaser, Leslie Spin (cabine tournante).

# VINTAGE ET WIDE
VINTAGE : la couleur des vieilles machines (aigus adoucis, légère saturation, petit souffle qui suit ton son).
WIDE : écarte les voix bien plus loin sur les côtés.
Chaque preset les règle ; tes changements sont gardés avec le projet.

# LE PANNEAU •••
Le bouton ••• en bas à droite ouvre MORE. Ces réglages sont neutres par défaut et ne s'entendent que si le gros bouton est au-dessus de 0.
VOICES : RATE (vitesse de l'ondulation), DEPTH (sa profondeur), VIBRATO, DRIFT (pleurage de bande).
COLOUR : TONE (aigus des voix ±6 dB), LOW CUT (grave retiré des voix), FEEDBACK (effet flanger), SPACE (réverbe).
MOTION : TREMOLO (volume qui pulse au tempo), PHASER, MIX (quantité de chorus), WIDTH (largeur).
RATE: FREE se cale sur le tempo, une ondulation tous les 1/4 de mesure à 4 mesures.
RESET remet tout au neutre. On ferme avec la croix, Échap ou un clic à côté.

# BON À SAVOIR
Aucune latence. Marche en mono, en stéréo et en mono vers stéréo.
Le centre reste ton signal d'origine : en mono, tu retrouves exactement ton entrée.
Le grave reste sec et centré.
Le trémolo, le gate et le phaser suivent le tempo du DAW.

# ASTUCES
Sur des cordes ou un pad : Disco Strings vers 60 %, puis un peu de SPACE.
Sur un Rhodes : Funk Keys, l'autopan tombe en croches.
Sur une voix ou un bus : Velvet entre 20 et 40 %, WIDE coupé.
"""

EN = """# IN A NUTSHELL
A triple chorus in the style of a 70s string machine.
Your track becomes a trio of voices swirling around the centre, while the bass stays untouched.

# THE BIG KNOB
From SOLO (left) to TRIO (right).
At 0 % the sound is untouched. Turn it up and the chorus widens, and Velvet is joined by his two clones.
The rest of the preset (room, tremolo, phaser...) comes in with the knob too.
Drag up/down; Shift = fine; double-click = default; right-click = menu.

# PRESETS
15 presets at the bottom: arrows to step, click the name for the list.
Pads: Disco Strings, Lush Pad, Dream Hall, Dark Ensemble, Velvet (subtle).
Worn tape: Warble, Tape Flutter.
Flanger: Jet Set, Glass Flanger.
Locked to the tempo: Funk Keys and Autopan Groove (autopan), Disco Gate and Chop Shop (chopped), Moon Phaser, Leslie Spin (rotating speaker).

# VINTAGE AND WIDE
VINTAGE: old-machine colour (softer highs, gentle saturation, a little hiss that follows your sound).
WIDE: spreads the voices much further to the sides.
Each preset sets them; your changes are saved with the project.

# THE ••• PANEL
The ••• button, bottom right, opens MORE. These settings are neutral by default and only do something when the big knob is above 0.
VOICES: RATE (speed of the swirl), DEPTH (how deep), VIBRATO, DRIFT (tape wobble).
COLOUR: TONE (highs of the voices, ±6 dB), LOW CUT (low end removed from the voices), FEEDBACK (flanger effect), SPACE (reverb).
MOTION: TREMOLO (volume pulsing to the tempo), PHASER, MIX (amount of chorus), WIDTH.
RATE: FREE can lock to the tempo, one sweep every 1/4 bar to 4 bars.
RESET puts everything back to neutral. Close with the cross, Esc or a click outside.

# GOOD TO KNOW
Zero latency. Works in mono, stereo and mono to stereo.
The centre stays your original signal: summed to mono, you get your input back exactly.
The low end stays dry and centred.
Tremolo, gate and phaser follow your DAW's tempo.

# TIPS
On strings or a pad: Disco Strings around 60 %, then a touch of SPACE.
On a Rhodes: Funk Keys, the autopan lands on eighth notes.
On a vocal or a bus: Velvet between 20 and 40 %, WIDE off.
"""

NOTES = """config built in: plugins/boogie_trio/Source/BoogieTrioProcessor.cpp:bt::(anonymous)::makeConfig
unsure:
- Gestures line: taken from the spec's common list (Shift fine, double-click, right-click menu); not re-checked in groove_core.
- Clones: VelvetMascot/DECISIONS say clones appear from ~50 % (README); the text only says 'joined by his two clones' as the knob goes up.
- 'The rest of the preset comes in with the knob': based on fx.start in the presets and DECISIONS (effects rise from fx.start).
- VINTAGE hiss described as 'follows your sound' (envelope of the input, DECISIONS DSP 2026-10-13).
- TREMOLO knob on a preset without tremolo: runs at the DSP default of 1/2 beat (eighth notes); text just says 'to the tempo'.
- LOW CUT range: DECISIONS says 40 Hz - 1.5 kHz (x0.35 to x2.8 of the preset's); kept vague in the text.
- 'Mono sum gives the input back exactly' is true for stereo output; tremolo/gate can lower the level (DECISIONS) - kept the simple wording.
- Tips (60 %, 20-40 %) are suggestions, not from the code.
- Panel closes with Esc: SettingsPanel::keyPressed handles escapeKey (needs keyboard focus, grabbed on open)."""
