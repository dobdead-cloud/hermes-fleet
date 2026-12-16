#!/usr/bin/env bash
# Прогон юнит-тестов ядра на хосте.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
CC="${CC:-cc}"
OUT="$ROOT/build/tests"
mkdir -p "$OUT"
cd "$ROOT"
PASS=0
for t in tools/tests/test_*.c; do
    name="$(basename "$t" .c)"
    "$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
        "$t" core/*.c -o "$OUT/$name.exe"
    "$OUT/$name.exe"
    echo "PASS $name"
    PASS=$((PASS + 1))
done
echo "OK: тестов пройдено $PASS"
