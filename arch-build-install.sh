#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$ROOT/build"

if ! command -v pacman >/dev/null 2>&1; then
  echo "This helper is for Arch/Manjaro/EndeavourOS. Build manually with CMake on other distros."
  exit 1
fi

echo "[1/4] Installing only the packages JUCE needs..."
sudo pacman -S --needed \
  base-devel cmake ninja git pkgconf \
  alsa-lib freetype2 \
  libx11 libxext libxinerama libxrandr libxcursor libxcomposite \
  mesa

echo "[2/4] Configuring Release build (JUCE is fetched automatically)..."
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release

echo "[3/4] Building VST3 + standalone..."
cmake --build "$BUILD" --target WinRARCompressor_VST3 WinRARCompressor_Standalone -j "$(nproc)"

PLUGIN="$BUILD/WinRARCompressor_artefacts/Release/VST3/WinRAR Compressor.vst3"
STANDALONE="$BUILD/WinRARCompressor_artefacts/Release/Standalone/WinRAR Compressor"

if [[ ! -d "$PLUGIN" ]]; then
  echo "Build finished, but VST3 bundle was not found at:"
  echo "  $PLUGIN"
  echo "Search result:"
  find "$BUILD" -maxdepth 6 -iname '*.vst3' -print || true
  exit 2
fi

echo "[4/4] Installing to ~/.vst3 (no sudo needed)..."
mkdir -p "$HOME/.vst3"
rm -rf "$HOME/.vst3/WinRAR Compressor.vst3"
cp -a "$PLUGIN" "$HOME/.vst3/"

echo
echo "Done."
echo "VST3:      $HOME/.vst3/WinRAR Compressor.vst3"
if [[ -x "$STANDALONE" ]]; then
  echo "Standalone: $STANDALONE"
  echo "Run UI now:  \"$STANDALONE\""
fi
