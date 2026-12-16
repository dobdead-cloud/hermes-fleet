# tools/content — контент, валидатор и пакер (этап 2)

Пайплайн: **JSON → валидатор (схемы + ссылочная целостность) → пакер → C-таблицы**.
Прошивка JSON не парсит: ядро видит готовые массивы из `core/content.h` /
`core/content_data.c` (генерируются пакером, руками не правятся).

## Файлы

| Файл | Назначение |
|---|---|
| `orders.json` | 1 орден + 3 скина (палитры 16 цветов, сдвиги статов, реплики скинов) |
| `sectors.json` | 6 отсеков; порядок массива = индексы ядра 0..5 |
| `enemies.json` | 10 типов врагов |
| `equipment.json` | 3 набора снаряжения; порядок массива = индексы ядра 0..2 |
| `events.json` | 23 события-карточки + 8 срочных операций (`category: "urgent"`) |
| `day_orders.json` | 10 приказов дня (модификаторы совпадают с таблицей `core/events.c`) |
| `lines.json` | 336 реплик (этап 5: ≥300; этап 2 — 57) |
| `relics.json` | 12 находок Реликвария |
| `achievements.json` | 20 достижений |
| `bosses.json` | 2 босса: `[0]` Магус культа (60 HP), `[1]` Патриарх (100 HP) — порядок = индексы ядра |
| `branches.json` | 7 записей: 4 ступени/ветки карьеры + 2 исхода Рубикона (дредноуты); Примарис — модификатор в `progression.c` |
| `schema/*.schema.json` | 11 JSON Schema Draft 2020-12 (этап 0) |
| `wahschema.py` | мини-движок JSON Schema 2020-12 на stdlib (jsonschema на ноутбуке нет) |
| `validate.py` | схемы + ссылочная целостность + счётчики объёма v1 |
| `pack.py` | JSON → `core/content.h` + `core/content_data.c`; `--check` — сверка без записи |
| `test_validator.py` | самопроверка валидатора: 34 заведомо битых копии, ждём конкретный код ошибки |
| `check_schemas.py` | структурная самопроверка схем (этап 0) |
| `DRAFTS.md` | черновики и решения владельца по спискам |

## Команды

```
python3 tools/content/check_schemas.py
python3 tools/content/validate.py            # код 0 — чисто
python3 tools/content/test_validator.py      # 35/35 (эталон + 34 ловушки)
python3 tools/content/pack.py                # перегенерировать content.h / content_data.c
python3 tools/content/pack.py --check        # сверить сгенерированное с JSON
```

## Коды ошибок валидатора

`E_JSON` — файл не JSON/не найден; `E_SCHEMA` — нарушение схемы (тип, enum,
pattern, длина, границы, обязательные/лишние поля, oneOf/if-then); `E_DUP_ID` —
повтор id внутри типа; `E_REF` — ссылка на неизвестный id; `E_REF_KIND` —
ссылка на сущность не того вида (скин ссылается на скин, ветка сама на себя);
`E_BOSS_SECTOR` — `sector.boss_id` и `boss.sector_id` не сходятся; `E_DUP_CHOICE` —
повтор id вариантов внутри события; `E_DUP_ORDER` — повтор номера отсека;
`E_ACH_TARGET` — у условия-цели нет `target`; `E_COUNT` — объём v1 (орден 1,
отсеки 6, снаряжение 3, приказы 10, ачивки 20, боссы 2, события 20–25,
срочные 8). Предупреждения: `W_COUNTER` (реплик < 300 — теперь норма этапа 5: 336), `W_UNUSED`
(враг не входит ни в один отсек/босса), `W_LOOT_KIND` (в отсеке вид находки,
которого нет среди реликвий), `W_ORDER` (номера отсеков не 1..N).

## Ссылочная целостность (что именно проверяется)

- `orders`: ровно один `kind=order`; у скина `base_order_id` — существующий
  орден (не скин, не сам себя), `line_ids` — существующие реплики (3–4).
- `sectors`: `enemy_ids` → `enemies`; `boss_id` → `bosses` и совпадает с
  `boss.sector_id`; номера `order` уникальны и 1..6.
- `bosses`: `sector_id` → `sectors`; `enemy_id` → `enemies`; `reward.relic_id` → `relics`.
- `events`: `conditions.sector_id` → `sectors`; `relic_grant.relic_id` → `relics`;
  id вариантов уникальны внутри события.
- `lines`: `conditions.sector_id` → `sectors`; `conditions.boss_id` → `bosses`.
- `relics`: `sector_id` → `sectors`.
- `achievements`: для `sector_clear`/`boss_defeated` `condition.target` обязателен
  и указывает на существующий отсек/босса соответственно.
- `branches`: `exclusive_with` → `branches`, без самоссылки.
- Ассетные id (`background_id`, `sprite_id`, `icon_id`, `art_id`) проверяются
  только по формату: файлы ассетов — этап 6.
- Id уникальны внутри каждого из 11 типов.

## Контракт с ядром

- `core/content.h` — сгенерированный интерфейс: константы `WCH_*_COUNT`, типы,
  объявления массивов `wch_*`, `wah_content_get()` (schema_version=1, хэш
  источников `WAH_CONTENT_SOURCE_HASH`). `core/content_data.c` — сами таблицы.
- Порядок массивов `sectors`, `equipment`, `bosses` — это индексы ядра
  (0..5, 0..2, 0..1); менять порядок нельзя.
- Палитры скинов пакуются в RGB565 (`uint16_t[16]`), множители — в промилле
  (`*_milli`), тексты — указателями на строковые литералы.
- Подключено в ядре этапа 2: `sectors[].injury_risk_multiplier` (совпадает с
  `WAH_SECTOR_INJURY` в `combat.c`), `equipment[].modifiers` и
  `blip_window_mod_sec` (совпадают с таблицами `combat.c`/`radar.c`),
  `orders[].stat_shift` (совпадает с `wah_model_apply_skin`), `day_orders[].modifiers`
  (совпадает с `WAH_ORDERS` в `events.c`), `bosses[]` HP/награды (совпадают с
  `combat.c`). Остальные секторные модификаторы (`energy_drain`, `equipment_drain`,
  `agility_penalty`, `rage_multiplier`, `blip_rate_multiplier`, `loot_bonus`,
  `random_effect_chance`) в ядре этапа 2 не подключены — зарезервированы под
  этапы 5–7; опасности отсеков сейчас работают через окно/вид блипа (улей 4 с)
  и множитель травматизма.
- `core/tests/test_content.c` проверяет упакованные таблицы из C: счётчики,
  уникальность id, все перекрёстные ссылки, палитры, лимиты строк.

## Объём этапа 2

Этап 2 даёт рабочий seed: структура всех 11 типов валидна и упакована, но
текстовый объём v1 ещё не набран (57 реплик против ≥300; вычитка владельцем и
добивка контента — этап 5). Валидатор на этапе 2 пропускает это как
предупреждение `W_COUNTER`, на `--stage 5` — ошибка `E_COUNT`.
