#!/usr/bin/env bash
# Builds dist/<Plugin>-<version>-macOS.pkg (universal VST3 + AU + app), and
# dist/<Plugin>-<version>-macOS-bundles.zip (+ .sha256): the signed, notarised
# and stapled VST3 + AU bundles alone, for Groove Knobs Connect's transparent
# updates (apps/connect/README.md). The .pkg's SHA-256 goes to <pkg>.sha256.
#
#   [TEST_SUFFIX=test1] [PKG_DOMAIN=home|system|both] scripts/make_installer_mac.sh [--skip-build] [FF|BT|BW|PP|SIB|KL|SL|CR|HS|BL|DC|HU]
#
# PKG_DOMAIN (default home): where the .pkg installs. home = for this user only,
# no administrator password: ~/Library/Audio/Plug-Ins/{VST3,Components} and
# ~/Applications (Installer relocates the component packages' /Library and
# /Applications under the home folder), the folders Connect updates in place.
# system = /Library and /Applications as before 0.1.13 (password asked);
# both = Installer lets the user choose.
#   FF = French Filter (default), BT = Boogie Trio, BW = Backwash, PP = Pew Pew,
#   SIB = Sing It Back, KL = Kick Lock, SL = Slapper, CR = Crackle, HS = Head Spin, BL = Ballroom,
#   DC = Daft Chunk, HU = Hands Up
#
# Signing: the "Developer ID Application" and "Developer ID Installer"
# certificates are found in the keychain automatically (or set DEV_ID_APP /
# DEV_ID_INSTALLER). Notarisation uses the keychain profile NOTARY_PROFILE
# (default "groovy-knobs", created once by Alan with
#   xcrun notarytool store-credentials groovy-knobs --apple-id <email> --team-id <TEAMID>
# ). The plug-ins and the app themselves are notarised and stapled before
# packaging (so they also pass Gatekeeper when copied by hand), then the .pkg
# when a "Developer ID Installer" certificate is there. Without certificates the package is ad-hoc signed: fine on your own Macs,
# blocked by Gatekeeper on others. UNSIGNED=1 forces the ad-hoc build.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ids="$ROOT/cmake/GrooveIds.cmake"
# Reads a value from GrooveIds.cmake, expanding ${OTHER_VARIABLES} it references.
get() {
  local v; v="$(sed -nE "s/^set\($1 +\"([^\"]*)\".*/\1/p" "$ids")"
  while [[ "$v" =~ \$\{([A-Z0-9_]+)\} ]]; do
    local name="${BASH_REMATCH[1]}"
    v="${v//\$\{$name\}/$(get "$name")}"
  done
  printf '%s' "$v"
}
# Developer ID identities from the keychain, unless given
if [[ "${UNSIGNED:-0}" != 1 ]]; then
  : "${DEV_ID_APP:=$(security find-identity -v -p codesigning 2>/dev/null | sed -nE 's/.*"(Developer ID Application: [^"]+)".*/\1/p' | head -1)}"
  : "${DEV_ID_INSTALLER:=$(security find-identity -v 2>/dev/null | sed -nE 's/.*"(Developer ID Installer: [^"]+)".*/\1/p' | head -1)}"
  : "${NOTARY_PROFILE:=groovy-knobs}"
else
  DEV_ID_APP=""; DEV_ID_INSTALLER=""; NOTARY_PROFILE=""
fi
SKIP_BUILD=0; P=FF
for a in "$@"; do
  case "$a" in
    --skip-build) SKIP_BUILD=1 ;;
    FF|BT|BW|PP|SIB|KL|SL|CR|HS|BL|DC|HU) P="$a" ;;
    *) echo "unknown argument: $a"; exit 2 ;;
  esac
done
VERSION="$(get ${P}_VERSION)"
BUNDLE_ID="$(get ${P}_BUNDLE_ID)"
PREFIX="$(get GK_BUNDLE_ID_PREFIX)"
PRODUCT="$(get ${P}_PRODUCT_NAME)"
case "$P" in
  FF) DIR=french_filter; TARGET=FrenchFilter; RES="$ROOT/installer/mac" ;;
  BT) DIR=boogie_trio;   TARGET=BoogieTrio;   RES="$ROOT/installer/mac/boogie_trio" ;;
  BW) DIR=backwash;      TARGET=Backwash;     RES="$ROOT/installer/mac/backwash" ;;
  PP) DIR=pew_pew;       TARGET=PewPew;       RES="$ROOT/installer/mac/pew_pew" ;;
  SIB) DIR=sing_it_back; TARGET=SingItBack;   RES="$ROOT/installer/mac/sing_it_back" ;;
  KL) DIR=kick_lock;     TARGET=KickLock;     RES="$ROOT/installer/mac/kick_lock" ;;
  SL) DIR=slapper;       TARGET=Slapper;      RES="$ROOT/installer/mac/slapper" ;;
  CR) DIR=crackle;       TARGET=Crackle;      RES="$ROOT/installer/mac/crackle" ;;
  HS) DIR=headspin;      TARGET=HeadSpin;     RES="$ROOT/installer/mac/headspin" ;;
  BL) DIR=ballroom;      TARGET=Ballroom;     RES="$ROOT/installer/mac/ballroom" ;;
  DC) DIR=daft_chunk;    TARGET=DaftChunk;    RES="$ROOT/installer/mac/daft_chunk" ;;
  HU) DIR=hands_up;      TARGET=HandsUp;      RES="$ROOT/installer/mac/hands_up" ;;
esac
FILE_NAME="${PRODUCT// /}"   # "French Filter" -> FrenchFilter

[[ "$SKIP_BUILD" == 1 ]] || "$ROOT/scripts/build_mac.sh" --no-tests
ART="$ROOT/build-release/plugins/$DIR/${TARGET}_artefacts/Release"
WORK="$ROOT/build-release/installer-$P"
DIST="$ROOT/dist"
# TEST_SUFFIX=test3: a test build, dist/test/<Name>-<version>-test3-macOS.pkg, no zip —
# never written over a released package (a test build once replaced Slapper 0.1.6's)
if [[ -n "${TEST_SUFFIX:-}" ]]; then
  DIST="$ROOT/dist/test"
fi
PKG_NAME="$FILE_NAME-$VERSION${TEST_SUFFIX:+-$TEST_SUFFIX}-macOS"
rm -rf "$WORK"; mkdir -p "$WORK"/{vst3,au,app,res} "$DIST"

cp -R "$ART/VST3/$PRODUCT.vst3" "$WORK/vst3/"
cp -R "$ART/AU/$PRODUCT.component" "$WORK/au/"
cp -R "$ART/Standalone/$PRODUCT.app" "$WORK/app/"
BUNDLES=("$WORK/vst3/$PRODUCT.vst3" "$WORK/au/$PRODUCT.component" "$WORK/app/$PRODUCT.app")
# Kick Lock ships with Kick Lock Send (on the kick's track, sends its kicks to Kick Lock)
if [[ "$P" == KL ]]; then
  SEND="$(get KLS_PRODUCT_NAME)"
  SART="$ROOT/build-release/plugins/kick_lock_send/KickLockSend_artefacts/Release"
  cp -R "$SART/VST3/$SEND.vst3" "$WORK/vst3/"
  cp -R "$SART/AU/$SEND.component" "$WORK/au/"
  BUNDLES+=("$WORK/vst3/$SEND.vst3" "$WORK/au/$SEND.component")
fi

for b in "${BUNDLES[@]}"; do
  exe="$b/Contents/MacOS/$(basename "${b%.*}")"
  lipo -info "$exe" | grep -q "x86_64 arm64\|arm64 x86_64" || { echo "not universal: $b"; exit 1; }
  if [[ -n "${DEV_ID_APP:-}" ]]; then
    ent=()
    [[ "$b" == *.app ]] && ent=(--entitlements "$ROOT/installer/mac/standalone.entitlements")
    codesign --force --deep --timestamp --options runtime ${ent[@]+"${ent[@]}"} --sign "$DEV_ID_APP" "$b"
    codesign --verify --strict --deep "$b"
  else
    codesign --force --deep --sign - "$b"
  fi
done

# Notarise the bundles themselves and staple the ticket into each
if [[ -n "${DEV_ID_APP:-}" && -n "${NOTARY_PROFILE:-}" ]] && xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" >/dev/null 2>&1; then
  ( cd "$WORK" && rm -f bundles.zip && ditto -c -k --keepParent vst3 bundles-vst3.zip && ditto -c -k --keepParent au bundles-au.zip && ditto -c -k --keepParent app bundles-app.zip )
  for z in vst3 au app; do
    xcrun notarytool submit "$WORK/bundles-$z.zip" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$WORK/notary-$z.log"
    grep -q "status: Accepted" "$WORK/notary-$z.log" || { echo "notarisation of the $z bundle failed: xcrun notarytool log <id> --keychain-profile $NOTARY_PROFILE"; exit 1; }
    rm -f "$WORK/bundles-$z.zip"
  done
  for b in "${BUNDLES[@]}"; do
    xcrun stapler staple "$b"
  done
  spctl --assess --type execute -vv "$WORK/app/$PRODUCT.app" 2>&1 | head -3
fi

# Zip of the bundles for Connect's transparent updates: every VST3 / AU of the
# plug-in (Kick Lock + Kick Lock Send) at the top level, no app. ditto keeps
# the signatures and stapled tickets; Connect checks the zip's SHA-256 against
# the signed manifest, then each bundle's Developer ID / Team ID.
BUNDLES_ZIP="$DIST/$PKG_NAME-bundles.zip"
rm -rf "$WORK/bundles-zip" "$WORK/bundles-check" "$BUNDLES_ZIP" "$BUNDLES_ZIP.sha256"
mkdir -p "$WORK/bundles-zip" "$WORK/bundles-check"
for b in "${BUNDLES[@]}"; do
  [[ "$b" == *.app ]] || ditto "$b" "$WORK/bundles-zip/$(basename "$b")"
done
ditto -c -k "$WORK/bundles-zip" "$BUNDLES_ZIP"
# what Connect will do: extract with ditto, then check every bundle
ditto -x -k "$BUNDLES_ZIP" "$WORK/bundles-check"
TEAM_REQ='anchor apple generic and certificate leaf[subject.OU] = "J7424X5CN3"'
for b in "$WORK/bundles-check"/*; do
  codesign --verify --strict --deep "$b"
  if [[ -n "${DEV_ID_APP:-}" ]]; then
    codesign --verify --strict -R="$TEAM_REQ" "$b" || { echo "not signed by team J7424X5CN3: $b"; exit 1; }
  fi
done
shasum -a 256 "$BUNDLES_ZIP" | cut -d' ' -f1 | tr -d '\n' > "$BUNDLES_ZIP.sha256"
[[ -n "${DEV_ID_APP:-}" ]] || echo "NOTE: $BUNDLES_ZIP is ad-hoc signed: Connect will refuse it (Team ID check)."

# Where the .pkg installs (see the header): Installer's domains
case "${PKG_DOMAIN:-home}" in
  home)   DOMAINS='<domains enable_currentUserHome="true"/>'; PLUGINS_DIR='~/Library/Audio/Plug-Ins'; APPS_DIR='~/Applications' ;;
  system) DOMAINS='<domains enable_localSystem="true"/>'; PLUGINS_DIR='/Library/Audio/Plug-Ins'; APPS_DIR='/Applications' ;;
  both)   DOMAINS='<domains enable_currentUserHome="true" enable_localSystem="true"/>'; PLUGINS_DIR='/Library/Audio/Plug-Ins'; APPS_DIR='/Applications' ;;
  *) echo "PKG_DOMAIN must be home, system or both"; exit 2 ;;
esac

# Component packages; bundles must not be "relocated" to an existing copy.
component() { # name dir install-location
  local plist="$WORK/$1.plist"
  pkgbuild --analyze --root "$WORK/$2" "$plist" >/dev/null
  local i=0
  while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" >/dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$plist" 2>/dev/null \
      || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsVersionChecked false" "$plist" 2>/dev/null || true
    i=$((i + 1))
  done
  local extra=()
  [[ "$1" == "au" ]] && extra=(--scripts "$ROOT/installer/mac/scripts")
  pkgbuild --root "$WORK/$2" --component-plist "$plist" --install-location "$3" \
    --identifier "$BUNDLE_ID.$1" --version "$VERSION" ${extra[@]+"${extra[@]}"} "$WORK/$1.pkg"
}
component vst3 vst3 "/Library/Audio/Plug-Ins/VST3"
component au au "/Library/Audio/Plug-Ins/Components"
component app app "/Applications"

cp "$ROOT/installer/common/LICENSE.txt" "$RES/welcome.html" "$RES/conclusion.html" "$WORK/res/"
if [[ "${PKG_DOMAIN:-home}" == home ]]; then
  # the welcome pages name the folders: the user's ones
  sed -i '' -e 's#&rarr; /Library/#\&rarr; ~/Library/#g' -e 's#&rarr; /Applications#\&rarr; ~/Applications#g' "$WORK/res/welcome.html"
fi
sed -e "s/@VERSION@/$VERSION/g" -e "s/@BUNDLE_ID@/$BUNDLE_ID/g" -e "s/@BUNDLE_PREFIX@/$PREFIX/g" -e "s/@PRODUCT@/$PRODUCT/g" \
  -e "s#@DOMAINS@#$DOMAINS#" -e "s#@PLUGINS_DIR@#$PLUGINS_DIR#g" -e "s#@APPS_DIR@#$APPS_DIR#g" \
  "$ROOT/installer/mac/distribution.xml.in" > "$WORK/distribution.xml"

OUT="$DIST/$PKG_NAME.pkg"
sign=()
[[ -n "${DEV_ID_INSTALLER:-}" ]] && sign=(--sign "$DEV_ID_INSTALLER" --timestamp)
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" ${sign[@]+"${sign[@]}"} "$OUT"

if [[ -n "${DEV_ID_INSTALLER:-}" ]]; then
  pkgutil --check-signature "$OUT" | sed -n 1,4p
  if [[ -n "${NOTARY_PROFILE:-}" ]] && xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" >/dev/null 2>&1; then
    # Apple scans the package; "Accepted" or the script stops
    xcrun notarytool submit "$OUT" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$WORK/notary.log"
    grep -q "status: Accepted" "$WORK/notary.log" || { echo "notarisation failed: xcrun notarytool log <id> --keychain-profile $NOTARY_PROFILE"; exit 1; }
    xcrun stapler staple "$OUT"
    xcrun stapler validate "$OUT"
    spctl --assess --type install -vv "$OUT"
  else
    echo "NOTE: signed but NOT notarised (no notary profile \"$NOTARY_PROFILE\" in the keychain)."
  fi
fi

# Companion zip for the website: pkg + licences (not for test builds)
[[ -n "${TEST_SUFFIX:-}" ]] || ( cd "$DIST" && rm -f "$FILE_NAME-$VERSION-macOS.zip" && \
  cp "$ROOT/installer/common/"{LICENSE.txt,THIRD_PARTY_NOTICES.txt,LilitaOne-OFL.txt} . && \
  zip -q "$FILE_NAME-$VERSION-macOS.zip" "$FILE_NAME-$VERSION-macOS.pkg" LICENSE.txt THIRD_PARTY_NOTICES.txt LilitaOne-OFL.txt && \
  rm LICENSE.txt THIRD_PARTY_NOTICES.txt LilitaOne-OFL.txt )
# SHA-256 of the final (signed, stapled) .pkg, for the site's admin
shasum -a 256 "$OUT" | cut -d' ' -f1 | tr -d '\n' > "$OUT.sha256"
echo "Installer: $OUT (SHA-256 $(cat "$OUT.sha256"))"
echo "Bundles:   $BUNDLES_ZIP ($(stat -f %z "$BUNDLES_ZIP") bytes, SHA-256 $(cat "$BUNDLES_ZIP.sha256"))"
if [[ -z "${DEV_ID_APP:-}" ]]; then
  echo "NOTE: unsigned (ad-hoc) — fine for your own Macs, blocked by Gatekeeper for public download. See header of this script."
elif [[ -z "${DEV_ID_INSTALLER:-}" ]]; then
  echo "NOTE: plug-ins and app signed (Developer ID) and notarised, but the .pkg itself is not signed: a \"Developer ID Installer\" certificate is needed, or Gatekeeper warns when opening the package."
fi
