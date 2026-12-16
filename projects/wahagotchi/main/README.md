# main/ — слой ESP-IDF (этап 4): BSP платы `xingzhi-cube-1.54tft-wifi`

Проект ESP-IDF 6.1.1 (корневой `CMakeLists.txt`, `sdkconfig.defaults`,
`partitions.csv`): BSP платы + **тот же код этапа 3** (`core/*.c`,
`tools/emu/emu_core.c`, `emu_render.c`, `font6x8.c`, `sound.c`) — одна логика
на ПК, Android и железе. Прошивка не заливалась (коробки нет).

## Состав

- `main.c` — `app_main`: NVS/VFS, дисплей, кнопки, звук, питание; `Emu` в
  PSRAM (`heap_caps_calloc`, 115 КБ кадра не во внутренней RAM); цикл 30 FPS
  (кнопки → `emu_update` → `sound` → `emu_render` → ST7789), батарея раз в
  секунду, автосейв раз в 5 с, подсветка 0 в `ST_SLEEP`; лог FPS/RAM раз в 5 с.
  Тик на железе — 1 игровая минута в минуту (`tick_rate = 1/60`), радар в
  реальном времени.
- `bsp_display.c` — ST7789 240×240 на SPI3 80 МГц (`esp_lcd`): MOSI=10, SCLK=9,
  DC=8, CS=14, RST=18, инверсия вкл, RGB565; вывод кадра полосами по 16 строк
  из PSRAM через DMA-буфер (7,7 КБ внутренней RAM) с ожиданием callback
  `on_color_trans_done`; подсветка BL=13 — LEDC PWM 1 кГц 10 бит.
- `bsp_buttons.c` — кнопки BOOT=GPIO0, VOL+=GPIO40, VOL−=GPIO39 (active low,
  pull-up), антидребезг 20 мс, события → `emu_button_down/up` (короткое/долгое/
  автоповтор считает общий `emu_update`).
- `bsp_sound.c` — I2S simplex TX (DOUT=7, BCLK=15, LRCK=16), 24 кГц mono S16;
  синтез — общий `tools/emu/sound.c` (квадратные джинглы: пинг блипа, дозор,
  сирена засады, клик, итоги, гибель, Рота Смерти, мемориал); проигрывание в
  отдельной задаче через очередь, PCM-буфер в PSRAM.
- `bsp_power.c` — зарядка GPIO38 (вход), уровень — ADC2 channel 6 (`adc_oneshot`,
  12 дБ); калибровка делителя не снята (без платы), проценты ориентировочные;
  `Emu.battery_pct` (по умолчанию 100 на ПК) обновляется раз в секунду.
- `bsp_nvs.c` — NVS + мини-VFS `/wah/save`: `emu_core` работает без правок
  (`fopen/fread/fwrite`), блоб 1824 байта с CRC32 пишется поочерёдно в слоты
  `save_a`/`save_b` + счётчик `seq`, при загрузке берётся свежий слот, битый —
  второй; `remove` чистит оба.

## Сборка (VM, ESP-IDF 6.1.1)

```bash
source /opt/esp-idf/export.sh
idf.py set-target esp32s3
CMAKE_BUILD_PARALLEL_LEVEL=2 idf.py build
idf.py size
```

Результат: `build/wahagotchi.bin` (app), `build/bootloader/bootloader.bin`,
`build/partition_table/partition-table.bin`. Разделы (`partitions.csv`, 16 МБ):
nvs 24 КБ, phy, factory 4 МБ, assets 8 МБ (резерв этапа 6). Флеш-команда
(порт по факту, прошивка не заливалась):

```bash
python -m esptool --chip esp32s3 -b 460800 write-flash 0x0 build/bootloader/bootloader.bin \
  0x8000 build/partition_table/partition-table.bin 0x10000 build/wahagotchi.bin
```
