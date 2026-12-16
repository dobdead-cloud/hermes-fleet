#!/usr/bin/env bash
# Сборка текстового CLI-плеера ядра (этап 1).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd -W)"
CC="${CC:-cc}"
OUT="$ROOT/build"
mkdir -p "$OUT"
cd "$ROOT"
"$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
    tools/cli/cli_player.c core/*.c -o "$OUT/wahagotchi_cli.exe"
echo "OK: build/wahagotchi_cli.exe"
