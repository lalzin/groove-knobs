FR = """# EN DEUX MOTS
Ballroom est une réverbe qui fait de la place à ta musique.
Sept salles, de la petite pièce à l'espace infini, et CLEAR qui retire la queue là où ton son joue.

# LE GROS BOUTON
SPACE, de DRY à WET : le dosage entre ton son et la réverbe.
À 0 %, ton son est intact ; à 100 %, il ne reste que la réverbe, à peu près au même volume.
SPACE et le MIX de ROOM sont le même réglage.
Glisse haut / bas, Maj = fin, double-clic = valeur par défaut.

# PRESETS
22 presets, chacun sa vraie salle.
Batterie : Tight Club, Drum Room, Snare Chamber, Tiny Booth, Gated 80s, Power Snare.
Voix : Vocal Plate, Clear Vocal, Glitter Plate. Grandes salles : Disco Ballroom, Warm Hall, Cathedral.
Effets et nappes : Mirror Ball, Chrome Room, Dub Chamber, Velvet Pad, Afterparty, Frozen Floor...
Flèches de la barre du bas, ou clic sur le nom pour la liste.
CUSTOM (en bas à gauche) s'allume si tu modifies la salle : un clic remet celle du preset (SPACE reste).

# FREEZE
Au-dessus de ROOM. Clic : la queue tient à l'infini, rien de nouveau n'entre. Re-clic pour lâcher.
Clic maintenu : figé tant que tu tiens.
Allumé sur du silence, il attend le prochain son et le garde.

# ROOM : MAIN
ROOM ouvre tous les réglages, en trois onglets.
PREDELAY : l'attente avant la réverbe. DECAY : la durée de la queue (0,1 à 100 s). HIGH CUT : adoucit les aigus.
DEPTH : des premiers échos (proche) à la queue (loin).
MODE : Studio, Club, Ballroom, Plate, Mirror, Space ou Gate.
CLEAR : la queue recule, bande par bande, pendant que ton son joue, et revient dans les silences.
PREDELAY FREE ou calé sur le tempo (1/64 à 1/8). TAIL ON BYPASS : la queue finit de sonner après le bypass.

# ROOM : EARLY ET LATE
EARLY, les premiers échos : SIZE, CROSS (mélange gauche / droite), MOD RATE et MOD DEPTH (léger flottement), SEND (combien ils nourrissent la queue), DIFFUSION (échos nets ou nuage).
LATE, la queue : SIZE, CROSS, MOD RATE, MOD DEPTH. BASS MULT et HIGH MULT font durer le grave ou l'aigu plus ou moins longtemps, BASS XOVER et HIGH XOVER disent où ils commencent.

# À SAVOIR
Latence nulle, peu gourmand. Entrée mono ou stéréo, sortie stéréo.

# ASTUCES
Sur une caisse claire : Snare Chamber, SPACE vers 30 %.
Sur une voix : Clear Vocal, la réverbe s'efface quand tu chantes et revient entre les phrases.
Pour une transition : maintiens FREEZE sur la dernière note.
Mix trop flou ? Monte CLEAR avant de baisser SPACE.
"""

EN = """# IN A NUTSHELL
Ballroom is a reverb that makes room for your music.
Seven rooms, from a tiny booth to endless space, and CLEAR pulls the tail back where your sound plays.

# THE BIG KNOB
SPACE, from DRY to WET: the balance between your sound and the reverb.
At 0 % your sound is untouched; at 100 % you only hear the reverb, at about the same volume.
SPACE and the MIX knob in ROOM are the same setting.
Drag up / down, Shift = fine, double-click = default value.

# PRESETS
22 presets, each with its own real room.
Drums: Tight Club, Drum Room, Snare Chamber, Tiny Booth, Gated 80s, Power Snare.
Vocals: Vocal Plate, Clear Vocal, Glitter Plate. Big halls: Disco Ballroom, Warm Hall, Cathedral.
Effects and pads: Mirror Ball, Chrome Room, Dub Chamber, Velvet Pad, Afterparty, Frozen Floor...
Use the arrows in the bottom bar, or click the name for the list.
CUSTOM (bottom left) lights up when you change the room: click it to get the preset's room back (SPACE stays).

# FREEZE
Above ROOM. Click: the tail holds forever and nothing new comes in. Click again to let go.
Press and hold: frozen only while you hold it.
Switched on over silence, it waits for the next sound and holds that.

# ROOM: MAIN
ROOM opens every setting, in three tabs.
PREDELAY: the wait before the reverb. DECAY: how long the tail lasts (0.1 to 100 s). HIGH CUT: softens the highs.
DEPTH: from the early echoes (close) to the tail (far).
MODE: Studio, Club, Ballroom, Plate, Mirror, Space or Gate.
CLEAR: the tail steps back, band by band, while your sound plays, and blooms back in the gaps.
PREDELAY FREE or synced to the tempo (1/64 to 1/8). TAIL ON BYPASS: the tail rings out after bypass.

# ROOM: EARLY AND LATE
EARLY, the first echoes: SIZE, CROSS (left / right blend), MOD RATE and MOD DEPTH (a gentle wobble), SEND (how much they feed the tail), DIFFUSION (clear echoes or a cloud).
LATE, the tail: SIZE, CROSS, MOD RATE, MOD DEPTH. BASS MULT and HIGH MULT make the lows or highs ring longer or shorter; BASS XOVER and HIGH XOVER set where they start.

# GOOD TO KNOW
Zero latency, light on CPU. Mono or stereo in, stereo out.

# TIPS
On a snare: Snare Chamber, SPACE around 30 %.
On vocals: Clear Vocal, the reverb ducks while you sing and comes back between phrases.
For a transition: hold FREEZE on the last note.
Mix too washy? Raise CLEAR before lowering SPACE.
"""

NOTES = """config built in: plugins/ballroom/Source/BallroomProcessor.cpp:bl::(anonymous namespace)::makeConfig  (editor: BallroomEditor.cpp:BallroomEditor::BallroomEditor and RoomPanel)
unsure: 'at about the same volume' at 100 % - DECISIONS (test2) says each preset is within +-4.5 dB of the dry at 100 %.
unsure: on screen, EARLY and LATE both have knobs captioned SIZE / CROSS / MOD RATE / MOD DEPTH (same captions, different tabs) - written that way.
unsure: the FREEZE pill on the front is hidden while ROOM is open; ROOM has its own FREEZE selector on the LATE tab (mentioned only as 'above ROOM').
unsure: FREEZE armed state (waits for the next sound) - code: under -80 dB of tail it waits for a sound above -60 dBFS, lets it in 0.4 s, then holds (simplified).
unsure: preset families grouped by me from their mode / decay (not an official grouping); a preset leaves FREEZE as it is (no preset has a freeze key) - not mentioned.
unsure: the MAIN tab's decay curve view (LOW / MID / HIGH) is not described, to keep it short.
unsure: tips are suggestions, not tested settings."""
