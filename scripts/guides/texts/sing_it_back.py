FR = """# EN DEUX MOTS
Sing It Back fait de ta voix une foule : jusqu'à 12 chanteurs qui chantent avec toi, dans la tonalité du morceau.
Mets-le sur une voix seule (piste de chant, a cappella), pas sur un mix complet.

# CROWD, LE GROS BOUTON
De SOLO (0 % : ta voix seule, intacte) à CROWD (100 % : la foule devant).
En montant, les chanteurs arrivent un par un. Dès 30 %, ta voix recule doucement et reste un guide à 100 %.
Départ à 25 % : deux ou trois voix.
Glisser haut/bas ; Shift (ou Cmd) = fin ; double-clic = retour à 25 % ; clic droit = menu.

# PAS DE PRESETS
Pas de barre de presets ici : chaque réglage part d'une bonne valeur et tout est sauvé avec ton projet.
Pour changer de caractère d'un coup, passe par STYLE.

# LA BARRE DU BAS
KEY : la tonalité. Les flèches montent ou descendent d'un demi-ton ; clic sur le nom = la liste, et le choix Do Ré Mi ou C D E.
SCALE : la gamme (Major, Minor, Dorian, Mixolydian, Penta major, Penta minor).
SNAP (ON par défaut) : les harmonies restent sur les notes de la gamme. OFF : intervalles fixes.
LISTEN : écoute ce qui entre pendant environ 8 mesures, puis règle KEY et SCALE (Major ou Minor). Re-clic pour arrêter.
NOTE : la note que tu chantes.

# AUTOUR DU BOUTON
STYLE : Club (par défaut), Gospel (accords empilés), Stadium (foule qui scande), Choir (chœur serré et juste), Kids (une octave au-dessus), Giants (une octave en dessous), Robots (accords raides façon auto-tune, voulu).
HARMONY : Unison (par défaut, tout le monde sur ta mélodie), Auto (la tierce de la gamme), Octaves, Thirds, Fifths, Fourths. En Unison, les harmonies des styles chantent la mélodie.
RESPONSE : Together, ou la foule te renvoie ta phrase 1/2 bar ou 1 bar plus tard.
VOICES : 4, 8 (par défaut) ou 12 chanteurs au maximum.
VOL : volume de sortie, de muet à +12 dB.

# LE PANNEAU •••
Le bouton ••• en bas à droite ouvre CROWD SETTINGS :
SPREAD : la largeur stéréo. HUMAN : décalages, désaccords, vibratos variés.
DROPS : de temps en temps une voix décroche une seconde.
ROOM : la reverb de la foule (ta voix reste sèche) ; ROOM SIZE : Small, Club, Stadium.
HARMONY FROM : Audio, ou MIDI : les notes tenues sur une piste MIDI envoyée au plug-in choisissent les notes de la foule.

# LE PANNEAU VOICES
Le bouton VOICES ouvre les 12 voix. Pour chacune : sa partie (Style, Unison, tierce, quarte, quinte, octave, au-dessus + ou en dessous -, Muted), son niveau (fader), PAN, TIMBRE (+ plus petite et claire, - plus grande et sombre).
S : l'écouter seule. Le voyant s'allume quand elle chante.
Reset remet tout ; × ferme ; double-clic = valeur par défaut.

# À SAVOIR
Latence d'environ 21 ms, compensée par le DAW.
RESPONSE suit le tempo du DAW (120 BPM sans tempo) ; à tempo très lent, la foule répond au bout de 8 s au plus.
HARMONY FROM MIDI : dans Logic, la version AU ne reçoit pas de MIDI.

# ASTUCES
Sur un refrain : CROWD vers 70 %, STYLE Stadium.
Call & response : RESPONSE 1 bar, CROWD à fond.
Chœur gospel : STYLE Gospel avec HARMONY Auto.
Pas sûr de la tonalité ? LISTEN pendant un couplet.
"""

EN = """# IN A NUTSHELL
Sing It Back turns your voice into a crowd: up to 12 singers joining in, in the song's key.
Use it on a single voice (a vocal track, an a cappella), not on a full mix.

# CROWD, THE BIG KNOB
From SOLO (0 %: your voice alone, untouched) to CROWD (100 %: the crowd up front).
As you turn it up, singers join one by one. From 30 %, your voice gently steps back and stays as a guide at 100 %.
It starts at 25 %: two or three voices.
Drag up/down; Shift (or Cmd) = fine; double-click = back to 25 %; right-click = menu.

# NO PRESETS
There is no preset bar here: every setting starts at a good value, and everything is saved with your project.
To change the whole character at once, use STYLE.

# THE BOTTOM BAR
KEY: the song's key. The arrows move it a semitone; click the name for the list, and to pick Do Ré Mi or C D E note names.
SCALE: Major, Minor, Dorian, Mixolydian, Penta major, Penta minor.
SNAP (ON by default): harmonies stay on the notes of the scale. OFF: fixed intervals.
LISTEN: listens to the input for about 8 bars, then sets KEY and SCALE (Major or Minor). Click again to stop.
NOTE: the note you are singing.

# AROUND THE KNOB
STYLE: Club (default), Gospel (stacked chords), Stadium (a chanting crowd), Choir (tight and in tune), Kids (an octave up), Giants (an octave down), Robots (stiff auto-tuned chords, on purpose).
HARMONY: Unison (default, everyone on your melody), Auto (the scale's third), Octaves, Thirds, Fifths, Fourths. In Unison, the styles' harmony parts sing the melody.
RESPONSE: Together, or the crowd sings your phrase back 1/2 bar or 1 bar later.
VOICES: 4, 8 (default) or 12 singers at most.
VOL: output level, from silent to +12 dB.

# THE ••• PANEL
The ••• button, bottom right, opens CROWD SETTINGS:
SPREAD: stereo width. HUMAN: looser timing, tuning and vibrato.
DROPS: now and then a voice drops out for a second.
ROOM: reverb on the crowd only (your voice stays dry); ROOM SIZE: Small, Club, Stadium.
HARMONY FROM: Audio, or MIDI: notes held on a MIDI track sent to the plug-in pick the crowd's notes.

# THE VOICES PANEL
The VOICES button opens all 12 voices. For each one: its part (Style, Unison, a third, fourth, fifth or octave up + or down -, Muted), its level (fader), PAN, TIMBRE (+ smaller and brighter, - bigger and darker).
S: hear it alone. Its light shows when it sings.
Reset sets them all back; × closes; double-click = default value.

# GOOD TO KNOW
About 21 ms of latency, compensated by your DAW.
RESPONSE follows the DAW tempo (120 BPM if there is none); at very slow tempos the crowd answers after 8 s at most.
HARMONY FROM MIDI: in Logic, the AU version gets no MIDI.

# TIPS
On a chorus: CROWD around 70 %, STYLE Stadium.
Call and response: RESPONSE 1 bar, CROWD all the way up.
Gospel choir: STYLE Gospel with HARMONY Auto.
Not sure of the key? Hit LISTEN during a verse.
"""

NOTES = """config built in: plugins/sing_it_back/Source/SingItBackProcessor.cpp:makeConfig()  (anonymous namespace, sib)
unsure:
- README says the lead steps back from 40 % to -10 dB; the code (SingItBackDsp::leadDb) says from 30 % down to -18 dB at 100 %. Text follows the code ("from 30 %"), without the dB figure.
- LISTEN analyses the plug-in's INPUT (the voice on that track), while its tooltip says "hears the music". The text says "the input". Does it find the key reliably on a solo voice?
- "Gospel (stacked chords)": the stacked harmonies only sound when HARMONY is not Unison (default). Covered by one line ("In Unison, the styles' harmony parts sing the melody") and by the tip "Gospel + HARMONY Auto".
- SNAP OFF = "fixed intervals" (fixed semitone sizes, Auto = 3 or 4 semitones). Kept short.
- Part names on screen are "3rd +", "4th +", "5th +", "8ve +", "3rd -", "5th -", "8ve -" (the minus is U+2212); written in words in the text. Only 4th exists upwards (no "4th -"): the text says "a third, fourth, fifth or octave up or down", slightly loose.
- No preset bar (hasPresetParameter = false): the bottom plaque is the scale bar. Right-click menu on the big knob = "Reset to 0 %" (BigKnob), while double-click returns to 25 %.
- The "•••" panel's title on screen is "CROWD SETTINGS"; the button tooltip is "More settings". Not mentioned: the mascot Sugar and the singing silhouettes.
- HARMONY FROM MIDI: one note per voice, in turn from the lowest, in the octave nearest the sung note; nothing held = as Audio. Not detailed in the text (space).
- "the AU version gets no MIDI in Logic" comes from DECISIONS (AU type aufx, like Head Spin)."""
