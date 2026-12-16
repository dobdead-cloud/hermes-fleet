# tools/content — контент и его схемы

Статус этапа 0: только JSON Schema и черновики списков; боевых данных контента ещё нет.

## Соглашения

- Корень каждого файла контента — **массив** сущностей; JSON Schema каждого типа
  проверяет массив (`type: array`, `items: $defs.entry`).
- Id: `^[a-z][a-z0-9_]{1,39}$`, уникальны внутри типа; ссылки между типами — по id
  (`enemy_ids`, `boss_id`, `sector_id`, `relic_id`, `line_ids`, …). Ссылочная
  целостность проверяется валидатором этапа 2.
- Текст реплик/карточек: ≤ 5 строк × 38 символов (`maxItems: 5`, `maxLength: 38`).
- Шкалы ухода и Изъяна: 0..100; статы: 0..99; сдвиги статов скинов: −10..+10.
- Черновики списков — в `DRAFTS.md`, статус «ждёт ответа» владельца.
- Схемы — JSON Schema Draft 2020-12; полная проверка через `jsonschema` — этап 2.
  На этапе 0 доступна структурная самопроверка: `python3 tools/content/check_schemas.py`.

## Схемы (11 типов)

| Файл | Сущность | Объём v1 (SPEC.md §5, T-0019) |
|---|---|---|
| `schema/orders.schema.json` | ордена/скины | 1 орден + 2 скина |
| `schema/sectors.schema.json` | отсеки | 6 |
| `schema/enemies.schema.json` | враги | ~10 типов |
| `schema/equipment.schema.json` | снаряжение | 3 набора |
| `schema/events.schema.json` | события | 20–25 |
| `schema/day_orders.schema.json` | приказы дня | 10 |
| `schema/lines.schema.json` | реплики | ≥ 300 |
| `schema/relics.schema.json` | реликвии и находки | Реликварий до 40 записей |
| `schema/achievements.schema.json` | ачивки | 20 |
| `schema/bosses.schema.json` | боссы | 2 (Магус, Патриарх) |
| `schema/branches.schema.json` | ветки карьеры | 4 ступени + развилки/Рубикон |
