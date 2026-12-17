#!/usr/bin/env bash
# Rebuilds SPOTLIGHT's Lumi from Alan's magenta-screen sheets (2026-12-17,
# plugins/spotlight/Assets/source/, 4 x 4 poses each, 704 x 704)
# -> plugins/spotlight/Assets/lumi_0..111.png (+ fx_0..7.png, app_icon.png):
#   0..7     asleep, head nodding (knob at 0)
#   8..10    opens an eye, wakes up
#   11..15   lights up, happier and happier, arms open (knob going up)
#   16..23   dance: steps and kicks (knob high, on the beat)
#   24..31   dance: disco pointing
#   32..39   full turn round (front, side, back, side, front)
#   40..47   hype: hands clapping over the head (knob at the top)
#   48..55   sings into a microphone (voice present)
#   56..63   squints at an "s" (de-esser): neutral, smug, eyes shut tight, shaking, back
#   64..71   sweating more and more, flaps shaking (limiter squashing)
#   72..79   surprised, jumps, lands happy (a strong attack)
#   80..87   waves hello (editor opening)
#   88..95   star eyes, sparkles (a preset chosen / delight)
#   96..103  turns his back, light off, flap down (bypass on)
#   104..111 turns back to face you, winks (bypass off)
# fx_0..7 (the particles in the beam): sparkle, star, dot, diamond, disco
# ball, note, burst, heart. The beams of the last sheet are drawn by the code
# (a soft gradient does not survive a magenta key).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
S=plugins/spotlight/Assets/source
OUT=plugins/spotlight/Assets
ICON_FRAME=15 # lit up, arms open
PY="${PYTHON:-$ROOT/../monster-assets/vendor/trellis-mac/.venv/bin/python}"
[ -x "$PY" ] || PY=python3

rm -f "$OUT"/lumi_*.png "$OUT"/fx_*.png
"$PY" tools/sprites.py "$OUT" --key magenta --prefix lumi --height 360 --icon "$ICON_FRAME" \
  --contact "$S/lumi_frames_planche.jpg" \
  "$S/lumi_sommeil_reveil.png@4x4" "$S/lumi_danse.png@4x4" "$S/lumi_demi_tour_hype.png@4x4" \
  "$S/lumi_chant_plisse.png@4x4" "$S/lumi_sueur_surprise.png@4x4" "$S/lumi_coucou_etoiles.png@4x4" \
  "$S/lumi_bypass.png@4x4"
TMP="$(mktemp -d)"
"$PY" tools/sprites.py "$TMP" --key magenta --prefix fx --height 120 "$S/lumi_faisceau_particules.png@4x4:8,9,10,11,12,13,14,15" >/dev/null
mv "$TMP"/fx_*.png "$OUT/"
rm -rf "$TMP"
