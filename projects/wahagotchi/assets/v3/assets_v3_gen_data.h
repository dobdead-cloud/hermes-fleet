#ifndef WAH_ASSETS_V3_GEN_DATA_H
#define WAH_ASSETS_V3_GEN_DATA_H

#include <stdint.h>
#include "assets_v3_data.h"

/* T-0066/T-0070: сгенерированный графический пак (Polza.ai): 72 спрайта (9 рангов x 8 состояний),
 * 72 кадра анимации f2, 12 фонов 240x240. Упаковано visual/v3/gen/tools/pack_gen_assets.py.
 * Руками не править.
 *
 * WahV3GenImage (T-0070, цвета не режем):
 *   bpp == 8  — palette-indexed: pixels = w*h байт индексов, palette = palette_len
 *               цветов RGB565, transparent — индекс прозрачного цвета (0);
 *               палитра собрана из фактических цветов PNG, без квантования.
 *   bpp == 16 — raw RGB565 little-endian: pixels = w*h*2 байт, palette = NULL,
 *               palette_len = 0, transparent = 0xFF. */
#define WAH_V3_GEN_SPRITES_COUNT 72
#define WAH_V3_GEN_SPRITE_RANKS 9
#define WAH_V3_GEN_SPRITE_STATES 8
#define WAH_V3_GEN_ANIM_COUNT 72
#define WAH_V3_GEN_BG_COUNT 12

typedef struct {
    uint16_t w;
    uint16_t h;
    uint8_t bpp;             /* 8 — палитровый, 16 — raw RGB565 little-endian */
    uint8_t transparent;     /* индекс прозрачного цвета (8bpp), 0xFF — нет */
    uint16_t palette_len;    /* число цветов палитры (8bpp), 0 — палитры нет */
    const uint16_t *palette;
    const uint8_t *pixels;
} WahV3GenImage;

enum {
    WAH_V3_GEN_BG_BRIDGE = 0,
    WAH_V3_GEN_BG_DROP_BAY = 1,
    WAH_V3_GEN_BG_FORGE = 2,
    WAH_V3_GEN_BG_CHAPEL = 3,
    WAH_V3_GEN_BG_COGITATOR = 4,
    WAH_V3_GEN_BG_SPACE_HULK = 5,
    WAH_V3_GEN_BG_TITLE = 6,
    WAH_V3_GEN_BG_RADAR = 7,
    WAH_V3_GEN_BG_RESULTS = 8,
    WAH_V3_GEN_BG_MEMORIAL = 9,
    WAH_V3_GEN_BG_APOTHECARY = 10,
    WAH_V3_GEN_BG_CHALICE = 11
};

extern const WahV3GenImage wah_v3_gen_sprites[72];
extern const char *const wah_v3_gen_sprites_names[72];
extern const WahV3GenImage wah_v3_gen_anim[72];
extern const char *const wah_v3_gen_anim_names[72];
extern const WahV3GenImage wah_v3_gen_bg[12];
extern const char *const wah_v3_gen_bg_names[12];

#endif /* WAH_ASSETS_V3_GEN_DATA_H */
