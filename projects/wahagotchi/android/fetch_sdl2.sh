#!/usr/bin/env bash
# Скачивает исходник SDL2 2.32.10 в build/sdl2-src (не коммитится).
# Нужен для CMake-сборки Android-обёртки «Вахагочи» (этап 3А).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd -W)"
VER="2.32.10"
DEST="$ROOT/build/sdl2-src"
mkdir -p "$DEST"
cd "$DEST"
if [ -f "SDL2-$VER/CMakeLists.txt" ]; then
    echo "OK: SDL2-$VER уже распакован в $DEST/SDL2-$VER"
    exit 0
fi
curl -L -o "SDL2-$VER.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$VER/SDL2-$VER.tar.gz"
tar -xzf "SDL2-$VER.tar.gz"
rm -f "SDL2-$VER.tar.gz"
test -f "SDL2-$VER/CMakeLists.txt"
echo "OK: $DEST/SDL2-$VER"
