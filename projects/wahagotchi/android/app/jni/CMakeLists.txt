cmake_minimum_required(VERSION 3.22)
project(wahagotchi_android C)

# Корень проекта «Вахагочи»: android/app/jni -> android/app -> android -> корень.
get_filename_component(WAH_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

# Исходник SDL2 2.32.10 (в репозиторий не входит): build/sdl2-src/SDL2-2.32.10,
# скачивается android/fetch_sdl2.sh; можно переопределить -DWAH_SDL2_SRC=<путь>.
if(NOT DEFINED WAH_SDL2_SRC OR WAH_SDL2_SRC STREQUAL "")
    set(WAH_SDL2_SRC "${WAH_ROOT}/build/sdl2-src/SDL2-2.32.10")
endif()
if(NOT EXISTS "${WAH_SDL2_SRC}/CMakeLists.txt")
    message(FATAL_ERROR "Не найден исходник SDL2: ${WAH_SDL2_SRC}. Запустите android/fetch_sdl2.sh или передайте -DWAH_SDL2_SRC=<каталог SDL2>.")
endif()

# Отладочная сборка Gradle всё равно должна быть оптимизирована (30 FPS).
add_compile_options(-O2)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory("${WAH_SDL2_SRC}" "${CMAKE_BINARY_DIR}/SDL")

set(WAH_CORE_SOURCES
    ${WAH_ROOT}/core/combat.c
    ${WAH_ROOT}/core/content_data.c
    ${WAH_ROOT}/core/core.c
    ${WAH_ROOT}/core/curse.c
    ${WAH_ROOT}/core/events.c
    ${WAH_ROOT}/core/fsm.c
    ${WAH_ROOT}/core/game.c
    ${WAH_ROOT}/core/model.c
    ${WAH_ROOT}/core/progression.c
    ${WAH_ROOT}/core/radar.c
    ${WAH_ROOT}/core/rng.c
    ${WAH_ROOT}/core/save.c
    ${WAH_ROOT}/core/tick.c
)

# Тот же эмулятор этапа 3 (tools/emu) + портируемое ядро core/ (C99).
add_library(main SHARED
    ${WAH_ROOT}/tools/emu/emu_main.c
    ${WAH_ROOT}/tools/emu/emu_core.c
    ${WAH_ROOT}/tools/emu/emu_render.c
    ${WAH_ROOT}/tools/emu/font6x8.c
    ${WAH_ROOT}/tools/emu/sound.c
    ${WAH_ROOT}/tools/emu/assets_data.c
    ${WAH_CORE_SOURCES}
)

target_include_directories(main PRIVATE
    ${WAH_ROOT}/core
    ${WAH_ROOT}/tools/emu
)

target_compile_features(main PRIVATE c_std_99)
target_compile_options(main PRIVATE -Wall -Wextra)

target_link_libraries(main SDL2 SDL2main log m)
