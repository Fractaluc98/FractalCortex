#!/bin/bash
# FractalCortex installer / updater for macOS
# Use:  curl -fsSL https://raw.githubusercontent.com/Fractaluc98/fractalcortex/main/install-mac.sh | bash
set -e
URL="https://github.com/Fractaluc98/fractalcortex/releases/download/latest/FractalCortex-Mac.zip"
TMP="$(mktemp -d)"
STAMP="$(date +%Y%m%d-%H%M%S)"
echo "Downloading the newest FractalCortex..."
curl -fL -o "$TMP/FractalCortex-Mac.zip" "$URL"
ditto -x -k "$TMP/FractalCortex-Mac.zip" "$TMP/pkg"

install_one () {   # $1 bundle name, $2 target folder
  local src="$TMP/pkg/$1" dest="$2/$1"
  mkdir -p "$2"
  if [ -e "$dest" ]; then
    echo "Old $1 -> Trash"
    mv "$dest" "$HOME/.Trash/${1%.*}-old-$STAMP.${1##*.}"
  fi
  cp -R "$src" "$dest"
  xattr -dr com.apple.quarantine "$dest" 2>/dev/null || true
  codesign --force --deep -s - "$dest" >/dev/null 2>&1 || true
  echo "Installed $dest"
}
install_one FractalCortex.vst3      "$HOME/Library/Audio/Plug-Ins/VST3"
install_one FractalCortex.component "$HOME/Library/Audio/Plug-Ins/Components"
killall -9 AudioComponentRegistrar 2>/dev/null || true   # refresh the AU cache

if pgrep -xq "Live"; then
  echo "Ableton Live is running - quit and reopen it to load the new version."
else
  APP="$(ls -d /Applications/Ableton\ Live\ 12*.app 2>/dev/null | head -1)"
  [ -n "$APP" ] && open "$APP"
fi
echo "Done. FractalCortex is under Plug-Ins > Fractaluc."
