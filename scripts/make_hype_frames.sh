#!/usr/bin/env bash
# Rebuilds HANDS UP's Hype (since 12/2026 a firework rocket) from its green-screen
# poses (plugins/hands_up/Assets/source/hype_poses.png and hype_poses_2.png: Alan's
# two sheets in source/fusee/, recut by silhouette and put in the order below;
# the megaphone's sheets are in source/megaphone/)
# -> plugins/hands_up/Assets/hype_0..15.png + app_icon.png:
#   0..3   idle: standing; knees bent; standing; small hop
#   4..7   build-up: arms pumping low; higher; fast, mouth wide open; shaking, cheeks puffed
#   8..11  gap and drop: frozen, holding breath; crouching; jumping, both arms up; landing, arms up
#   12..15 cool down: sitting; fanning himself; eyes closed, relieved; standing, thumbs up
# plus the second sheet (source/hype_poses_2.png):
#   16..19 countdown: one, two, three, four fingers up
#   20..23 pads: clapping open; clapping, eyes shut; shouting, one hand; both hands
#   24..27 fist up; crouching, laughing; pointing at you; pointing to the side
#   28..31 asleep, sitting; surprised jump; hugging a record; showing a record
#
# Default: tools/sprites.py (Python: PIL + numpy + scipy, venv trellis-mac or
# $PYTHON). --cpp: the C++ tools/asset_prep instead (same options as Chunky's
# make_chunky_frames.sh); the app icon is then still made by sprites.py.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
S=plugins/hands_up/Assets/source
OUT=plugins/hands_up/Assets
ICON_FRAME=10 # jumping high, both arms up
PY="${PYTHON:-$ROOT/../monster-assets/vendor/trellis-mac/.venv/bin/python}"
[ -x "$PY" ] || PY=python3

rm -f "$OUT"/hype_*.png
if [ "${1:-}" = "--cpp" ]; then
  cmake --build "$ROOT/build" --target asset_prep >/dev/null
  TMP="$(mktemp -d)"
  all="0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15"
  build/tools/asset_prep/asset_prep_artefacts/Release/asset_prep "$TMP" --key-flat --flood-key --despill --height 400 --scale-to-first \
    "$S/hype_poses.png@4x4:$all" "$S/hype_poses_2.png@4x4:$all"
  for f in "$TMP"/mascot_*.png; do mv "$f" "$OUT/hype_${f##*/mascot_}"; done
  rm -rf "$TMP"
  TMP="$(mktemp -d)"
  "$PY" tools/sprites.py "$TMP" --prefix hype --height 400 --icon "$ICON_FRAME" "$S/hype_poses.png@4x4" >/dev/null
  mv "$TMP/app_icon.png" "$OUT/app_icon.png"
  rm -rf "$TMP"
else
  "$PY" tools/sprites.py "$OUT" --prefix hype --height 400 --icon "$ICON_FRAME" --strip-white-rim 8 \
    --contact "$S/hype_frames_planche.jpg" "$S/hype_poses.png@4x4" "$S/hype_poses_2.png@4x4"
fi
# the keying leaves see-through spots inside the character (the gloves, the
# eyes: near-white pixels): everything 3 px inside the silhouette is opaque
"$PY" - "$OUT" <<'PYEOF'
import sys, glob
import numpy as np
from PIL import Image
from scipy import ndimage
for f in sorted(glob.glob(sys.argv[1] + "/hype_*.png")):
    a = np.array(Image.open(f).convert("RGBA"))
    inner = ndimage.binary_erosion(a[..., 3] > 0, iterations=3)
    if (a[..., 3][inner] < 255).any():
        a[..., 3][inner] = 255
        Image.fromarray(a).save(f)
PYEOF
