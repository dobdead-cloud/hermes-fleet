# wahagotchi — STATE (состояние проекта)

Дата: 2026-12-16. Задача борда: T-0028 (этап 6). Статус: **этап 6 выполнен
(арт и звук, QA зелёный; вычитка контента владельцем — после возвращения),
идём дальше без стоп-точки — этап 7.**

## Цель

Карманный электронный питомец: космодесантник Кровавых Ангелов зачищает
скиталец «Грех Проклятия», растёт от Неофита до Сангвинарной гвардии, а игрок
следит, чтобы Красная Жажда не переросла в Чёрную Ярость. Платформа — коробка
`xingzhi-cube-1.54tft-wifi` (ESP32-S3 N16R8, ST7789 240×240, 3 кнопки, I2S,
батарея 720 мА·ч, RTC нет). Источник истины — `SPEC.md` (T-0019 + ответы §11).

## Текущее состояние

**План:** этап 7 (мини-игры и боссы) → 8 (этапы 0–6 закрыты).

**Работает:**
- этап 0: скелет, 11 JSON Schema Draft 2020-12, `tools/content/check_schemas.py`
  зелёный, ответы владельца §11 внесены, объём v1 — 1 орден + 3 скина;
- этап 1: ядро `core/` (модель, тик, карьера, Изъян, травмы, события, бой,
  радар, FSM, RNG, save/load) собирается `cc`; 12 юнит-тестов зелёные
  (включая новый `test_content`); текстовый CLI-плеер собирается;
- этап 2 (T-0022):
  - контент-пайплайн: 11 JSON-файлов `tools/content/*.json` (4 ордена/скина,
    6 отсеков, 10 врагов, 3 снаряжения, 20 событий + 8 срочных, 10 приказов
    дня, 57 реплик, 12 реликвий, 20 ачивок, 2 босса, 7 веток);
  - валидатор `tools/content/validate.py`: свой мини-движок JSON Schema
    2020-12 (`wahschema.py`, stdlib) + ссылочная целостность; самопроверка
    `test_validator.py` — 34 ловушки, 35/35;
  - пакер `tools/content/pack.py`: JSON → `core/content.h` +
    `core/content_data.c` (генерируется; `--check` сверяет); `content.h`
    наполнен (schema_version 1, `WCH_*_COUNT`, таблицы `wch_*`);
  - симулятор `tools/sim/simulate.py` (Python stdlib): 1000 жизней за 30
    игровых суток + 1000 зачисток с радаром; 0 тупиков, 0 NaN; коридоры
    пройдены на сидах 20261216, 1, 777, 20261217;
  - балансные числа этапа 2 перенесены в ядро (распад шкал, восстановление
    Энергии/Снаряжения, кулдаун чаши 1440 мин, пороги XP 300/900/1800,
    формулы XP/реквизиции/травм, Ярость от тяжёлых травм +25); сейв — версия 2,
    1824 байта;
  - коридоры исходов записаны в `DECISIONS.md` и `reports/T-0022.md`.
- этап 3 (T-0024):
  - `tools/emu/`: SDL2-эмулятор `wahagotchi_emu.exe` — окно 720×720 (кадр
    240×240 ×3, целочисленный масштаб), 30 FPS, три кнопки с клавиатуры
    (VOL− Up/Left, VOL+ Down/Right, BOOT Space/Enter; короткое ≤350 мс, долгое
    ≥700 мс, автоповтор 400/120 мс), все экраны SPEC.md §6/§7, свой
    программный кадр RGB565, свой шрифт 6×8 с кириллицей, процедурные
    спрайты-заглушки 96×96 (4 кадра ожидания) и иконки 16×16;
  - самотест `--selftest` через SDL-события клавиатуры: полный цикл (неофит →
    зачистка 15 мин с 3 блипами: 2 дозора + пропуск → засада → итоги → голод
    до Ярости 100 → сцена «Чёрная Ярость» / меню из 5 пунктов → 3 вылазки
    Роты Смерти → гибель → мемориал → наследник-Плакальщик) — **PASS**,
    1434 кадра, 26 снимков BMP;
  - бенчмарк радара `--benchmark 3`: **30.00 FPS** (90 кадров за 3.00 с,
    avg 1.49–2.74 мс, max 19–23 мс, renderer direct3d);
  - сборка `tools/emu/build_emu.sh` (LLVM-MinGW clang 23.1.7 + SDL2 2.32.10
    MinGW x86_64 из `build/sdl2/`), 12 юнит-тестов ядра 12/12 PASS,
    валидатор/пакер контента зелёные, `core/` не менялся.

- этап 3А (T-0025): тестовый APK Android `android/` — обёртка SDL2-эмулятора
  этапа 3 поверх того же `core/` (C99) и `tools/emu/` (шаблон SDL2
  `android-project`, Gradle 8.9 + AGP 8.7.3, JDK 17.0.21.1, compileSdk 34,
  build-tools 34.0.0, NDK 27.2.12479018, CMake 3.22.1, SDL2 2.32.10 из
  `build/sdl2-src/`); `./gradlew assembleDebug` → `app-debug.apk` 1 747 516
  байт, ABIs arm64-v8a + x86_64 (sha256 `74b21faf…`); портрет, fullscreen +
  immersive (MainActivity), `SDL_RenderSetLogicalSize(240,240)` на ширину
  экрана, три экранные кнопки по `SDL_FINGERDOWN/UP` (VOL− | BOOT | VOL+,
  удержание/автоповтор как у клавиш), ассеты из APK (`assets/wahagotchi/`
  через SDL_RWFromFile/AAssetManager), сейв в `files/wahagotchi_emu.sav`,
  флаг-файлы `selftest.flag` / `benchmark.flag` для прогона на устройстве,
  лог FPS в logcat;
  - проверено на эмуляторе Android 14 x86_64 (aosp_atd, WHPX): установка
    `adb install` OK; самотест полного цикла на устройстве **PASS**
    (fails=0, 1434 кадра, 26 BMP), ассет 418 байт прочитан; FPS 30.00
    (150–151 кадр / 5 с), benchmark 3 с: 28.16 FPS, avg 15.1 мс, max 218 мс
    (software GL swiftshader); сценарий касаний `adb input tap` по всем
    экранам (неофит → приказ → меню → отсек → снаряжение → длительность →
    брифинг → радар 4:59 → «пустой дозор» → «Отступить?» → итоги → карточка
    бойца → реликварий → хроника → настройки → сон → пробуждение) — 22
    скриншота в `android/screenshots/`.

- этап 4 (T-0026): прошивка ESP32-S3 `main/` + корневые `CMakeLists.txt`,
  `sdkconfig.defaults`, `partitions.csv`; BSP платы `xingzhi-cube-1.54tft-wifi`
  (ST7789 240×240 SPI3 80 МГц + LEDC-подсветка, кнопки GPIO0/40/39 с
  антидребезгом, I2S TX 24 кГц mono, ADC2 ch6/GPIO38 батарея, NVS+VFS
  `/wah/save` два слота) и общий код этапа 3 (`emu_core`, `emu_render`,
  `font6x8`, `sound`, `core/*`); `Emu` в PSRAM (115 КБ кадра не во внутренней
  RAM); цикл 30 FPS, тик 1 игр. мин/мин, автосейв раз в 5 с, подсветка 0 в
  `ST_SLEEP`; собрано на VM (ESP-IDF 6.1.1, `idf.py set-target esp32s3`):
  `wahagotchi.bin` 389 408 байт (0x5f120, sha256 `79c75969…`), bootloader
  22 448, partition-table 3 072; `idf.py size`: DIRAM 74 822 Б (21,89 %),
  IRAM 16 384 Б, flash code 198 818 + data 106 468; прошивка не заливалась;
  - звук `tools/emu/sound.c/.h` (общий для ПК, Android, ESP32): трекер событий
    (пинг блипа, дозор, сирена засады, клик, итоги, гибель, Рота Смерти,
    мемориал), квадратный синтез 24 кГц S16 mono, SDL-аудио в эмуляторе
    (ПК/Android), WAV самотеста `--sound-wav` + `tools/emu/check_wav.py`;
    `Emu.battery_pct` (100 по умолчанию; на железе — ADC);
  - проверка этапа 4 в эмуляторе: ПК `--selftest --sound-wav` PASS (1434 кадра,
    26 BMP, звук ping=6 dozor=5 ambush=1 click=20 result=3 death=1 rage=1 low=1,
    WAV 4,43 с 106 440 сэмплов, peak 5600, rms 4989); `--benchmark 3` 30.00 FPS
    (90 кадров, avg 1,689 мс); 12/12 юнит-тестов ядра PASS; Android APK
    пересобран с звуком (1 752 496 байт, sha256 `2dce1351…`), самотест на
    эмуляторе Android PASS со счётчиками звука.

- этап 5 (T-0027): контент v1 — `tools/content/lines.json` 336 реплик
  (career 36, calm 46, thirst 46, rage 46, death_company 26, dreadnought 18,
  sector 24, boss 20, advice 46, event 28; лимит ≤5×38 соблюдён, все тексты
  свои), `events.json` 23 обычных события + 8 срочных (итого 31),
  достижений 20, реликвий 12, приказов 10, отсеков 6, врагов 10,
  снаряжения 3, боссов 2, веток 7; `validate.py --stage 5` — 0 ошибок,
  0 предупреждений; `test_validator.py` 35/35; пакер → `core/content.h`
  (303 строки) + `core/content_data.c` (1650 строк, 159 722 байта, хэш
  источников `0x91FD3892`); `test_content` обновлён под новые счётчики,
  12/12 тестов ядра PASS; эмулятор ПК selftest PASS (1434 кадра); Android
  APK пересобран (1 900 769 байт, sha256 `f9eda111…`); прошивка на VM
  пересобрана (`wahagotchi.bin` 433 024 байта, sha256 `fedd8ae8…`).
  Вычитка владельцем по 3–5 реплик на пачку — владелец в отъезде, остаётся
  на его возвращение (помечено как незакрытый пункт этапа 5).

- этап 6 (T-0028): арт и звук — свои ассеты `assets/` (PNG 4bpp, 16 цветов):
  56 спрайтов 96×96 (4 скина × 14 вариантов: 4 ступени × 3 состояния Изъяна +
  Рота Смерти + дредноут; tRNS-альфа, якорь `[48,88]`), 16 иконок 16×16,
  6 фонов-панорам 240×240 (по отсекам), 8 джинглов + 8 SFX в
  `assets/audio/{jingles,sfx}.json`, шрифт свой 6×8 с кириллицей (32+Ё);
  генератор `tools/art/gen_assets.py`, упаковка `pack_assets.py` →
  `tools/emu/assets_data.h/.c` (2,28 МБ C-таблиц), `gen_scores.py` →
  `tools/emu/scores_generated.h`, QA `tools/art/qa_assets.py` — **QA OK**
  (палитра 4bpp/16, tRNS, якоря, 6 отсеков, 8/8 партитур, ассеты 59 476 Б =
  0,7 % лимита 8 МБ); рендер бойца/иконок переведён на ассеты, фон отсека
  рисуется в поле радара (приглушён ~25 %); `sound.c` играет партитуры из
  `scores_generated.h`; ПК selftest PASS (1434 кадра, 26 снимков, WAV 4,43 с),
  benchmark 30.00 FPS (avg 1,216 мс), Android APK 1 961 590 Б (sha256
  `069a8821…`, самотест PASS), прошивка на VM 867 056 Б (sha256 `339df8ac…`,
  flash data 586 740 Б, DIRAM 74 822 Б).

**Не сделано (по плану):** мини-игры/боссы (7), полировка (8), Wi-Fi (9);
вычитка контента владельцем; прошивка не заливалась (коробки нет), замер тока
и калибровка батареи — после получения платы.

## Что сделано

- Этап 0 (T-0020): скелет, схемы, списки, 10 вопросов/ответов, `SPEC.md`
  синхронизирован (48 628 байт, sha256 `5dd653cd…`), 3 скина (Плакальщики);
  правило конца этапа и `STAGE_PROMPTS.md` внесены.
- Этап 1 (T-0021): модули `core/` по SPEC.md §3 и §4, 11 тестов, CLI-плеер.
- Этап 2 (T-0022): `tools/content/wahschema.py`, `validate.py`, `test_validator.py`,
  `pack.py`, 11 JSON-файлов контента; `core/content.h` (сгенерирован) и
  `core/content_data.c`; `tools/tests/test_content.c`; `tools/sim/simulate.py`;
  README контента/симулятора/ядра; `DECISIONS.md` (9 строк этапа 2).
- Этап 3 (T-0024): `tools/emu/emu.h`, `emu_core.c`, `emu_render.c`, `emu_main.c`,
  `font6x8.h/.c`, `make_font.py`, `build_emu.sh`, `README.md`, скриншоты
  `tools/emu/screenshots/` (14 ключевых PNG + контактный лист); `STATE.md`,
  `DECISIONS.md` (строки этапа 3); `projects/wahagotchi.md`.
- Этап 3А (T-0025): `android/` (Gradle 8.9 + AGP 8.7.3, `MainActivity.java`
  immersive, `org/libsdl/app/*` из SDL2 2.32.10, `jni/CMakeLists.txt` —
  `add_library(main SHARED ...)` + SDL2/SDL2main, `fetch_sdl2.sh`, `README.md`,
  `screenshots/` 22 PNG + `stage3a_screens.png`); Android-код в
  `tools/emu/emu_main.c` под `__ANDROID__` (кнопки touch, ассеты APK, сейв,
  флаг-файлы, FPS-лог); `build_emu.sh` на ПК по-прежнему собирает без
  изменений, самотест Windows PASS 1434 кадра; `STATE.md`, `DECISIONS.md`
  (строки этапа 3А); `projects/wahagotchi.md`.

## Принятые решения

Полный журнал — `DECISIONS.md`. Коротко по этапу 2: контент — seed (57 реплик,
структура всех типов валидна), ≥300 реплик — этап 5; распад шкал 6 / 1-за-90-мин
/ 2 / 2 ед./ч; кормление +25 Сытости и +12 Энергии; Искусство +12 Снаряжения;
Красная чаша раз в сутки (кулдаун 1440 мин); пороги карьеры 300/900/1800 XP;
XP 6×factor×опасность, реквизиция 5×; травма (4+factor)×…; тяжёлая травма +25
Ярости; сейв v2 1824 байта. Коридоры (30 суток, 1000 жизней): смертей 30–60%
(51,5%), Рота Смерти 8–30% (13,9%), Сангвинарная гвардия 20–45% (36,1%),
медиана 8–20 суток (14,8), пропущенных блипов 8–25% (12,2%), травм от засад
0,20–0,60 на зачистку (0,33). Этап 3: SDL2 2.32.10 MinGW x86_64, окно 720×720
(240×240 ×3), свой RGB565-кадр и шрифт 6×8; ввод Up/Left=VOL−, Down/Right=VOL+,
Space/Enter=BOOT (короткое на отпускании, долгое ≥700 мс, автоповтор 400/120);
тик по умолчанию 1 игр. мин/с (настройка 1/60, 1, 10 мин/с), радар в реальном
времени, приглушение 20 % через 30 с; самотест ускоряет виртуальные часы
(радар ×60, голод ×600); сейв ядра v2 1824 байта в `wahagotchi_emu.sav`.

## Открытые вопросы

- Вопросы владельца §11 закрыты 2026-12-16, открытых нет.
- Контент v1: 57 реплик из ≥300 — добивка и вычитка владельцем на этапе 5
  (валидатор даёт `W_COUNTER`).
- Секторные модификаторы (радиация/психоз/варп/ржавчина/подкрепления), пассивные
  бонусы реликвий, карточки событий и срочные операции в ядре этапа 2 не
  подключены (нет планировщика/обработчиков) и в коридоры не входят.

## Следующий шаг (один)

Этап 7: мини-игры «Стрельба» (перегрев/заклинивание) и «Блок», 2 босса
(Магус, Патриарх) на 5–10 ходов, срочные операции; 0 зависаний; перегрев и
заклинивание проверены тестом. Идём без стоп-точки по указанию владельца.

## Окружение

- Рабочая копия: `%USERPROFILE%\projects\wahagotchi\`.
- Копия для парка/стратега: `projects/wahagotchi/` в клоне hermes-fleet.
- Компилятор на ноутбуке (winget, user-scope):
  `%LOCALAPPDATA%\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\llvm-mingw-20261202-ucrt-x86_64\bin\cc.exe`
  (clang 23.1.7). Запуск:
  `CC="<этот путь>" bash tools/build_core.sh`,
  `CC="<этот путь>" bash tools/tests/run_tests.sh`,
  `CC="<этот путь>" bash tools/build_cli.sh`.
- Python 3.14.9 (stdlib); `jsonschema` не установлен — используется свой
  мини-движок `tools/content/wahschema.py`.
- SDL2 2.32.10 MinGW x86_64 (`SDL2-devel-2.32.10-mingw.zip`, libsdl-org/SDL)
  распакован в `build/sdl2/SDL2-2.32.10/x86_64-w64-mingw32/`; сборка
  эмулятора `CC="<cc>" bash tools/emu/build_emu.sh` → `build/wahagotchi_emu.exe`
  + `build/SDL2.dll`; самотест `./build/wahagotchi_emu.exe --selftest --shots
  build/emu_shots`; бенчмарк `--benchmark 3`; окно 720×720 (240×240 ×3).
- Android-тулчейн (этап 3А, на ноутбуке, вне репозитория): JDK Temurin
  17.0.21.1+2 (`C:/Users/dobde/Android/jdk`), Android SDK
  (`C:/Users/dobde/Android/sdk`: cmdline-tools, platform-tools 37.0.3,
  platforms;android-34, build-tools;34.0.0, ndk;27.2.12479018, cmake;3.22.1,
  emulator + system-images;android-34;aosp_atd;x86_64), Gradle 8.9
  (`C:/Users/dobde/Android/gradle`). Исходник SDL2 2.32.10 —
  `build/sdl2-src/SDL2-2.32.10` (`bash android/fetch_sdl2.sh`). Сборка:
  `cd android && ./gradlew assembleDebug`; APK —
  `android/app/build/outputs/apk/debug/app-debug.apk`.
- AVD `wahagotchi` (x86_64, Android 14) в `~/.android/avd`; запуск
  `emulator -avd wahagotchi -no-window -no-audio -no-boot-anim -gpu
  swiftshader_indirect`; adb-установка и `adb shell input tap`.
