#!/usr/bin/env bash
# Regenerates apps/connect/assets/*.png from web-assets/ (WebP, which JUCE
# cannot decode) with macOS sips. Run after a plug-in's web images change,
# then commit the PNGs (they are embedded with juce_add_binary_data).
#   scripts/prepare_connect_assets.sh [path/to/groove-knobs-icon-512.webp]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/web-assets"
OUT="$ROOT/apps/connect/assets"
mkdir -p "$OUT/plugins"
png() { # in out max-size
  sips -s format png -Z "$3" "$1" --out "$2" >/dev/null
}
for d in "$SRC"/*/; do
  slug="$(basename "$d")"
  [[ -f "$d/icon-512.webp" ]] || continue
  png "$d/icon-512.webp" "$OUT/plugins/${slug}_icon.png" 256
  [[ -f "$d/mascot.webp" ]] && png "$d/mascot.webp" "$OUT/plugins/${slug}_mascot.png" 400
  [[ -f "$d/ui-hero.webp" ]] && png "$d/ui-hero.webp" "$OUT/plugins/${slug}_hero.png" 760
done
png "$SRC/groove-knobs-banner.webp" "$OUT/banner.png" 1400
ICON="${1:-$ROOT/web-assets/groove-knobs-icon-512.webp}"
[[ -f "$ICON" ]] || ICON="$ROOT/../groove-knobs/web-assets/groove-knobs-icon-512.webp"
png "$ICON" "$OUT/suite_icon.png" 512
ls -la "$OUT" "$OUT/plugins" | tail -n +1
