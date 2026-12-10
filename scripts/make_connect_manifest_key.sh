#!/usr/bin/env bash
# Creates the RSA-3072 key that signs Groove Knobs Connect's manifest, once.
#
#   scripts/make_connect_manifest_key.sh [<private key file>]
#
# - private key (PEM): ~/.config/groove-knobs/connect_manifest_key.pem by
#   default, mode 600, never in a repository. Its content goes into the site's
#   CONNECT_MANIFEST_KEY variable (Vercel, multi-line value; or the same text
#   in base64 on one line).
# - public key: its modulus is written into apps/connect/Source/ManifestKey.h
#   (manifestModulusHex), then rebuild Connect.
# An existing key file is reused (only the header is rewritten): changing the
# key means every installed Connect refuses the new manifests.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
KEY="${1:-$HOME/.config/groove-knobs/connect_manifest_key.pem}"
HDR="$ROOT/apps/connect/Source/ManifestKey.h"
if [[ ! -f "$KEY" ]]; then
  mkdir -p "$(dirname "$KEY")"
  ( umask 077; openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out "$KEY" )
  echo "New private key: $KEY (keep it secret, back it up)"
fi
MOD="$(openssl rsa -in "$KEY" -noout -modulus | sed 's/^Modulus=//' | tr 'A-F' 'a-f')"
EXP="$(openssl rsa -in "$KEY" -noout -text 2>/dev/null | sed -nE 's/^(publicExponent|Exponent): [0-9]+ \(0x([0-9a-fA-F]+)\).*/\2/p' | head -1)"
[[ -n "$MOD" && -n "$EXP" ]] || { echo "cannot read the key"; exit 1; }
sed -i '' -E "s/(manifestModulusHex = )\"[0-9a-f]*\"/\1\"$MOD\"/; s/(manifestExponentHex = )\"[0-9a-f]*\"/\1\"$EXP\"/" "$HDR"
grep -q "$MOD" "$HDR" || { echo "could not write $HDR"; exit 1; }
echo "Public key written to $HDR (${#MOD} hex digits). Rebuild Connect."
echo "Vercel: CONNECT_MANIFEST_KEY = the content of $KEY"
