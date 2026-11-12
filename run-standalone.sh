#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP="$ROOT/build/WinRARCompressor_artefacts/Release/Standalone/WinRAR Compressor"
if [[ ! -x "$APP" ]]; then
  echo "Standalone not built yet. Run ./build.sh or ./arch-build-install.sh first."
  exit 1
fi
exec "$APP"
