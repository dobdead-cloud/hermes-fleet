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
for src in core/*.c; do
    base="$(basename "$src" .c)"
    if [ "$base" = "core" ]; then
        continue
    fi
    "$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
        -c "$src" -o "$OUT/$base.o"
done
echo "OK: core (*.c -> build/*.o), $("$CC" --version | head -1)"
