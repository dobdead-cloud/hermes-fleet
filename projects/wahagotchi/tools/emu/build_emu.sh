#!/usr/bin/env bash
# Сборка SDL2-эмулятора «Вахагочи» (этап 3).
# Требуется распакованный SDL2-devel-2.32.10-mingw.zip в build/sdl2 (x86_64-w64-mingw32)
# или переменная SDL2_DIR, указывающая на каталог x86_64-w64-mingw32.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
CC="${CC:-cc}"
SDL2_DIR="${SDL2_DIR:-$ROOT/build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32}"
OUT="$ROOT/build"
mkdir -p "$OUT"
cd "$ROOT"
if [ ! -f "$SDL2_DIR/include/SDL2/SDL.h" ]; then
    echo "Нет SDL2: $SDL2_DIR/include/SDL2/SDL.h" >&2
    echo "Скачайте SDL2-devel-2.32.10-mingw.zip (libsdl-org/SDL) и распакуйте в build/sdl2" >&2
    exit 1
fi
"$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore -Itools/emu -Iassets/v3 \
    -I"$SDL2_DIR/include/SDL2" \
    tools/emu/emu_main.c tools/emu/emu_core.c tools/emu/emu_render.c tools/emu/maps_embed.c \
    tools/emu/font6x8.c tools/emu/sound.c assets/v3/assets_v3_data.c assets/v3/assets_v3_extra_data.c \
    assets/v3/assets_v3_gen_data.c \
    assets/v3/assets_v3_candles_data.c assets/v3/assets_v3_drop_pod_data.c assets/v3/assets_v3_frame_data.c core/*.c \
    -L"$SDL2_DIR/lib" -lSDL2 -lm -o "$OUT/wahagotchi_emu.exe"
cp -f "$SDL2_DIR/bin/SDL2.dll" "$OUT/SDL2.dll"
echo "OK: build/wahagotchi_emu.exe (SDL2 $(basename "$SDL2_DIR"))"
