# android/ — тестовый APK «Вахагочи» (этап 3А)

Android-обёртка SDL2-эмулятора этапа 3 (`tools/emu`) поверх того же
портируемого ядра `core/` (C99): `./gradlew assembleDebug` собирает
`app/build/outputs/apk/debug/app-debug.apk` под **arm64-v8a** (телефон) и
**x86_64** (эмулятор Android на ноутбуке).

Шаблон — `SDL2/android-project` (SDL2 2.32.10): `SDLActivity`,
`org/libsdl/app/*.java`, `MainActivity` (`org.wahagotchi.emu`) — портрет,
fullscreen, immersive (скрыты статус-бар и навигация), экран не гаснет.

## Тулчейн (проверено на ноутбуке)

| Компонент | Версия |
|---|---|
| JDK | Temurin 17.0.21.1+2 (`JAVA_HOME`) |
| Gradle | 8.9 (wrapper), Android Gradle Plugin 8.7.3 |
| Android SDK | cmdline-tools latest, platform-tools 37.0.3 |
| Platform | `platforms;android-34` (compileSdk 34, targetSdk 34, minSdk 21) |
| Build-tools | `build-tools;34.0.0` |
| NDK | `ndk;27.2.12479018` (r27c) |
| CMake | SDK `cmake;3.22.1` |
| SDL2 | исходник 2.32.10 в `build/sdl2-src/SDL2-2.32.10` (не коммитится) |

Gradle берёт SDK из `android/local.properties` (`sdk.dir=...`) или
`ANDROID_HOME`; `JAVA_HOME` — JDK 17. `local.properties` в репозиторий не
входит (см. `android/.gitignore`). Ключей подписи в репозитории нет:
debug-APK подписывается автоматическим debug-ключом Gradle
(`~/.android/debug.keystore`).

## Сборка

```bash
# 1. Исходник SDL2 2.32.10 (один раз; в build/, не коммитится)
bash android/fetch_sdl2.sh

# 2. APK (JDK 17 в JAVA_HOME, Android SDK в local.properties/ANDROID_HOME)
cd android
./gradlew assembleDebug
# → app/build/outputs/apk/debug/app-debug.apk
```

Другой путь к SDL2: `./gradlew assembleDebug -Psdl2Src=C:/path/to/SDL2-2.32.10`.

Состав нативной библиотеки `libmain.so` (`add_library(main SHARED ...)`):
`tools/emu/emu_main.c`, `emu_core.c`, `emu_render.c`, `font6x8.c` и все
`core/*.c`; линковка `SDL2` (shared) и `SDL2main` (static), `log`, `m`.
SDL2 собирается из исходника тем же CMake (`add_subdirectory`).

## Что добавлено для Android (в `tools/emu/emu_main.c` под `__ANDROID__`)

- **Окно**: `SDL_WINDOW_FULLSCREEN`, портрет (манифест), immersive;
  `SDL_RenderSetLogicalSize(240, 240)` — кадр 240×240 масштабируется на
  ширину экрана с сохранением пропорций (nearest).
- **Экранные кнопки** по touch: `SDL_FINGERDOWN`/`SDL_FINGERUP`; три зоны
  в нижней полосе под игровым квадратом — `VOL-` (слева), `BOOT` (центр),
  `VOL+` (справа). Нажатие/удержание/отпускание уходят в ту же машину
  кнопок `emu_button_down/up` (короткое ≤350 мс, долгое ≥700 мс, автоповтор
  400/120 мс), что и клавиатура на ПК. Кнопки рисуются поверх окна
  (SDL_RenderSetLogicalSize 0×0 на время отрисовки кнопок, затем обратно).
  Подсветка нажатой кнопки. Несколько пальцев — до 10.
- **Сейв**: `SDL_AndroidGetInternalStoragePath()/wahagotchi_emu.sav` (тот же
  блоб ядра v2, 1824 байта, CRC32).
- **Ассеты из APK**: `app/src/main/assets/wahagotchi/` (копия `assets/`),
  читаются из APK через `SDL_RWFromFile` (AAssetManager) на старте;
  результат в logcat (`Wahagotchi: asset ... bytes`) и проверка в самотесте.
- **Служебные файлы во внутреннем каталоге** (через `adb run-as` или
  `adb shell run-as org.wahagotchi.emu ...`; APK debuggable):
  - `files/selftest.flag` — при следующем старте прогнать полный самотест
    этапа 3 (SDL-события клавиш, 1434 кадра, 26 снимков BMP в `files/shots/`),
    результат — в logcat (`selftest: PASS/FAIL ...`), затем приложение выходит;
  - `files/benchmark.flag` — замер 30 FPS радара (3 с), результат в logcat.
- **FPS**: каждые 5 с в logcat пишется `fps: ...` (цель 30.00).

## Установка и запуск на телефоне

```bash
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n org.wahagotchi.emu/.MainActivity
adb logcat -s Wahagotchi   # asset, renderer, fps
```

На телефоне: портрет, fullscreen. Игровой квадрат 240×240 сверху,
внизу три кнопки: `VOL-` | `BOOT` | `VOL+`. Долгое `BOOT` — назад/сон,
в радаре — «Отступить?»; короткое `BOOT` в радаре — «Дозор!».

## Эмулятор Android (x86_64)

```bash
# AVD из system-images;android-34;aosp_atd;x86_64
emulator -avd wahagotchi -no-window -no-audio -gpu swiftshader_indirect
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n org.wahagotchi.emu/.MainActivity
adb exec-out screencap -p > screen.png
adb shell input tap X Y      # касание кнопки
adb logcat -s Wahagotchi
```

## Проверка полного цикла на устройстве/эмуляторе

Самотест через флаг-файл (см. выше) проходит тот же сценарий, что и на ПК:
неофит → зачистка 15 мин с 3 блипами (2 дозора + пропуск → засада) → итоги →
голод до Ярости 100 → сцена/меню Роты Смерти → 3 вылазки → гибель →
мемориал → наследник-Плакальщик.

```bash
adb shell run-as org.wahagotchi.emu sh -c 'touch files/selftest.flag'
adb shell am force-stop org.wahagotchi.emu
adb shell am start -n org.wahagotchi.emu/.MainActivity
adb logcat -s Wahagotchi
adb exec-out run-as org.wahagotchi.emu tar c files/shots > shots.tar   # снимки
```

## Файлы

- `build.gradle`, `settings.gradle`, `gradle.properties`, `gradlew*`,
  `gradle/wrapper/` — Gradle 8.9 + AGP 8.7.3;
- `app/build.gradle` — compileSdk 34, minSdk 21, NDK 27.2.12479018,
  ABI arm64-v8a + x86_64, CMake 3.22.1;
- `app/src/main/AndroidManifest.xml` — портрет, тема fullscreen;
- `app/src/main/java/org/wahagotchi/emu/MainActivity.java` — immersive;
- `app/src/main/java/org/libsdl/app/*.java` — SDL2 2.32.10 template;
- `app/src/main/jni/CMakeLists.txt` — `main` (SHARED) + SDL2/SDL2main;
- `app/src/main/assets/wahagotchi/README.md` — ассеты из APK (копия
  `assets/README.md`; при наполнении `assets/` этапа 6 копировать туда же);
- `app/src/main/res/` — иконка (из шаблона SDL), строки «Вахагочи», тема;
- `fetch_sdl2.sh` — скачать исходник SDL2 2.32.10 в `build/sdl2-src/`.
