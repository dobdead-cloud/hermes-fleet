#!/usr/bin/env bash
# Сборка SDL2-эмулятора Chaosgochi 240x240 (этап 4).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
CC="${CC:-cc}"
OUT="$ROOT/build"
mkdir -p "$OUT"
cd "$ROOT"
if [ -z "${SDL2_DIR:-}" ]; then
    HOMEWAH=""
    if [ -d "$HOME/projects/wahagotchi" ]; then
        HOMEWAH="$(cd "$HOME/projects/wahagotchi" && pwd -W)"
    fi
    for d in "$ROOT/build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32" \
             "$ROOT/../wahagotchi/build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32" \
             ${HOMEWAH:+"$HOMEWAH/build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32"}; do
        if [ -f "$d/include/SDL2/SDL.h" ]; then SDL2_DIR="$d"; break; fi
    done
fi
if [ -z "${SDL2_DIR:-}" ] || [ ! -f "$SDL2_DIR/include/SDL2/SDL.h" ]; then
    echo "Нет SDL2 (SDL2_DIR). Нужен SDL2-devel-2.32.10-mingw в build/sdl2 или рядом с wahagotchi." >&2
    exit 1
fi
"$CC" -std=c99 -O2 -Wall -Wextra -Werror -DCGO_EMU_SDL \
    -Icore -Itools/emu -I"$SDL2_DIR/include/SDL2" \
    tools/emu/emu_main.c tools/emu/emu_assets.c tools/emu/emu_render.c \
    tools/emu/emu_sdl.c tools/emu/font6x8.c \
    core/content_data.c core/cgo_rng.c core/cgo_model.c core/cgo_hidden.c \
    core/cgo_items.c core/cgo_loot.c core/cgo_paths.c core/cgo_ascend.c \
    core/cgo_save.c core/cgo_games.c core/cgo_duel.c core/cgo_invasion.c \
    core/cgo_ritual.c core/cgo_forge.c core/cgo_arena.c core/cgo_control.c \
    core/cgo_zlib.c \
    -L"$SDL2_DIR/lib" -lSDL2 -lm -o "$OUT/chaosgochi_emu.exe"
cp -f "$SDL2_DIR/bin/SDL2.dll" "$OUT/SDL2.dll"
echo "OK: build/chaosgochi_emu.exe (SDL2: $SDL2_DIR)"
