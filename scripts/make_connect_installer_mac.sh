#!/usr/bin/env bash
# Builds dist/GrooveKnobsConnect-<version>-macOS.pkg: Groove Knobs Connect
# (the app that installs / updates / uninstalls the plug-ins) in /Applications.
#
#   [UNSIGNED=1] [BUILD=<build dir>] scripts/make_connect_installer_mac.sh [--skip-build]
#
# Same signing and notarisation as make_installer_mac.sh (Developer ID
# Application + Installer from the keychain, NOTARY_PROFILE, default
# "groovy-knobs"). Leaves build-release/installer-connect/connect.pkg, the
# component package that make_suite_installer_mac.sh puts in the suite.
# The install location is fixed (/Applications/Groove Knobs Connect.app): the
# plug-ins look for it there (apps/connect/Source/ConnectLocation.h).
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
if [[ "${UNSIGNED:-0}" != 1 ]]; then
  : "${DEV_ID_APP:=$(security find-identity -v -p codesigning 2>/dev/null | sed -nE 's/.*"(Developer ID Application: [^"]+)".*/\1/p' | head -1)}"
  : "${DEV_ID_INSTALLER:=$(security find-identity -v 2>/dev/null | sed -nE 's/.*"(Developer ID Installer: [^"]+)".*/\1/p' | head -1)}"
  : "${NOTARY_PROFILE:=groovy-knobs}"
else
  DEV_ID_APP=""; DEV_ID_INSTALLER=""; NOTARY_PROFILE=""
fi
SKIP_BUILD=0
[[ "${1:-}" == "--skip-build" ]] && SKIP_BUILD=1

VERSION="$(get CONNECT_VERSION)"
BUNDLE_ID="$(get CONNECT_BUNDLE_ID)"
PREFIX="$(get GK_BUNDLE_ID_PREFIX)"
PRODUCT="$(get CONNECT_PRODUCT_NAME)"
BUILD="${BUILD:-$ROOT/build-release}"

if [[ "$SKIP_BUILD" != 1 ]]; then
  cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
  cmake --build "$BUILD" --target GrooveKnobsConnect --parallel
fi
APP="$BUILD/apps/connect/GrooveKnobsConnect_artefacts/Release/$PRODUCT.app"
[[ -d "$APP" ]] || { echo "missing $APP (build it first)"; exit 1; }
WORK="$BUILD/installer-connect"
DIST="$ROOT/dist"
rm -rf "$WORK"; mkdir -p "$WORK/app" "$WORK/res" "$DIST"
cp -R "$APP" "$WORK/app/"
B="$WORK/app/$PRODUCT.app"

if [[ -z "${UNSIGNED_ARCH_OK:-}" ]]; then
  lipo -info "$B/Contents/MacOS/$PRODUCT" | grep -q "x86_64 arm64\|arm64 x86_64" || { echo "not universal: $B (UNSIGNED_ARCH_OK=1 for a local test)"; exit 1; }
fi
if [[ -n "${DEV_ID_APP:-}" ]]; then
  # hardened runtime; Connect needs no entitlement (network client only)
  codesign --force --deep --timestamp --options runtime --sign "$DEV_ID_APP" "$B"
  codesign --verify --strict --deep "$B"
else
  codesign --force --deep --sign - "$B"
fi

# Notarise the app itself and staple it (it also passes Gatekeeper when copied by hand)
if [[ -n "${DEV_ID_APP:-}" && -n "${NOTARY_PROFILE:-}" ]] && xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" >/dev/null 2>&1; then
  ( cd "$WORK" && ditto -c -k --keepParent app connect-app.zip )
  xcrun notarytool submit "$WORK/connect-app.zip" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$WORK/notary-app.log"
  grep -q "status: Accepted" "$WORK/notary-app.log" || { echo "notarisation of the app failed: xcrun notarytool log <id> --keychain-profile $NOTARY_PROFILE"; exit 1; }
  rm -f "$WORK/connect-app.zip"
  xcrun stapler staple "$B"
fi

# Component package, never relocated to another copy of the app
plist="$WORK/app.plist"
pkgbuild --analyze --root "$WORK/app" "$plist" >/dev/null
/usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$plist" 2>/dev/null \
  || /usr/libexec/PlistBuddy -c "Add :0:BundleIsRelocatable bool false" "$plist"
/usr/libexec/PlistBuddy -c "Set :0:BundleIsVersionChecked false" "$plist" 2>/dev/null || true
pkgbuild --root "$WORK/app" --component-plist "$plist" --install-location "/Applications" \
  --identifier "$BUNDLE_ID.app" --version "$VERSION" "$WORK/connect.pkg"

cp "$ROOT/installer/common/LICENSE.txt" "$ROOT/installer/mac/connect/welcome.html" "$ROOT/installer/mac/connect/conclusion.html" "$WORK/res/"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$PRODUCT $VERSION — by LALZIN, with groove and love</title>
    <organization>$PREFIX</organization>
    <domains enable_localSystem="true"/>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <welcome file="welcome.html" mime-type="text/html"/>
    <license file="LICENSE.txt" mime-type="text/plain"/>
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <allowed-os-versions><os-version min="10.13"/></allowed-os-versions>
    <choices-outline><line choice="connect"/></choices-outline>
    <choice id="connect" title="$PRODUCT" description="$PRODUCT.app → /Applications"><pkg-ref id="$BUNDLE_ID.app"/></choice>
    <pkg-ref id="$BUNDLE_ID.app" version="$VERSION">connect.pkg</pkg-ref>
</installer-gui-script>
XML

OUT="$DIST/GrooveKnobsConnect-$VERSION-macOS.pkg"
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
echo "Installer: $OUT"
