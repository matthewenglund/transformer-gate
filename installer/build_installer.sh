#!/bin/bash
# Builds dist/Transformer-Gate-<version>-mac-arm64.pkg from a Release build.
# Usage: installer/build_installer.sh   (run from anywhere; builds first if needed)
set -euo pipefail

repo="$(cd "$(dirname "$0")/.." && pwd)"
version=$(sed -n 's/^project(TransformerGate VERSION \(.*\))/\1/p' "$repo/CMakeLists.txt")
artefacts="$repo/build/TransformerGate_artefacts/Release"
work="$repo/build/installer"
out="$repo/dist/Transformer-Gate-$version-mac-arm64.pkg"

cmake -S "$repo" -B "$repo/build" -G Ninja -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$repo/build" --target TransformerGate_AU TransformerGate_VST3

rm -rf "$work"
mkdir -p "$work/au/Library/Audio/Plug-Ins/Components" "$work/vst3/Library/Audio/Plug-Ins/VST3" "$work/resources" "$repo/dist"
cp -R "$artefacts/AU/Transformer Gate.component" "$work/au/Library/Audio/Plug-Ins/Components/"
cp -R "$artefacts/VST3/Transformer Gate.vst3" "$work/vst3/Library/Audio/Plug-Ins/VST3/"
sed "s/__VERSION__/$version/" "$repo/installer/resources/welcome.html" > "$work/resources/welcome.html"

# One component package per format. Bundle relocation is turned off, otherwise
# Installer may "update" a copy it finds elsewhere on disk instead of installing here.
component_pkg () {
    local name=$1 root=$2 id=$3 scripts=${4:-}
    pkgbuild --analyze --root "$root" "$work/$name.plist" > /dev/null
    local i=0
    while plutil -extract "$i" xml1 -o /dev/null "$work/$name.plist" 2>/dev/null; do
        plutil -replace "$i.BundleIsRelocatable" -bool NO "$work/$name.plist"
        i=$((i + 1))
    done
    pkgbuild --root "$root" --component-plist "$work/$name.plist" \
             --identifier "$id" --version "$version" --install-location / \
             ${scripts:+--scripts "$scripts"} "$work/$name.pkg"
}
component_pkg au "$work/au" com.mattenglund.transformergate.au "$repo/installer/scripts"
component_pkg vst3 "$work/vst3" com.mattenglund.transformergate.vst3

cat > "$work/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Transformer Gate $version</title>
    <welcome file="welcome.html"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64"/>
    <domains enable_localSystem="true"/>
    <os-version min="12.0"/>
    <choices-outline>
        <line choice="au"/>
        <line choice="vst3"/>
    </choices-outline>
    <choice id="au" title="Audio Unit (Logic, Live)" description="Installs to /Library/Audio/Plug-Ins/Components">
        <pkg-ref id="com.mattenglund.transformergate.au"/>
    </choice>
    <choice id="vst3" title="VST3 (Live)" description="Installs to /Library/Audio/Plug-Ins/VST3">
        <pkg-ref id="com.mattenglund.transformergate.vst3"/>
    </choice>
    <pkg-ref id="com.mattenglund.transformergate.au" version="$version">au.pkg</pkg-ref>
    <pkg-ref id="com.mattenglund.transformergate.vst3" version="$version">vst3.pkg</pkg-ref>
</installer-gui-script>
EOF

productbuild --distribution "$work/distribution.xml" --package-path "$work" \
             --resources "$work/resources" "$out"
echo "Built $out"
