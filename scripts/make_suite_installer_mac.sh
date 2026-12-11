#!/usr/bin/env bash
# Builds dist/GrooveKnobs-<version>-macOS.pkg: the whole suite in one installer.
#
#   [PKG_DOMAIN=home|system|both] scripts/make_suite_installer_mac.sh [--skip-build | --check-versions]
#   (--check-versions: only checks every plug-in is at the suite's version)
#
# PKG_DOMAIN (default home, as make_installer_mac.sh): home = for this user
# only, no administrator password, ~/Library/Audio/Plug-Ins and ~/Applications
# (Connect too: ~/Applications/Groove Knobs Connect.app, found there by
# ConnectLocation.h); system = /Library and /Applications; both = user's choice.
#
# Reuses each plug-in's component packages (VST3 / AU / app, their bundles
# already signed, notarised and stapled) made by make_installer_mac.sh, which
# is run for any plug-in whose packages are missing or of another version.
# One choice per plug-in, each with its three formats (Customize); all on.
# Plus Groove Knobs Connect (/Applications, on by default): its component
# package comes from make_connect_installer_mac.sh, run when it is missing or
# of another version.
# Signed with the Developer ID Installer certificate and notarised like the
# single installers (same NOTARY_PROFILE, see make_installer_mac.sh).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ids="$ROOT/cmake/GrooveIds.cmake"
get() {
  local v; v="$(sed -nE "s/^set\($1 +\"([^\"]*)\".*/\1/p" "$ids")"
  while [[ "$v" =~ \$\{([A-Z0-9_]+)\} ]]; do
    local name="${BASH_REMATCH[1]}"
    v="${v//\$\{$name\}/$(get "$name")}"
  done
  printf '%s' "$v"
}
SKIP_BUILD=0
[[ "${1:-}" == "--skip-build" ]] && SKIP_BUILD=1
if [[ "${UNSIGNED:-0}" != 1 ]]; then
  : "${DEV_ID_INSTALLER:=$(security find-identity -v 2>/dev/null | sed -nE 's/.*"(Developer ID Installer: [^"]+)".*/\1/p' | head -1)}"
  : "${NOTARY_PROFILE:=groovy-knobs}"
else
  DEV_ID_INSTALLER=""; NOTARY_PROFILE=""
fi

VERSION="$(get GK_SUITE_VERSION)"
case "${PKG_DOMAIN:-home}" in
  home)   DOMAINS='<domains enable_currentUserHome="true"/>'; PLUGINS_DIR='~/Library/Audio/Plug-Ins'; APPS_DIR='~/Applications' ;;
  system) DOMAINS='<domains enable_localSystem="true"/>'; PLUGINS_DIR='/Library/Audio/Plug-Ins'; APPS_DIR='/Applications' ;;
  both)   DOMAINS='<domains enable_currentUserHome="true" enable_localSystem="true"/>'; PLUGINS_DIR='/Library/Audio/Plug-Ins'; APPS_DIR='/Applications' ;;
  *) echo "PKG_DOMAIN must be home, system or both"; exit 2 ;;
esac
PREFIX="$(get GK_BUNDLE_ID_PREFIX)"
PLUGINS=(FF BT BW PP SIB KL SL CR HS BL DC HU)
for P in "${PLUGINS[@]}"; do
  [[ "$(get ${P}_VERSION)" == "$VERSION" ]] || { echo "$P is $(get ${P}_VERSION), the suite is $VERSION: align cmake/GrooveIds.cmake"; exit 1; }
done
[[ "${1:-}" == "--check-versions" ]] && exit 0

[[ "$SKIP_BUILD" == 1 ]] || "$ROOT/scripts/build_mac.sh" --no-tests
WORK="$ROOT/build-release/installer-suite"
DIST="$ROOT/dist"
rm -rf "$WORK"; mkdir -p "$WORK/res" "$DIST"

outline=""; choices=""; refs=""
for P in "${PLUGINS[@]}"; do
  SRC="$ROOT/build-release/installer-$P"
  # each plug-in's component packages, of this version (else make them)
  if ! grep -q "version=\"$VERSION\"" "$SRC/distribution.xml" 2>/dev/null || [[ ! -f "$SRC/vst3.pkg" ]]; then
    "$ROOT/scripts/make_installer_mac.sh" --skip-build "$P"
  fi
  PRODUCT="$(get ${P}_PRODUCT_NAME)"
  BUNDLE_ID="$(get ${P}_BUNDLE_ID)"
  KIND="effet audio"; [[ "$P" == PP || "$P" == SL || "$P" == DC || "$P" == HU ]] && KIND="instrument"; [[ "$P" == KL ]] && KIND="effet audio, avec Kick Lock Send"
  outline+="        <line choice=\"$P\">
            <line choice=\"$P-vst3\"/>
            <line choice=\"$P-au\"/>
            <line choice=\"$P-app\"/>
        </line>
"
  choices+="    <choice id=\"$P\" title=\"$PRODUCT\" description=\"$PRODUCT $VERSION ($KIND) : VST3, Audio Unit, application\"/>
    <choice id=\"$P-vst3\" title=\"VST3\" description=\"$PRODUCT.vst3 → $PLUGINS_DIR/VST3\"><pkg-ref id=\"$BUNDLE_ID.vst3\"/></choice>
    <choice id=\"$P-au\" title=\"Audio Unit\" description=\"$PRODUCT.component → $PLUGINS_DIR/Components (Live, Logic, GarageBand)\"><pkg-ref id=\"$BUNDLE_ID.au\"/></choice>
    <choice id=\"$P-app\" title=\"Application\" description=\"$PRODUCT.app → $APPS_DIR\"><pkg-ref id=\"$BUNDLE_ID.app\"/></choice>
"
  for f in vst3 au app; do
    cp "$SRC/$f.pkg" "$WORK/$P-$f.pkg"
    refs+="    <pkg-ref id=\"$BUNDLE_ID.$f\" version=\"$VERSION\">$P-$f.pkg</pkg-ref>
"
  done
done

# Groove Knobs Connect (the app the plug-ins' update button opens)
CONNECT_VERSION="$(get CONNECT_VERSION)"
CONNECT_ID="$(get CONNECT_BUNDLE_ID)"
CSRC="$ROOT/build-release/installer-connect"
if ! grep -q "version=\"$CONNECT_VERSION\"" "$CSRC/distribution.xml" 2>/dev/null || [[ ! -f "$CSRC/connect.pkg" ]]; then
  "$ROOT/scripts/make_connect_installer_mac.sh" --skip-build
fi
cp "$CSRC/connect.pkg" "$WORK/connect.pkg"
outline+="        <line choice=\"connect\"/>
"
choices+="    <choice id=\"connect\" title=\"Groove Knobs Connect\" description=\"Groove Knobs Connect $CONNECT_VERSION : installe, met à jour et désinstalle les plugins → $APPS_DIR\"><pkg-ref id=\"$CONNECT_ID.app\"/></choice>
"
refs+="    <pkg-ref id=\"$CONNECT_ID.app\" version=\"$CONNECT_VERSION\">connect.pkg</pkg-ref>
"

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Groove Knobs $VERSION — by LALZIN, with groove and love</title>
    <organization>$PREFIX</organization>
    $DOMAINS
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <welcome file="welcome.html" mime-type="text/html"/>
    <license file="LICENSE.txt" mime-type="text/plain"/>
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <allowed-os-versions><os-version min="10.13"/></allowed-os-versions>
    <choices-outline>
$outline    </choices-outline>
$choices$refs</installer-gui-script>
EOF
cp "$ROOT/installer/common/LICENSE.txt" "$ROOT/installer/mac/suite/welcome.html" "$ROOT/installer/mac/suite/conclusion.html" "$WORK/res/"
if [[ "${PKG_DOMAIN:-home}" == home ]]; then
  sed -i '' -e 's#&rarr; /Library/#\&rarr; ~/Library/#g' -e 's#&rarr; /Applications#\&rarr; ~/Applications#g' \
    -e 's#(dans /Applications)#(dans ~/Applications)#' "$WORK/res/welcome.html"
fi

OUT="$DIST/GrooveKnobs-$VERSION-macOS.pkg"
sign=()
[[ -n "${DEV_ID_INSTALLER:-}" ]] && sign=(--sign "$DEV_ID_INSTALLER" --timestamp)
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" ${sign[@]+"${sign[@]}"} "$OUT"

if [[ -n "${DEV_ID_INSTALLER:-}" && -n "${NOTARY_PROFILE:-}" ]] && xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" >/dev/null 2>&1; then
  xcrun notarytool submit "$OUT" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$WORK/notary.log"
  grep -q "status: Accepted" "$WORK/notary.log" || { echo "notarisation failed: xcrun notarytool log <id> --keychain-profile $NOTARY_PROFILE"; exit 1; }
  xcrun stapler staple "$OUT"
  xcrun stapler validate "$OUT"
  spctl --assess --type install -vv "$OUT"
else
  echo "NOTE: not signed / notarised (no Developer ID Installer certificate or notary profile)."
fi

# Companion zip for the website: pkg + licences
( cd "$DIST" && rm -f "GrooveKnobs-$VERSION-macOS.zip" && \
  cp "$ROOT/installer/common/"{LICENSE.txt,THIRD_PARTY_NOTICES.txt,LilitaOne-OFL.txt} . && \
  zip -q "GrooveKnobs-$VERSION-macOS.zip" "GrooveKnobs-$VERSION-macOS.pkg" LICENSE.txt THIRD_PARTY_NOTICES.txt LilitaOne-OFL.txt && \
  rm LICENSE.txt THIRD_PARTY_NOTICES.txt LilitaOne-OFL.txt )
shasum -a 256 "$OUT" | cut -d' ' -f1 | tr -d '\n' > "$OUT.sha256"
echo "Installer: $OUT (SHA-256 $(cat "$OUT.sha256"))"
