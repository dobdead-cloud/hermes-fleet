# wahagotchi — STATE (состояние проекта)

Дата: 2026-12-16. Задача борда: T-0020 (этап 0). Статус: **этап 0 выполнен,
стоп-точка — ждём ответов владельца и «го» на этап 1.**

## Цель

Карманный электронный питомец: космодесантник Кровавых Ангелов зачищает
скиталец «Грех Проклятия», растёт от Неофита до Сангвинарной гвардии, а игрок
следит, чтобы Красная Жажда не переросла в Чёрную Ярость. Платформа — коробка
`xingzhi-cube-1.54tft-wifi` (ESP32-S3 N16R8, ST7789 240×240, 3 кнопки, I2S,
батарея 720 мА·ч, RTC нет). Источник истины — `SPEC.md` (редакция T-0019).

## Текущее состояние

**Работает:**
- скелет проекта `core/`, `main/`, `tools/`, `assets/`;
- пустое ядро собирается `cc` (LLVM-MinGW UCRT clang 23.1.7) и тест-заглушка
  `tools/tests/test_stub.c` проходит;
- 11 JSON Schema Draft 2020-12 в `tools/content/schema/`, структурная
  самопроверка `tools/content/check_schemas.py` зелёная;
- черновики списков (`tools/content/DRAFTS.md`) и 10 вопросов (`QUESTIONS.md`)
  помечены «ждёт ответа»;
- `SPEC.md` на ноутбуке совпадает с `projects/wahagotchi/SPEC.md` в hermes-fleet
  (45 456 байт, версия T-0019).

**Не сделано (по плану):** этап 1 (ядро), контент, эмулятор, прошивка, арт,
звук. Прошивка не заливалась, VM не трогались.

## Что сделано (этап 0, SPEC.md §8)

- Скелет: `core/` (`core.h`, `core.c`, `content.h`, `README.md`), `main/`
  (`main.c`, `README.md`), `tools/` (`build_core.sh`, `tests/`, `content/`,
  `sim/`, `emu/`), `assets/` (`sprites/`, `backgrounds/`, `fonts/`, `audio/`).
- `STATE.md`, `DECISIONS.md`, `QUESTIONS.md`.
- 11 схем контента: ордена/скины, отсеки, враги, снаряжение, события, приказы
  дня, реплики, реликвии, ачивки, боссы, ветки.
- Черновики списков: 1 орден + 2 скина, 6 отсеков, 3 снаряжения, 4 ступени
  карьеры, 2 шкалы Изъяна, 6 видов блипов.
- Тест-заглушка ядра: `tools/build_core.sh`, `tools/tests/run_tests.sh`.

## Принятые решения

См. `DECISIONS.md` (журнал решений проекта). Коротко: ядро C99 без ESP-IDF;
контент — JSON с корнем-массивом и ссылками по id; текст ≤ 5 строк × 38 символов;
v1 по T-0019; схемы — 11 файлов Draft 2020-12.

## Открытые вопросы

- 10 вопросов владельцу — `QUESTIONS.md` (по 3 варианта и рекомендация).
- Черновики списков — `tools/content/DRAFTS.md`, статус «ждёт ответа».
- Полная валидация JSON по схемам и ссылочная целостность — этап 2
  (`jsonschema` на ноутбуке нет; на этапе 0 только структурная проверка).

## Следующий шаг (один)

Получить ответы владельца на `QUESTIONS.md` и «го» → этап 1: ядро на ПК
(`model`, `tick`, `progression`, `curse`, `combat`, `radar`, `fsm`, `rng`,
`save`), юнит-тесты и текстовый CLI-плеер.

## Окружение

- Рабочая копия: `%USERPROFILE%\projects\wahagotchi\`.
- Копия для парка/стратега: `projects/wahagotchi/` в клоне hermes-fleet
  (SPEC.md, STATE.md, DECISIONS.md, QUESTIONS.md, скелет и схемы синхронизированы).
- Компилятор на ноутбуке (winget, user-scope):
  `%LOCALAPPDATA%\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\llvm-mingw-20261202-ucrt-x86_64\bin\cc.exe`
  (clang 23.1.7). Запуск:
  `CC="<этот путь>" bash tools/build_core.sh` и
  `CC="<этот путь>" bash tools/tests/run_tests.sh`.
- Python 3.14.9 (stdlib); `jsonschema` не установлен.
