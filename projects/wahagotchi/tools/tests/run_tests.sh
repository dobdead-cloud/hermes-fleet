#!/usr/bin/env bash
# Тест-заглушка этапа 0: ядро линкуется с тестом и проходит проверки.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
CC="${CC:-cc}"
OUT="$ROOT/build"
mkdir -p "$OUT"
cd "$ROOT"
"$CC" -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
    tools/tests/test_stub.c core/core.c -o "$OUT/test_stub.exe"
"$OUT/test_stub.exe"
echo "OK: test_stub passed"
