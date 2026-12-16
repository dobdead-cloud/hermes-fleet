# Корневой CMakeLists проекта «Вахагочи» для ESP-IDF (этап 4).
# На хосте не используется: ПК-эмулятор собирается tools/emu/build_emu.sh,
# Android — android/gradlew.
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(wahagotchi)
