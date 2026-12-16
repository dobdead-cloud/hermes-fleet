# assets/ — спрайты, фоны, шрифт, звук (этап 6)

Свои ассеты, сгенерированы `tools/art/gen_assets.py` (PNG 4bpp, индексированные,
16 цветов) и проверяются `tools/art/qa_assets.py`. Лимит — ≤ 8 МБ (SPEC.md §2).

- `sprites/` — 56 спрайтов 96×96: 4 скина (blood_angels, flesh_tearers,
  angels_vermillion, lamenters) × 14 вариантов (4 ступени × 3 состояния Изъяна
  calm/thirst/rage, Рота Смерти `dc`, дредноут `dread`); tRNS: индекс 0
  прозрачный; якорь — ноги `[48, 88]`.
- `icons/` — 16 иконок 16×16 (пункты меню, 3 набора снаряжения, блип `?`).
- `backgrounds/` — 6 фонов-панорам 240×240 (по отсеку: reactor, hive,
  cathedral, flooded, bridge, warp), 16 цветов, без прозрачности.
- `audio/jingles.json` — 8 джинглов (ping, dozor, ambush, click, result,
  death, rage, low); `audio/sfx.json` — 8 SFX (ui_click, confirm, cancel,
  vol_up, vol_down, save, sleep, error); нотные партитуры (f0, f1, мс, ампл.,
  пауза) для синтезатора 24 кГц mono S16 (`tools/emu/sound.c`).
- `manifest.json` — перечень файлов, якоря, палитры, суммарный размер.
- Шрифт с кириллицей — свой растровый 6×8 в `tools/emu/font6x8.c` (32 заглавных
  А–Я + Ё, латиница/цифры/знаки; строчные нормализуются к заглавным в рендере).

Упаковка: `tools/art/pack_assets.py` → `tools/emu/assets_data.h/.c`
(палитры RGB565 + 4bpp-ниблы; компилируются в эмулятор, Android и прошивку),
`tools/art/gen_scores.py` → `tools/emu/scores_generated.h`.
Команды — в `tools/art/README.md`.

Заглушки процедурного рисования бойца/иконок заменены ассетами; фоны
показываются в поле радара (приглушены ~25 %). Суммарно ассеты ~60 КБ
(0,7 % лимита 8 МБ); в прошивке они лежат в rodata приложения (app 867 КБ
при 4 МБ разделе), отдельный раздел `assets` 8 МБ зарезервирован.
