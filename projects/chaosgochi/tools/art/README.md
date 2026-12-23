# tools/art — сборка и QA ассетов Chaosgochi (CGAS v2)

Источники (локально, в репо — только README-описания):
`import/v16/` (спрайты/фоны/звук V16), `import/v17_1/` (компактные фоны,
LFX1 Логова, вихрь Молитвы, печать, фигуры, `blaster.wav`, `landing.wav`),
`import/v18_1/` (14 фонов, 288 кадров Арены, слои Дредноута).
Выход: `assets/chaosgochi/assets.bin` + `manifest.json`. Нужна Pillow; остальное
stdlib.

## Команды

```
python tools/art/build_assets.py
python tools/art/qa_assets.py
```

Сборка: `assets.bin` **6 909 649 Б (6,59 МиБ)** — влезает в 8-МБ раздел
`assets` (0x410000); sha256 `cd2fd9389909d8feec2984a34c4ee3639b6f71920eafa5e52929e646ccdd9356`,
`data_crc32 = 0xE9E09C21`. Состав: clips 81, bgs 14, portal 40, audio 14,
figures 9, gfx 22 группы / 491 кадр.

## CGAS v2 (little-endian)

Заголовок 128 Б: `magic "CGAS"`, `u8 version=2`, `u8 clips=81`, `u8 bgs=14`,
`u8 portal=40`, `u8 audio=14`, `u8 figures=9`, `u8 gfx_groups=22`, `u8 0`, затем
18 × u32: `clip_off, bg_off, portal_index_off, portal_data_off, audio_index_off,
audio_data_off, lair_fx_off, lair_fx_size, ritual_fx_off, ritual_fx_size,
seal_off, seal_size, figure_index_off, figure_data_off, gfx_archive_off,
gfx_archive_size, total_size, data_crc32` (CRC32 zlib по `[128, total_size)`),
далее 44 Б нулей.

| Секция | Смещение | Размер | Формат |
|---|---|---|---|
| clips | 128 | 1 744 416 | 81 × 21 536 Б: 32 Б палитра (16×RGB565) + 4 кадра 96×112 4bpp (5376 Б/кадр, чётный пиксель — старший ниббл, индекс 0 прозрачный); `rank 1..9 × state 1..9` |
| bgs | 1 744 544 | 403 648 | 14 × 28 832 Б: 32 Б палитра + 240×240 4bpp; порядок `BG_NAMES`: 01_lair, 02_evolution, 03_altar, 04_trials, 05_duel, 06_invasion, 07_ritual, 08_forge, 09_arena, 10_possession, 11_ascension, 12_legacy, 13_link, 14_cogitator |
| portal_index | 2 148 192 | 320 | 40 × `{u32 off, u32 size}` |
| portal_data | 2 148 512 | 2 306 298 | 40 кадров: `u16 ncolors`, `ncolors×RGB565`, 240×240 8bpp |
| audio_index | 4 454 810 | 112 | 14 × `{u32 off, u32 bytes}` |
| audio_data | 4 454 922 | 531 360 | PCM S16 LE mono 24 кГц; порядок `defeat, step, shot, menu, ritual, reload, reward, impact, growl, ascension, warp, forge, blaster, landing`; ресемпл линейный из 16 или 22,05 кГц |
| lair_fx | 4 986 282 | 75 532 | LFX1 (слой/цикл Логова, как в V17.1) |
| ritual_fx | 5 061 814 | 354 223 | вихрь Молитвы (bin V17.1) |
| seal | 5 416 037 | 21 536 | печать Молитвы (bin V17.1) |
| figure_index | 5 437 573 | 72 | 9 × `{u32 off, u32 size}` |
| figure_data | 5 437 645 | 193 824 | 9 фигур Молитвы по 21 536 Б (bin V17.1) |
| gfx_archive | 5 631 469 | 1 278 180 | CGFA v1, 22 группы / 491 кадр (см. ниже) |

## CGFA v1 — сжатые кадры V18.1

Внутри `gfx_archive` (смещения абсолютные в `assets.bin`):
- заголовок 12 Б: `"CGFA"`, `u16 version=1`, `u16 group_count=22`,
  `u32 group_table_off`;
- группа 16 Б: `u16 id, u16 w, u16 h, u8 bpp (4|8), u8 flags (бит 0 — alpha),
  u32 frame_count, u32 frames_off`;
- кадр 12 Б: `u32 data_off, u32 comp_len, u32 raw_len`;
- данные: `zlib.compress(payload)`; `payload = u16 ncolors + ncolors×RGB565 +
  пиксели` (4bpp: старший ниббл — чётный пиксель; 8bpp: байт на пиксель).
  Если флаг alpha: индекс 0 — прозрачный, палитра соответствует индексам
  1..n; иначе индексы 0..n-1 и палитра — сами цвета.

Группы: `0x0101..0x0109` — Арена (9 форм, по 32 кадра 204×152, 4bpp, alpha);
`0x0201` поле Дредноута (40×240×194, 8bpp, opaque); `0x0202` кабина
(40×240×194, 8bpp, alpha); `0x0203/0204` высадка Штурмовик/Опустошитель
(по 40×240×194, 8bpp, alpha); `0x0205..0207` выстрелы Лево/Центр/Право
(по 6×240×194, 8bpp, alpha); `0x0208` попадание (16×240×194, 4bpp, alpha);
`0x0209` капсула (5×84×80, 4bpp, alpha); `0x020A` бластер (84×84, 4bpp);
`0x020B/020C` Штурмовик/Опустошитель (96×112, 4bpp, alpha); `0x020D` Пустошь
(240×194, 8bpp, opaque).

## QA (`qa_assets.py`)

Проверяет magic/version/counts, total_size, CRC32, sha256 файла и всех секций
против манифеста; clips 81×4 и bgs 14 побайтно против PNG (палитры RGB565 и
индексы); portal 40 кадров; audio 14 (длина по частоте, не тишина); lair_fx/
ritual_fx/seal/9 фигур — побайтно против `import/v17_1`; CGFA — 22 группы,
491 кадр, каждый распаковывается zlib, длина payload, палитра RGB565 и каждый
пиксель совпадают с PNG V18.1; лимит 8 МиБ. Код 0 = PASS.

Декодер для прошивки/эмулятора: `core/cgo_zlib.{h,c}` (`cgo_zlib_inflate`,
без зависимостей); проверен `tools/tests/test_zlib.c` на всех 491 кадре.
