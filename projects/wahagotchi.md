# wahagotchi — карманный тамагочи Space Hulk

## Цель

Электронный питомец на ESP32-S3: боец Кровавых Ангелов зачищает космический
скиталец «Грех Проклятия» — растёт от неофита до Сангвинарной гвардии (или
дредноута Фуриозо), а игрок следит, чтобы Красная Жажда не переросла в Чёрную
Ярость. Тамагочи + карманная RPG + блип-сканер в простое. Редакция сужена до
одного ордена (+3 скина), 6 отсеков скитальца, генокрады ~80 % встреч.

## Текущее состояние (что работает, что нет)

**Работает (этап 5, T-0027; этап 4 — T-0026; этап 3А — T-0025; этап 3 — T-0024;
этап 2 — T-0022; этап 1 — T-0021; этап 0 — T-0020; идём дальше по общему «го»
владельца, стоп-точки сняты им на время отъезда):**
- этап 0: скелет `projects/wahagotchi/`, `STATE.md`, `DECISIONS.md`,
  `QUESTIONS.md`, 11 JSON Schema Draft 2020-12 (`tools/content/schema/`),
  `check_schemas.py` зелёный; ответы владельца §11 внесены; объём v1 —
  1 орден + 3 скина (Плакальщики);
- этап 1: ядро `core/` — `model`, `tick`, `progression`, `curse`, `combat`,
  `radar`, `events`, `fsm`, `rng`, `save`, `game`; собирается `cc`
  (LLVM-MinGW UCRT clang 23.1.7);
- этап 2: контент-пайплайн JSON → валидатор → пакер:
  - `tools/content/*.json` — 11 файлов seed-контента: 4 ордена/скина,
    6 отсеков, 10 врагов, 3 снаряжения, 20 событий + 8 срочных, 10 приказов
    дня, 57 реплик, 12 реликвий, 20 ачивок, 2 босса, 7 веток;
  - `tools/content/validate.py` (+ `wahschema.py`, свой мини-движок JSON Schema
    2020-12 на stdlib) — схемы + вся ссылочная целостность; `test_validator.py`
    ловит 34/34 заведомо битых копий;
  - `tools/content/pack.py` → сгенерированные `core/content.h` (наполнен:
    schema_version 1, `WCH_*_COUNT`, таблицы `wch_*`) и `core/content_data.c`;
    `--check` сверяет с JSON;
  - `tools/sim/simulate.py` (Python stdlib): 1000 жизней за 30 игровых суток +
    1000 зачисток с радаром; 0 тупиков, 0 NaN; коридоры пройдены на сидах
    20261216, 1, 777, 20261217;
  - балансные числа этапа 2 перенесены в ядро (распад шкал 6 / 1-за-90-мин /
    2 / 2 ед./ч; кормление +25 Сытости, +12 Энергии; Искусство +12 Снаряжения;
    Красная чаша раз в сутки — кулдаун 1440 мин; пороги XP 300/900/1800; XP
    6×, реквизиция 5×, травма (4+factor); тяжёлая травма +25 Ярости);
    сейв — версия 2, 1824 байта (`chalice_ready_tick`);
  - коридоры исходов: смертей 30–60% (51,5%), Рота Смерти 8–30% (13,9%),
    Сангвинарная гвардия 20–45% (36,1%), медиана 8–20 суток (14,8),
    пропущенных блипов 8–25% (12,2%), травм от засад 0,20–0,60 на зачистку
    (0,33);
- этап 3 (T-0024): SDL2-эмулятор `tools/emu/` — окно 720×720 (кадр 240×240 ×3,
  целочисленный масштаб), 30 FPS, три кнопки с клавиатуры (VOL− Up/Left,
  VOL+ Down/Right, BOOT Space/Enter; короткое ≤350 мс, долгое ≥700 мс,
  автоповтор 400/120 мс), все экраны §6/§7, свой кадр RGB565, свой шрифт 6×8
  с кириллицей, процедурные спрайты-заглушки 96×96 (4 кадра ожидания) и
  иконки 16×16; сборка `tools/emu/build_emu.sh` (LLVM-MinGW clang 23.1.7 +
  SDL2 2.32.10 MinGW x86_64 в `build/sdl2/`);
  - самотест `--selftest --shots build/emu_shots` через SDL-события клавиатуры:
    неофит → зачистка 15 мин с 3 блипами (2 дозора + пропуск → засада) → итоги
    → голод до Ярости 100 → сцена «Чёрная Ярость» / меню из 5 пунктов → 3
    вылазки Роты Смерти → гибель → мемориал → наследник-Плакальщик — **PASS**
    (1434 кадра, 26 снимков BMP, fails=0);
  - бенчмарк радара `--benchmark 3`: **30.00 FPS** (90 кадров за 3.00 с, avg
    1,49–2,74 мс, max 19–23 мс, renderer direct3d); сейв ядра v2 1824 байта;
- этап 3А (T-0025): тестовый APK Android `android/` — обёртка SDL2-эмулятора
  этапа 3 поверх того же `core/` (C99) и `tools/emu/`; Gradle 8.9 + AGP 8.7.3,
  JDK 17.0.21.1, compileSdk 34, build-tools 34.0.0, NDK 27.2.12479018,
  CMake 3.22.1, SDL2 2.32.10 из `build/sdl2-src/`; `add_library(main SHARED)`
  + SDL2/SDL2main; `./gradlew assembleDebug` → `app-debug.apk` 1 747 516 байт,
  arm64-v8a + x86_64, sha256 `74b21faf…`; портрет, fullscreen + immersive
  (`MainActivity`), `SDL_RenderSetLogicalSize(240,240)`, три экранные кнопки
  VOL−/BOOT/VOL+ по `SDL_FINGERDOWN/UP` (короткое/долгое/автоповтор как у
  клавиш), ассеты из APK (`assets/wahagotchi/` через AAssetManager), сейв в
  `files/wahagotchi_emu.sav`, флаги `selftest.flag`/`benchmark.flag`, FPS-лог;
  проверено на эмуляторе Android 14 x86_64 (aosp_atd, WHPX): `adb install` OK,
  самотест полного цикла на устройстве **PASS** (fails=0, 1434 кадра, 26 BMP),
  ассет 418 байт, FPS 30.00, benchmark 28.16 FPS (avg 15.1 мс, swiftshader);
  касаниями `adb input tap` пройдены все экраны (неофит → приказ → меню →
  отсек → снаряжение → длительность → брифинг → радар 4:59 → пустой дозор →
  «Отступить?» → итоги → карточка → реликварий → хроника → настройки → сон →
  пробуждение) — 22 скриншота `android/screenshots/`;
- 12 юнит-тестов `tools/tests/test_*.c` — 12/12 PASS (добавлен `test_content`:
  упакованный контент из C); CLI-плеер собирается; валидатор/пакер зелёные;
- `SPEC.md` на ноутбуке совпадает с `projects/wahagotchi/SPEC.md` (49 774 байта,
  sha256 `0861793b…`).

- этап 4 (T-0026): прошивка ESP-IDF 6.1.1 для платы `xingzhi-cube-1.54tft-wifi`:
  `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv` (nvs 24К, factory 4 МБ,
  assets 8 МБ), `main/` — BSP ST7789 SPI3 80 МГц (`esp_lcd`, полосы 16 строк
  DMA, LEDC-подсветка), кнопки GPIO0/40/39 (антидребезг 20 мс), I2S TX 24 кГц
  mono, ADC2 ch6 + GPIO38 батарея, NVS + VFS `/wah/save` (слоты a/b + seq);
  `Emu` в PSRAM, цикл 30 FPS, тик 1 игр. мин/мин, автосейв 5 с; общий код
  этапа 3; звук `tools/emu/sound.c/.h` (трекер событий + квадратный синтез,
  SDL-аудио в эмуляторе, WAV `--sound-wav` + `check_wav.py`, `Emu.battery_pct`);
  сборка на VM: `wahagotchi.bin` 389 408 Б → после этапа 5 433 024 Б
  (sha256 `fedd8ae8…`), DIRAM 74 822 Б + IRAM 16 384 Б; коробки нет —
  критерии этапа проверены в эмуляторе: ПК selftest PASS + звук (ping=6 dozor=5
  ambush=1, WAV 4,43 с), 30.00 FPS, 12/12 тестов; Android APK PASS;
  заливка, старт ≤2 с, рантайм-RAM и ток в ST_RADAR не измерялись;
- этап 5 (T-0027): контент v1 — `lines.json` 336 реплик (career 36, calm 46,
  thirst 46, rage 46, death_company 26, dreadnought 18, sector 24, boss 20,
  advice 46, event 28), `events.json` 23 обычных + 8 срочных, ачивок 20,
  реликвий 12, приказов 10, отсеков 6, врагов 10, снаряжения 3, боссов 2,
  веток 7; `validate.py --stage 5` — 0 ошибок, 0 предупреждений;
  `test_validator.py` 35/35; `core/content.h/.c` перегенерированы (хэш
  `0x91FD3892`), `test_content` обновлён, 12/12 тестов; Android APK 1 900 769 Б
  (sha256 `f9eda111…`); вычитка владельцем не проведена (в отъезде) — остаётся
  на его возвращение.

**Не начато:** арт/звук (6), мини-игры/боссы (7), полировка (8), Wi-Fi (9);
вычитка контента владельцем. Железа в руках нет — коробка заказана.

## Что сделано

- Этап 0: скелет, схемы, списки, 10 вопросов/ответов, третий скин.
- Этап 1: модули ядра по SPEC.md §3–§4; 11 тестов; CLI-плеер; скрипты сборки.
- Этап 2 (T-0022): валидатор и пакер контента, seed-контент 11 типов,
  сгенерированные `core/content.h`/`core/content_data.c`, `test_content`,
  headless-симулятор 1000 жизней + 1000 зачисток, балансные числа в ядре,
  коридоры в `DECISIONS.md` и `reports/T-0022.md`.
- Этап 3 (T-0024): SDL2-эмулятор 240×240 ×3 (`tools/emu/emu.h`, `emu_core.c`,
  `emu_render.c`, `emu_main.c`, `font6x8.h/.c`, `make_font.py`, `build_emu.sh`,
  `README.md`), все экраны §6/§7, спрайты-заглушки, самотест полного цикла
  через SDL-события клавиатуры (PASS), замер 30.00 FPS, 14 ключевых PNG +
  контактный лист `tools/emu/screenshots/`, `reports/T-0024.md`.
- Этап 3А (T-0025): `android/` (Gradle, `MainActivity.java`, `org/libsdl/app`,
  `jni/CMakeLists.txt`, `fetch_sdl2.sh`, `README.md`, `screenshots/`),
  Android-ветки в `tools/emu/emu_main.c`, `reports/T-0025.md`.
- Этап 4 (T-0026): `main/` BSP + корневые `CMakeLists.txt`, `sdkconfig.defaults`,
  `partitions.csv`, `tools/emu/sound.c/.h`, `check_wav.py`, `reports/T-0026.md`.
- Этап 5 (T-0027): `tools/content/lines.json` (336), `events.json` (23+8),
  перегенерированные `core/content.h/.c`, `reports/T-0027.md`.

## Принятые решения и почему

- Полный журнал — `projects/wahagotchi/DECISIONS.md`.
- Ядро — портируемый C99 без ESP-IDF (SPEC §3): одна логика на ПК и в прошивке.
- Контент — JSON с корнем-массивом сущностей, id `^[a-z][a-z0-9_]{1,39}$`,
  ссылки по id; прошивка JSON не парсит — только сгенерированные C-таблицы.
- Порядок массивов `sectors`, `equipment`, `bosses` — индексы ядра; палитры
  пакуются в RGB565, множители — в промилле.
- Лимиты текста ≤ 5 строк × 38 символов; статы 0..99; шкалы 0..100.
- v1: 2 мини-игры, 2 босса, ≥300 реплик, 20–25 событий, 10 приказов, 8 срочных
  операций, 20 ачивок, 8 сцен; зачистки 5/15/45 мин; 1 орден + 3 скина.
- Ответы владельца (§11): Рота Смерти — 3–5 вылазок, число скрыто и
  фиксируется по seed; имя — генератор 20–30 имён/эпитетов; скины
  Расчленители, Ангелы Вермиллион, Плакальщики; полоски Изъяна на главном,
  числа — в карточке бойца; тон — пафос 80/20 с сухим чёрным юмором;
  звук — только джинглы/SFX; зачистка всегда на радаре; мини-игры v1 —
  «Стрельба» и «Блок»; Wi-Fi/NTP в v1 не нужен.
- Этап 2: свой мини-движок JSON Schema (jsonschema на ноутбуке нет); seed
  контента 57 реплик (≥300 — этап 5); Красная чаша — ритуал раз в сутки;
  сейв v2 1824 байта; коридоры исходов зафиксированы (см. STATE.md).
- Этап 5: контент v1 — 336 реплик (career 36, calm/thirst/rage/advice по 46,
  death_company 26, dreadnought 18, sector 24, boss 20, event 28), 23 события +
  8 срочных, ачивок 20; `validate.py --stage 5` 0 ошибок/0 предупреждений,
  `test_validator` 35/35, `core/content.h/.c` перегенерированы (хэш 0x91FD3892);
  вычитка владельцем — после возвращения.
- Этап 6: свои ассеты в `assets/` (PNG 4bpp, 16 цветов): 56 спрайтов 96×96
  (4 скина × 14: 4 ступени × 3 состояния Изъяна + Рота Смерти + дредноут),
  16 иконок 16×16, 6 фонов 240×240 (по отсекам), 8 джинглов + 8 SFX в
  `assets/audio/{jingles,sfx}.json`, шрифт 6×8 с кириллицей; генератор
  `tools/art/gen_assets.py`, упаковка `pack_assets.py` → `tools/emu/assets_data.{h,c}`,
  `gen_scores.py` → `tools/emu/scores_generated.h`, QA `tools/art/qa_assets.py`
  зелёный (59 476 Б = 0,7 % лимита 8 МБ); рендер бойца/иконок на ассетах,
  фон отсека в поле радара (~25 % яркости); `sound.c` играет партитуры;
  ПК selftest PASS, 30.00 FPS; Android APK 1 961 590 Б (sha256 069a8821…),
  прошивка 867 056 Б (sha256 339df8ac…), DIRAM 74 822 Б. Ассеты в rodata
  приложения, раздел assets 8 МБ зарезервирован. Полный журнал — `DECISIONS.md`.
- Этап 3: SDL2 2.32.10 MinGW x86_64 в `build/sdl2/` (не коммитится); окно
  720×720 = 240×240 ×3; свой RGB565-кадр и шрифт 6×8; тик по умолчанию
  1 игр. мин/с (настройка 1/60, 1, 10 мин/с), радар в реальном времени;
  самопроверка ускоряет виртуальные часы (радар ×60, голод ×600); звук —
  этап 6, мини-игры/боссы — этап 7 (заглушки). Полный журнал — `DECISIONS.md`.
- Этап 3А: Android-обёртка в `android/` (шаблон SDL2 android-project, тот же
  `core/` и `tools/emu/`), SDL2 2.32.10 из `build/sdl2-src/` (не коммитится);
  портрет/immersive, `SDL_RenderSetLogicalSize(240,240)` на кадр игры,
  кнопки в пикселях окна под квадратом (логический размер между кадрами
  сброшен — иначе SDL отдаёт касания в координатах квадрата и зажимает их
  в 1.0), ассеты APK, флаги самотеста/бенчмарка; JDK 17 / SDK 34 / NDK r27c /
  Gradle 8.9; APK только debug (ключ Gradle вне репозитория). Полный журнал —
  `DECISIONS.md`.
- Конец этапа при закрытых вопросах: напоминание о новом сеансе + готовый
  промт следующего этапа (правило SPEC §0, шаблоны `STAGE_PROMPTS.md`).

## Открытые вопросы

- Вопросы владельца §11 закрыты 2026-12-16; открытых нет.
- Контент v1: 57 реплик из ≥300 — добивка и вычитка владельцем на этапе 5.
- Секторные модификаторы (кроме множителя травматизма), пассивные бонусы
  реликвий, карточки событий и срочные операции в ядре этапа 2 не подключены и
  в коридоры не входят.

## Следующий шаг (один)

Этап 7: мини-игры «Стрельба» (перегрев/заклинивание) и «Блок», 2 босса
(Магус, Патриарх) на 5–10 ходов, срочные операции; 0 зависаний; перегрев и
заклинивание проверены тестом. Текущее состояние — `projects/wahagotchi/STATE.md`,
последний отчёт — `reports/T-0028.md`; журнал решений — `projects/wahagotchi/DECISIONS.md`.

## Артефакты

- Спека: `projects/wahagotchi/SPEC.md`
- Состояние: `projects/wahagotchi/STATE.md`
- Решения: `projects/wahagotchi/DECISIONS.md`
- Вопросы и ответы: `projects/wahagotchi/QUESTIONS.md`
- Промты этапов: `projects/wahagotchi/STAGE_PROMPTS.md`
- Списки: `projects/wahagotchi/tools/content/DRAFTS.md`
- Схемы: `projects/wahagotchi/tools/content/schema/` (11 файлов)
- Контент и пайплайн: `projects/wahagotchi/tools/content/` (`*.json`,
  `validate.py`, `pack.py`, `wahschema.py`, `test_validator.py`, `README.md`)
- Симулятор: `projects/wahagotchi/tools/sim/simulate.py`, `README.md`
- Ядро: `projects/wahagotchi/core/` (`content.h`, `content_data.c`, модули C99)
- Тесты: `projects/wahagotchi/tools/tests/` (12 файлов)
- CLI-плеер: `projects/wahagotchi/tools/cli/cli_player.c`
- Эмулятор: `projects/wahagotchi/tools/emu/` (`emu.h`, `emu_core.c`,
  `emu_render.c`, `emu_main.c`, `font6x8.h/.c`, `make_font.py`, `build_emu.sh`,
  `README.md`, `screenshots/` — 14 PNG + `stage3_screens.png`)
- Android (этап 3А): `projects/wahagotchi/android/` (`build.gradle`,
  `app/build.gradle`, `AndroidManifest.xml`, `MainActivity.java`,
  `org/libsdl/app/*`, `jni/CMakeLists.txt`, `fetch_sdl2.sh`, `README.md`,
  `screenshots/` — 22 PNG + `stage3a_screens.png`)
- Отчёты: `reports/T-0020.md`, `reports/T-0021.md`, `reports/T-0022.md`,
  `reports/T-0024.md`, `reports/T-0025.md`, `reports/T-0026.md`,
  `reports/T-0027.md`
- Тулчейн: ESP-IDF 6.1.1 на VM (`/opt/esp-idf`, сборка платы проверена T-0013);
  на ноутбуке — LLVM-MinGW UCRT clang 23.1.7 (winget user-scope);
  Python 3.14.9 stdlib (jsonschema нет).
