#!/usr/bin/env bash
# Сборка пустого ядра на хост-компиляторе (без ESP-IDF).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd -W)"
CC="${CC:-cc}"
OUT="$ROOT/build"
mkdir -p "$OUT"
cd "$ROOT"
"$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
    -c core/core.c -o "$OUT/core.o"
echo "OK: core/core.c -> build/core.o ($("$CC" --version | head -1))"
