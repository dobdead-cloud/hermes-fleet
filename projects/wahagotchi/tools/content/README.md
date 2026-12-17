# tools/content — контент v3, валидатор и пакер

Пайплайн: **JSON → валидатор (схемы + ссылочная целостность) → пакер → C-таблицы**.
Прошивка JSON не парсит: ядро видит готовые массивы из `core/content.h` /
`core/content_data.c` (генерируются пакером, руками не правятся).

## Файлы v3 (8 типов)

| Файл | Назначение |
|---|---|
| `names.json` | 24 имени для «Брат %s» (без повтора подряд, `lastNameIndex`) |
| `ranks.json` | 7 ступеней (ранги 0..6): уровни/XP, тексты экипировки и способностей, доступные вылазки/патрули |
| `places.json` | 6 названий секторов — только декоративная строка `МЕСТО:` |
| `enemies.json` | 5 типов врагов: одиночный генокрад, стая, прыгун, культист-стрелок, Патриарх (100 HP, 2 фазы) |
| `relics.json` | 40 реликвий, 4 тира × 10: id, name, tier, effect, params (ключ/значение) |
| `achievements.json` | 12 достижений: id, name, description, trigger |
| `day_orders.json` | 10 Приказов дня под радар/HP/AR/TH/RG/вылазки |
| `lines.json` | ≥300 реплик: состояния, ранги, места, Патриарх, советы, хроника |

Старые сущности v1 (события-карточки, отсеки-выбор, 3 набора снаряжения, боссы,
ветки, ордена/скины) удалены из контента v3 и из `content.h/c`.

## Команды

```
python3 tools/content/check_schemas.py
python3 tools/content/validate.py --stage 5
python3 tools/content/test_validator.py
python3 tools/content/pack.py
python3 tools/content/pack.py --check
```

## Схемы и коды ошибок

Схемы — `schema/*.schema.json` (8 JSON Schema Draft 2020-12), движок —
`wahschema.py` (stdlib). Коды валидатора: `E_JSON`, `E_SCHEMA`, `E_DUP_ID`,
`E_REF`, `E_ACH_TARGET`, `E_RELIC_TIER`, `E_COUNT`.

## Контракт с ядром

- `core/content.h` — `WCH_*_COUNT`, `WCH_NAME_PREFIX`, enum-ы, структуры
  `wah_content_*`, объявления `wch_names`, `wch_ranks`, `wch_places`,
  `wch_enemies`, `wch_relics`, `wch_achievements`, `wch_day_orders`, `wch_lines`,
  `wah_content_get()` (`WAH_CONTENT_SCHEMA_VERSION = 3`, хэш источников).
- `core/content_data.c` — сами таблицы; генерируется `pack.py`.
- Параметры реликвий пакуются в `{ uint8_t key; int16_t value; }` (enum
  `wah_content_relic_param_key`), множители — в промилле, флаги рангов — в маски.
