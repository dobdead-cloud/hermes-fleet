# tools/art — генерация и упаковка ассетов «Вахагочи» (этап 6)

Всё своё, без внешних библиотек (Python stdlib: zlib/struct/json).

| Скрипт | Что делает |
|---|---|
| `gen_assets.py` | рисует пиксель-арт и пишет PNG 4bpp (16 цветов, индексированные): 56 спрайтов 96×96 (4 скина × [4 ступени × 3 состояния Изъяна + Рота Смерти + дредноут]), 16 иконок 16×16, 6 фонов-панорам 240×240; `assets/manifest.json` — перечень, якоря `[48, 88]`, палитры |
| `pack_assets.py` | PNG → `tools/emu/assets_data.h/.c`: палитры RGB565 + упакованные ниблы 4bpp (компилируются в эмулятор/Android/прошивку) |
| `gen_scores.py` | `assets/audio/jingles.json` (8 джинглов) + `assets/audio/sfx.json` (8 SFX) → `tools/emu/scores_generated.h` (нотные партитуры для `sound.c`) |
| `qa_assets.py` | QA: 4bpp/16 цветов, tRNS-альфа (индекс 0) у спрайтов/иконок, размеры, якоря у ног, 6 фонов по отсекам, шрифт с кириллицей (32 заглавных + Ё; строчные нормализуются в рендере), 8 джинглов + 8 SFX (частоты/длительности/амплитуды), лимит ассетов ≤ 8 МБ |
| `check_gen_assets.py` | QA gen-артпака (T-0068): 72 спрайта `visual/v3/gen/sprites/{rank}_{state}.png` (96×112 RGBA, якорь: низ bbox y=110, центр x=48±1, ≤16 цветов), 12 фонов `bg/bg_*.png` (240×240, без alpha), сверка с `assets/v3/assets_v3_gen_data.c/.h` (макросы, имена и порядок 72/72/12, 18 новых состояний), палитра ≤16 в 4bpp-данных и `visual/v3/gen/ledger.json`; код 0 = PASS, 1 = FAIL; `--selftest` — самопроверка; `--strict-png-palette` — считать >16 цветов в исходных PNG ошибкой (по умолчанию WARN) |

```bash
python3 tools/art/gen_assets.py      # перерисовать PNG + manifest
python3 tools/art/pack_assets.py     # PNG → C-таблицы
python3 tools/art/gen_scores.py      # партитуры → C-заголовок
python3 tools/art/qa_assets.py       # QA, код 0 — чисто
```

Порядок спрайтов в `assets_data.c`: `skin * 14 + variant`, скины в порядке
`WAH_SKIN_*` (model.h), `variant = (stage-1)*3 + state` (0..11),
12 = Рота Смерти, 13 = дредноут. Рендер `emu_render.c` выбирает спрайт по
бойцу (скин, ступень, состояние Изъяна, флаг Роты Смерти, дредноут),
иконки меню — `ic_00..ic_11`, снаряжение — `ic_12..ic_14`, фон отсека —
`bg_<sector>` в поле радара (приглушён до ~25 %).
