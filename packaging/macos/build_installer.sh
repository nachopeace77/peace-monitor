#!/bin/bash
# Peace Monitor - Peace Audio Labs
# Builds the macOS installer (.pkg) that copies the VST3 and the AU to the standard
# plug-in folders and removes the quarantine flag (no Terminal commands needed).
# Called automatically by CMake on macOS after both plug-ins are built.
#   $1 = JUCE artefacts folder (…/PeaceMonitor_artefacts/Release)
#   $2 = version (e.g. 1.1.0)
#   $3 = output folder for the .pkg
set -euo pipefail

ART="$1"; VERSION="$2"; OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

VST3="$ART/VST3/Peace Monitor.vst3"
AU="$ART/AU/Peace Monitor.component"
[ -d "$VST3" ] || { echo "VST3 not found: $VST3"; exit 1; }
[ -d "$AU" ]   || { echo "AU not found: $AU"; exit 1; }

mkdir -p "$WORK/root-vst3" "$WORK/root-au" "$WORK/resources" "$OUT"
cp -R "$VST3" "$WORK/root-vst3/"
cp -R "$AU"   "$WORK/root-au/"

# Ad-hoc signature (same as the plain ZIP download)
codesign --force --deep --sign - "$WORK/root-vst3/Peace Monitor.vst3"
codesign --force --deep --sign - "$WORK/root-au/Peace Monitor.component"

cp -R "$HERE/scripts-vst3" "$HERE/scripts-au" "$WORK/"
chmod +x "$WORK/scripts-vst3/postinstall" "$WORK/scripts-au/postinstall"
cp "$HERE/resources/"*.html "$WORK/resources/"
cp "$HERE/distribution.xml" "$WORK/distribution.xml"

# Installer artwork (graphite + gold). Uses packaging/artwork when present,
# otherwise falls back to the official logo, otherwise no background.
ARTWORK="$ROOT/packaging/artwork"
if [ -f "$ARTWORK/mac_background.png" ]; then
    cp "$ARTWORK/mac_background.png" "$WORK/resources/background.png"
else
    LOGO=""
    for c in "$ROOT/Resources/logo.png" "$ROOT/Resources/Logo_Oficial.png" "$ROOT/Resources/Logo Oficial.png"; do
        if [ -z "$LOGO" ] && [ -f "$c" ]; then LOGO="$c"; fi
    done
    if [ -n "$LOGO" ]; then
        sips -Z 150 "$LOGO" --out "$WORK/resources/background.png" >/dev/null
    else
        sed -i '' '/<background/d' "$WORK/distribution.xml"
    fi
fi
# Plugin screenshot shown on the welcome page
if [ -f "$ARTWORK/mac_plugin.png" ]; then
    cp "$ARTWORK/mac_plugin.png" "$WORK/resources/mac_plugin.png"
else
    sed -i '' '/class="shot"/d' "$WORK/resources/welcome.html"
fi

# Bundles must always go to the standard plug-in folders (never "relocated")
for k in vst3 au; do
    pkgbuild --analyze --root "$WORK/root-$k" "$WORK/comp-$k.plist"
    i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/comp-$k.plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$WORK/comp-$k.plist" >/dev/null 2>&1 || true
        /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/comp-$k.plist"
        i=$((i+1))
    done
done

pkgbuild --root "$WORK/root-vst3" --component-plist "$WORK/comp-vst3.plist" \
         --identifier com.peaceaudio.peacemonitor.vst3 --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" --scripts "$WORK/scripts-vst3" \
         "$WORK/PeaceMonitor-VST3.pkg"
pkgbuild --root "$WORK/root-au" --component-plist "$WORK/comp-au.plist" \
         --identifier com.peaceaudio.peacemonitor.au --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/Components" --scripts "$WORK/scripts-au" \
         "$WORK/PeaceMonitor-AU.pkg"

# Sanity check: each component package carries its plug-in
pkgutil --payload-files "$WORK/PeaceMonitor-VST3.pkg" > "$WORK/vst3.txt"
pkgutil --payload-files "$WORK/PeaceMonitor-AU.pkg"   > "$WORK/au.txt"
grep -q "Peace Monitor.vst3" "$WORK/vst3.txt"
grep -q "Peace Monitor.component" "$WORK/au.txt"

PKG="$OUT/PeaceMonitor-${VERSION}-macOS-Installer.pkg"
rm -f "$PKG"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
             --package-path "$WORK" "$PKG"

echo "Installer created: $PKG"
