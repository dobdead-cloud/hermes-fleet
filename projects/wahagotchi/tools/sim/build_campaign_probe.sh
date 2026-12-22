#!/usr/bin/env bash
# Сборка харнесса тестирования кампании (T-0093): ядро + вшитые карты, без SDL.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${CC:-gcc}"
OUT="${OUT:-$ROOT/build}"
mkdir -p "$OUT"
cd "$ROOT"
"$CC" -std=c99 -O2 -Wall -Wextra \
    -Icore -Itools/emu \
    tools/sim/campaign_probe.c tools/emu/maps_embed.c core/*.c \
    -lm -o "$OUT/campaign_probe"
# Сверка через ядро эмулятора (emu_core.c без SDL, кнопки [A]/[B]/[C]).
"$CC" -std=c99 -O2 -Wall -Wextra \
    -Icore -Itools/emu \
    tools/sim/campaign_cross.c tools/emu/emu_core.c tools/emu/maps_embed.c \
    tools/emu/sound.c core/*.c -lm -o "$OUT/campaign_cross"
echo "OK: $OUT/campaign_probe $OUT/campaign_cross"
