# tools/fw — прошивка Chaosgochi (ESP32-S3, ESP-IDF 6.1.1, этап 5)

Проект ESP-IDF лежит в корне репозитория: `CMakeLists.txt`, `partitions.csv`,
`sdkconfig.defaults`, `main/`. Он собирает **то же ядро** `core/*.c` и тот же
`tools/emu/emu_main.c` (без SDL), что и ПК-эмулятор; экран, кнопки, звук,
питание и NVS — в `main/bsp_*.c` (пины платы xingzhi-cube-1.54tft-wifi те же,
что в wahagotchi; Bluetooth выключен).

## Что внутри

| файл | назначение |
|---|---|
| `main/main.c` | `app_main`: BSP → mmap раздела `assets` → `emu_init` → цикл 30 FPS (`emu_update`, `emu_render`, `bsp_display_flush`), подсветка по яркости Когитатора, сон 3 с → сейв + deep sleep, лог батареи раз в 30 с |
| `main/bsp_display.c` | ST7789 240×240 SPI3 80 МГц, полосы 16 строк через DMA, PWM-подсветка |
| `main/bsp_buttons.c` | GPIO39/0/40 active-low, антидребезг 20 мс; `A=VOL-`, `B=BOOT`, `C=VOL+` |
| `main/bsp_sound.c` | I2S TX 24 кГц mono (DOUT=7, BCLK=15, LRCK=16); PCM берётся из `assets.bin` (14 клипов), флеш-mmap копируется кусками во внутренний буфер |
| `main/bsp_nvs.c` | NVS + мини-VFS `/cgo/save`: сейв ядра v1 (≤512 Б, CRC32) в два слота `save_a/save_b` + `seq`; при загрузке свежий слот, при повреждении — второй |
| `main/bsp_power.c` | ADC2 ch6 — заряд, GPIO38 — зарядка, deep sleep по кнопкам |

Ассеты не вшиваются в приложение: `assets.bin` (6 909 649 Б) кладётся в
раздел `assets` (data 0x40, смещение `0x410000`, размер 8 МиБ) и читается
через `esp_partition_mmap` без копирования в PSRAM. Кадры CGFA распаковываются
`core/cgo_zlib.c`. Время: epoch в сейве NVS + оффлайн-докат при загрузке; RTC
нет, поэтому в выключенном состоянии время стоит.

## Сборка (VM с ESP-IDF 6.1.1)

```
bash tools/fw/build_vm.sh user@host ~/.ssh/key
# или вручную на машине с IDF:
source /opt/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build
idf.py size
```

`build_vm.sh` копирует на машину сборки `CMakeLists.txt`, `partitions.csv`,
`sdkconfig.defaults`, `main/`, `core/`, нужные файлы `tools/emu/` и
`assets/chaosgochi/assets.bin` в `~/chaosgochi-fw`, собирает, печатает размеры,
собирает полный образ 16 МБ (`merge-bin`) и кладёт `chaosgochi.bin`,
`chaosgochi_16mb.bin`, `sizes.txt` в `build/fw/`. Адреса/ключи передаются
аргументами (в репозитории их нет).

## Размеры (сборка 2026-12-23, ESP-IDF 6.1.1, цель esp32s3)

| что | байт | предел | свободно |
|---|---:|---:|---:|
| приложение `chaosgochi.bin` | 360 928 | 4 194 304 (factory 4 МиБ) | 3 833 376 (91 %) |
| `assets.bin` в разделе assets | 6 909 649 | 8 388 608 (8 МиБ) | 1 478 959 |
| bootloader | 22 448 | — | — |
| таблица разделов | 3 072 | — | — |
| полный образ `chaosgochi_16mb.bin` | 16 777 216 | флеш 16 МиБ | образ с ассетами занимает до `0xAA69D1` (~10,65 МБ) |

Память: DIRAM 144 242 / 341 760 (42,2 %), Flash Code+Data ~273 КБ,
IRAM 16 384 / 16 384 (резерв IDF). В PSRAM: кадр 115 200 Б + `Emu` 1 456 Б
+ DMA-полоса экрана 7 680 Б (внутренняя) и PCM-буфер 2 048 Б (внутренняя).
`Emu`/кадр выделяются в PSRAM, `sizeof(Emu) = 1456`, `sizeof(cgo_game) = 220`.

## Прошивка на плату (когда плата будет на руках)

Полный образ (bootloader + таблица + приложение + ассеты) шьётся в 0x0:

```
python -m esptool --chip esp32s3 -p PORT -b 460800 write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m 0x0 build/chaosgochi_16mb.bin
```

или по отдельности: `0x0` bootloader, `0x8000` partition-table,
`0x10000` chaosgochi.bin, `0x410000` assets/chaosgochi/assets.bin.
`idf.py flash` без `0x410000` ассеты **не** зальёт — игра без них остановится
с сообщением «assets не CGAS v2».

## Что не проверено

Платы на руках нет: прошивка только собрана и слинкована (ELF/бины, размеры,
mmap-путь ассетов проверен на ПК через `emu_assets_load_mem` в `--selftest`).
Экран, кнопки, I2S, NVS/глубокий сон и реальные тайминги на железе **не
проверялись**; после получения платы — этап 8 SPEC (замеры, правка яркости/
батареи/звука).
