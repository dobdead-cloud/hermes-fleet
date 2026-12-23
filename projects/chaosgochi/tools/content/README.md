# tools/content — контент Chaosgochi v1, валидатор и пакер

Пайплайн: **JSON → валидатор (JSON Schema + смысловые инварианты) → пакер →
C-таблицы**. Прошивка JSON не парсит: ядро видит `core/content.h` /
`core/content_data.c` (генерируются `pack.py`, руками не правятся).

## Файлы (6 типов)

| Файл | Назначение |
|---|---|
| `ranks.json` | 9 форм: 8 видимых рангов (порог XP 0/200/500/700/900/1450/2150/3000) + тайный Демон-принц (`xp: null`, `visible: false`) |
| `items.json` | 6 ресурсов «Подношений»: старт, дельты HP/щита/Хаоса/ярости/воли, описание |
| `games.json` | 6 мини-игр: секунды, цена Хаоса, XP победа/проигрыш, урон, бонусы победы, `min_rank` (1 = Отступник), `drop_pct[6]` (сумма 100), `rules` (числа механики) |
| `paths.json` | 5 путей Хаоса: условие, эффект, `params` (порог `need` и бонус `bonus` — см. `PATH_PARAM_ORDER` в `pack.py`) |
| `rules.json` | объект: дневной кап, сон-окно, часовой тик, помощь 6 ч, экстренное Подавление, Ярость-спасение, скрытые дельты, пути, Вознесение, гарантия реликвий на боссах |
| `texts.json` | тексты интерфейса: `id` (ЗАГЛАВНЫМИ), `text`; enum в C — `CGI_TXT_<ID>` |

Схемы — `schema/*.schema.json` (JSON Schema Draft 2020-12, проверяются
`cgischema.py`, stdlib). Коды валидатора: `E_JSON`, `E_SCHEMA`, `E_DUP_ID`,
`E_COUNT`, `E_ORDER`, `E_SUM`, `E_RULES`.

## Команды

```
python tools/content/validate.py
python tools/content/test_validator.py
python tools/content/pack.py
python tools/content/pack.py --check
```

## Контракт с ядром (`core/content.h`)

- `CGI_CONTENT_SCHEMA_VERSION = 1`, `CGI_CONTENT_HASH` (4 байта sha256 от всех
  JSON), `CGI_*_COUNT`.
- Enum-ы: `CGI_RANK_*` (9), `CGI_GAME_*` (6: Duel, Invasion, Ritual, Forge,
  Arena, Control), `CGI_ITEM_*` (6: Energy, Soul, Essence, Heart, Crystal,
  Relic), `CGI_PATH_*` (0 = NONE, 1..5 = Blood…Undivided; индекс в
  `cgi_paths` = `CGI_PATH_TABLE_INDEX(p)`), `CGI_HEV_*` (8 событий скрытых
  шкал), `CGI_TXT_*`, `CGI_RULE_*` (ключи правил; массивы развёрнуты в
  `<key>_0..N`).
- `cgi_content_get()` → `ranks/games/items/paths/hidden_deltas/texts/tuning`,
  `relic_floor_boss[]` и `relic_floor_relics[]` (боссы 10/20/30 → 1/2/3).
- `cgi_game.rules[CGI_RULE_KEY_COUNT]` — `int16_t`, отсутствующий у игры ключ
  = 0; `cgi_path.need` — порог счётчика, `cgi_path.bonus` — величина бонуса.
- `cgi_item` — дельты открытых шкал (`int8_t`), скрытые дельты берутся из
  `cgi_hidden_deltas` по событиям (`CGI_HEV_*`).
