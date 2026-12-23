#!/usr/bin/env bash
# Сборка headless-симулятора баланса Chaosgochi (этап 6 SPEC §15).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
cd "$ROOT"
mkdir -p build
cc -std=c99 -O2 -Wall -Wextra -Werror -Icore \
    tools/sim/sim_balance.c \
    core/content_data.c core/cgo_rng.c core/cgo_model.c core/cgo_hidden.c \
    core/cgo_items.c core/cgo_loot.c core/cgo_paths.c core/cgo_ascend.c \
    core/cgo_save.c core/cgo_games.c core/cgo_duel.c core/cgo_invasion.c \
    core/cgo_ritual.c core/cgo_forge.c core/cgo_arena.c core/cgo_control.c \
    -o build/sim_balance.exe
echo "ok: build/sim_balance.exe"
