#!/usr/bin/env bash
# T-0086: сборка Linux-версии эмулятора «Вахаготи» (gcc + SDL2 2.26.5) для
# самотеста/скринов на VM. Windows-сборка — tools/emu/build_emu.sh (mingw).
# SDL2-заголовки/библиотека: /home/hermes/sdl2dev/usr (SDL2_DIR переопределяет).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SDL2_DIR="${SDL2_DIR:-/home/hermes/sdl2dev/usr}"
CC="${CC:-gcc}"
OUT="${OUT:-$ROOT/build/emu_linux}"
mkdir -p "$OUT"
cd "$ROOT"
"$CC" -std=c99 -O2 -Wall -Wextra \
    -include stddef.h \
    -Icore -Itools/emu -Iassets/v3 \
    -I"$SDL2_DIR/include" -I"$SDL2_DIR/include/SDL2" \
    -I"$SDL2_DIR/include/x86_64-linux-gnu" \
    tools/emu/emu_main.c tools/emu/emu_core.c tools/emu/emu_render.c \
    tools/emu/maps_embed.c tools/emu/font6x8.c tools/emu/sound.c \
    assets/v3/assets_v3_data.c assets/v3/assets_v3_extra_data.c \
    assets/v3/assets_v3_gen_data.c assets/v3/assets_v3_candles_data.c \
    assets/v3/assets_v3_drop_pod_data.c assets/v3/assets_v3_frame_data.c core/*.c \
    /usr/lib/x86_64-linux-gnu/libSDL2-2.0.so.0 -lm -o "$OUT/wahagotchi_emu"
echo "OK: $OUT/wahagotchi_emu"
