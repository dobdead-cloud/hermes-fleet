#!/usr/bin/env bash
# Сборка прошивки Chaosgochi на VM с ESP-IDF 6.1.1 и подготовка образов.
# Использование: bash tools/fw/build_vm.sh user@host /path/to/ssh_key
# Адреса и ключи не хранятся в репозитории; передаются аргументами.
set -euo pipefail

if [ $# -lt 2 ]; then
    echo "usage: $0 user@host /path/to/ssh_key" >&2
    exit 2
fi
VM="$1"
KEY="$2"
ROOT="$(cd "$(dirname "$0")/../.." && pwd -W)"
SSH=(ssh -i "$KEY" -o BatchMode=yes -o StrictHostKeyChecking=accept-new "$VM")
SCP=(scp -i "$KEY" -o BatchMode=yes -o StrictHostKeyChecking=accept-new)

FILES=(
    CMakeLists.txt partitions.csv sdkconfig.defaults main core
    tools/emu/emu.h tools/emu/emu_main.c tools/emu/emu_assets.c
    tools/emu/emu_render.c tools/emu/font6x8.c tools/emu/font6x8.h
    assets/chaosgochi/assets.bin
)

echo "== копирую исходники в ~/chaosgochi-fw на $VM"
tar czf - -C "$ROOT" "${FILES[@]}" | "${SSH[@]}" \
    'rm -rf ~/chaosgochi-fw && mkdir -p ~/chaosgochi-fw && tar xzf - -C ~/chaosgochi-fw'

echo "== собираю (ESP-IDF 6.1.1, esp32s3)"
"${SSH[@]}" 'bash -s' <<'REMOTE'
set -euo pipefail
source /opt/esp-idf/export.sh >/dev/null 2>&1
cd ~/chaosgochi-fw
idf.py set-target esp32s3 >/tmp/cgo_settarget.log 2>&1
idf.py build
idf.py size | tee build/sizes.txt
python -m esptool --chip esp32s3 merge-bin -o build/chaosgochi_16mb.bin \
    --flash-mode dio --flash-size 16MB --flash-freq 80m --pad-to-size 16MB \
    0x0 build/bootloader/bootloader.bin \
    0x8000 build/partition_table/partition-table.bin \
    0x10000 build/chaosgochi.bin \
    0x410000 assets/chaosgochi/assets.bin
ls -l build/chaosgochi.bin build/chaosgochi_16mb.bin assets/chaosgochi/assets.bin
sha256sum build/chaosgochi.bin build/chaosgochi_16mb.bin assets/chaosgochi/assets.bin
REMOTE

mkdir -p "$ROOT/build/fw"
"${SCP[@]}" "$VM:~/chaosgochi-fw/build/chaosgochi.bin" "$ROOT/build/fw/"
"${SCP[@]}" "$VM:~/chaosgochi-fw/build/chaosgochi_16mb.bin" "$ROOT/build/fw/"
"${SCP[@]}" "$VM:~/chaosgochi-fw/build/sizes.txt" "$ROOT/build/fw/"
echo "== готово: $ROOT/build/fw/{chaosgochi.bin,chaosgochi_16mb.bin,sizes.txt}"
