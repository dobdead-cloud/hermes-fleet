# tools/art — сборка и QA ассетов Chaosgochi

Источник: `import/v16/` (распакованный V16: `sprites/`, `bg/`, `audio/`).
Выход: `assets/chaosgochi/assets.bin` + `manifest.json`. Требуется Pillow
(для PNG); остальное — stdlib.

## Команды

```
python tools/art/build_assets.py
python tools/art/qa_assets.py
```

Сборка: `assets.bin` **4 655 626 Б (4,44 МиБ)** — влезает в 8-МБ раздел
`assets` (0x410000), портал не режется (решение владельца 2026-12-23).
sha256 `e40211bb26a9239fc1d75effd143c920ded7de773b1f6bb429917b31a093f606`,
`data_crc32 = 0xF52220EF`.

## Формат CGAS v1 (little-endian)

Заголовок 48 Б: `magic "CGAS"`, `u8 version=1`, `u8 clip_count=81`,
`u8 bg_count=4`, `u8 portal_count=40`, `u8 audio_count=12`, 3 Б reserved,
`u32 clip_off`, `u32 bg_off`, `u32 portal_index_off`, `u32 portal_data_off`,
`u32 audio_index_off`, `u32 audio_data_off`, `u32 total_size`,
`u32 data_crc32` (CRC32 zlib по `[48, total_size)`), `u32 reserved2`.

| Секция | Смещение | Размер | Формат |
|---|---|---|---|
| clips | 48 | 1 744 416 | 81 запись × 21 536 Б: 32 Б палитра (16×RGB565) + 4 кадра 96×112 4bpp (5376 Б/кадр, чётный пиксель — старший ниббл, индекс 0 прозрачный); порядок `rank 1..9 × state 1..9` |
| bgs | 1 744 464 | 115 328 | 4 записи × 28 832 Б: 32 Б палитра + 240×240 4bpp (28 800 Б); порядок `bg, ring, shrine, dead` |
| portal_index | 1 859 792 | 320 | 40 × `{u32 off, u32 size}` (абсолютные смещения) |
| portal_data | 1 860 112 | 2 306 298 | 40 кадров: `u16 ncolors`, `ncolors×RGB565`, 240×240 8bpp (57 600 Б) |
| audio_index | 4 166 410 | 96 | 12 × `{u32 off, u32 bytes}` |
| audio_data | 4 166 506 | 489 120 | PCM S16 LE mono 24 кГц; порядок: `defeat, step, shot, menu, ritual, reload, reward, impact, growl, ascension, warp, forge`; 16→24 кГц линейный ресемпл, длительность ×1,5 |

Палитры: RGB565 из RGB-палитр PNG (округление до ближайшего).

## QA (`qa_assets.py`)

Проверяет: magic/version/counts, `total_size`, `data_crc32`, sha256 файла и
всех секций против `manifest.json`, стыковку смещений и индексов, лимит 8 МБ;
для всех 81 клипа × 4 кадра и 4 фонов — побайтное совпадение индексов пикселей
и палитр RGB565 с PNG из `import/v16`; для всех 40 кадров портала — палитру,
число цветов и пиксели; для 12 WAV — точное совпадение PCM с ресемплом 16→24
кГц и непустоту сигнала; непустоту каждого спрайта (порог ≥ 50 непрозрачных
пикселей в кадре 0). Код 0 = PASS.
