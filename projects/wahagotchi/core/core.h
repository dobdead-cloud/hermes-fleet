/*
 * wahagotchi — переносимое ядро (C99, без ESP-IDF).
 * Этап 0: скелет и минимальные константы. Логика модулей — этап 1.
 */
#ifndef WAH_CORE_H
#define WAH_CORE_H

#include <stddef.h>
#include <stdint.h>

#define WAH_CORE_VERSION "0.0.0-stage0"
#define WAH_SCREEN_WIDTH 240
#define WAH_SCREEN_HEIGHT 240
#define WAH_SAVE_BLOB_MAX 2048

const char *wah_core_version(void);

#endif /* WAH_CORE_H */
