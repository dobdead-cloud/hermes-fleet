#ifndef WAH_ASSETS_V3_DATA_H
#define WAH_ASSETS_V3_DATA_H

#include <stdint.h>

/* Сгенерировано assets/v3/tools/pack_assets_v3.py (T-0050). Руками не править.
 * В сборку v3 не подключён: решает T-0048 (эмулятор v3). */
#define WAH_V3_SPRITES_COUNT 42
#define WAH_V3_SPRITE_RANKS 7
#define WAH_V3_SPRITE_STATES 6
#define WAH_V3_ICONS_COUNT 24
#define WAH_V3_EMBLEMS_COUNT 2

typedef struct {
    uint8_t w;
    uint8_t h;
    uint8_t transparent;      /* индекс прозрачного цвета, 0xFF — нет */
    const uint16_t *palette;  /* 16 цветов RGB565 */
    const uint8_t *pixels;    /* 4bpp, построчно, старший ниббл — левый пиксель */
} WahV3Image;

extern const WahV3Image wah_v3_sprites[42];
extern const char *const wah_v3_sprites_names[42];
extern const WahV3Image wah_v3_icons[24];
extern const char *const wah_v3_icons_names[24];
extern const WahV3Image wah_v3_emblems[2];
extern const char *const wah_v3_emblems_names[2];

/* Порядок спрайтов: rank * WAH_V3_SPRITE_STATES + state.
 * Ранги: scout, devastator, stormtrooper, tactical, sergeant, terminator, sanguinary.
 * Состояния: calm, repair, pray, thirst, rage, wounded. */

#endif /* WAH_ASSETS_V3_DATA_H */
