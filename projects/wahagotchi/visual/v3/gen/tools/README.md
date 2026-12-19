# visual/v3/gen/tools — пайплайн генерации gen-артпака (T-0066 → T-0068)

Скрипты, которыми собран артпак `visual/v3/gen`: 72 спрайта (9 рангов × 8 состояний:
calm, repair, pray, thirst, rage, wounded, apothecary, chalice), 72 кадра
2-кадровой анимации (f2), 12 фонов 240×240.

Здесь же — перенесённые из scratch-каталога рабочие версии (только пути и способ
чтения ключа; логика промптов/постобработки не менялась).

## Ключ и окружение

- Ключ: переменная окружения `POLZA_API_KEY`. Если она не задана, скрипты читают
  `POLZA_API_KEY=...` из `$HERMES_HOME/.env` (по умолчанию `~/.hermes/.env`).
  **Сам ключ в репозиторий не кладётся никогда.**
- Рабочий каталог промежуточных файлов: `WAH_GEN_WORK` (по умолчанию
  `~/.cache/wahagotchi_gen`). Внутри — подкаталоги `polza_pilot/`, `polza_batch/`,
  `polza_states78/`, `polza_bg2/`, `polza_anim/` с сырыми PNG и JSON-ответами API
  (`usage.cost_rub` — основа ledger).
- Входные референсы: `visual/v3/gen/ref/scout_ref.jpg`, `devastator_ref.jpg`
  (calm-кадры скаута и девастатора сделаны из них, без ИИ).
- Нужен Pillow (`PIL`) для постобработки/упаковки; запросы к API — только stdlib.

## Модели Polza.ai

| модель | цена | где |
|---|---|---|
| `openai/gpt-image-2.5-flare` | 4 ₽/изобр. | базовые спрайты рангов (calm), фоны (1:1, 1K) |
| `google/gemini-nano-banana-3` | 3 ₽/изобр. | правка базового спрайта: состояния 1–5, состояния 6–7 (apothecary/chalice), кадры f2 |
| `qwen/qwen-image-3-pro`, `black-forest-labs/flux-3-image-klein` | 4,86 ₽ / 1,2 ₽ | только сравнение в тестах f2 (в финальный пак не пошли) |

Итоговые суммы и разбивка по этапам — `visual/v3/gen/ledger.json`.

## Скрипты

| скрипт | что делает |
|---|---|
| `polza_batch.py` | этап 1: 7 базовых спрайтов (gpt-image) + 5 фонов + состояния repair/pray/thirst/rage/wounded для 8 рангов (gemini edit), сырьё в `WORK/polza_batch/raw/` |
| `process_batch.py` | постобработка: хромакей (#00FF00) → кроп → 96×112 → 16 цветов → якорь (низ bbox y=110, центр x=48); фоны 1K → 240×240 NEAREST + яркость 0.65; contact sheets и `manifest.json` |
| `restore_lenses.py` | возвращает цвет линз (80,150,68) в прозрачные «дырки» глаз (5 рангов × 4 состояния) |
| `polza_states78.py` | этап 2: состояния 6–7 (apothecary, chalice) для 9 рангов (gemini edit), постобработка и `restore_lens` |
| `polza_apo_v2.py` | перегенерация апотекариона, v2 — все 9 рангов, усиленные мед-детали |
| `polza_apo_v3.py` | перегенерация апотекариона, v3 — 3 ранга (scout, sanguinary, dread_librarian) |
| `anim_frames_gen.py` | кадр 2 (f2) для 54 спрайтов 6 состояний: референс 768×1024 (спрайт ×8 на зелёном) → gemini edit |
| `anim_frames_gen78.py` | кадр 2 для 18 новых спрайтов (apothecary, chalice) |
| `build_anim.py` | сборка f1 = спрайт, f2 = ИИ-эффект + ручные штрихи/дыхание, общая палитра, GIF 288×336 в `WORK/polza_anim/final/` |
| `build_anim78.py` | то же для 18 новых состояний |
| `polza_bg2.py` | волна 2 фонов: bg_title, bg_radar, bg_results, bg_memorial, bg_apothecary, bg_chalice (gpt-image, 1:1) |
| `pack_gen_assets.py` | упаковка PNG → `assets/v3/assets_v3_gen_data.c/.h` (T-0070, `WahV3GenImage`): спрайты и кадры — 8bpp palette-indexed (палитра из фактических непрозрачных цветов PNG, индекс 0 прозрачный, RGB565, без квантования; >255 цветов — ошибка), фоны — 16bpp RGB565 raw little-endian без палитры; массивы `wah_v3_gen_{sprites,anim,bg}` и имена |

## Порядок запуска (воспроизведение)

```bash
export POLZA_API_KEY=...            # ключ Polza; в репо не хранится
export WAH_GEN_WORK=~/.cache/wahagotchi_gen   # опционально
python visual/v3/gen/tools/polza_batch.py
python visual/v3/gen/tools/process_batch.py
python visual/v3/gen/tools/polza_states78.py       # опц. перегенерации: polza_apo_v2.py, polza_apo_v3.py
python visual/v3/gen/tools/anim_frames_gen.py
python visual/v3/gen/tools/anim_frames_gen78.py
python visual/v3/gen/tools/build_anim.py
python visual/v3/gen/tools/build_anim78.py
python visual/v3/gen/tools/polza_bg2.py
python visual/v3/gen/tools/pack_gen_assets.py      # пишет assets/v3/assets_v3_gen_data.{c,h}
python tools/art/check_gen_assets.py               # QA-гейт (T-0068), код 0 = PASS
```

Скрипты не бесплатны при повторном запуске: каждый вызов Polza списывает деньги
(если у ключа есть баланс). Существующие ответы в `WORK` часть скриптов пропускает,
но полного кэширования нет — для проверки репозитория достаточно `check_gen_assets.py`
и `pack_gen_assets.py` (последний ничего не тратит).

## Замечания

- `process_batch.py` и `pack_gen_assets.py` пишут в `visual/v3/gen/…` и `assets/v3/…`
  репозитория — запускать осознанно, это меняет коммитимые файлы.
- `check_gen_assets.py` проверяет и PNG-исходники, и упакованные C-массивы
  (8bpp-палитры спрайтов/кадров без потерь против PNG, 16bpp RGB565 фонов
  пиксель в пиксель; лимита 16 цветов нет — T-0070).
