#\!/bin/bash
# Scrampler Installer
# Copies VST3 and AU plugins to standard macOS plugin directories.

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/Builds/MacOSX/build/Release"

VST3_SRC="$BUILD_DIR/NewProject.vst3"
AU_SRC="$BUILD_DIR/NewProject.component"

VST3_DEST="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DEST="$HOME/Library/Audio/Plug-Ins/Components"

echo "=== Scrampler Installer ==="
echo ""

if [ \! -d "$VST3_SRC" ]; then
    echo "ERROR: VST3 not found at $VST3_SRC"
    echo "Build the Release target in Xcode first."
    exit 1
fi
if [ \! -d "$AU_SRC" ]; then
    echo "ERROR: AU not found at $AU_SRC"
    echo "Build the Release target in Xcode first."
    exit 1
fi

mkdir -p "$VST3_DEST"
mkdir -p "$AU_DEST"

echo "Installing VST3 -> $VST3_DEST/NewProject.vst3"
rm -rf "$VST3_DEST/NewProject.vst3"
cp -R "$VST3_SRC" "$VST3_DEST/"

echo "Installing AU  -> $AU_DEST/NewProject.component"
rm -rf "$AU_DEST/NewProject.component"
cp -R "$AU_SRC" "$AU_DEST/"

echo ""
echo "Refreshing AU plugin cache..."
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Done! Scrampler installed:"
echo "  VST3: $VST3_DEST/NewProject.vst3"
echo "  AU:   $AU_DEST/NewProject.component"
echo ""
echo "Restart your DAW to pick up the new plugins."
