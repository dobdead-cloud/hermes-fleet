#ifndef WAH_ASSETS_DATA_H
#define WAH_ASSETS_DATA_H

#include <stdint.h>

/* Сгенерировано tools/art/pack_assets.py из assets/ (этап 6). Руками не править. */
#define WAH_SPRITES_COUNT 56
#define WAH_SPRITE_VARIANTS 14
#define WAH_ICONS_COUNT 16
#define WAH_BG_COUNT 6

typedef struct {
    uint8_t w;
    uint8_t h;
    uint8_t transparent;      /* индекс прозрачного цвета, 0xFF — нет */
    const uint16_t *palette;  /* 16 цветов RGB565 */
    const uint8_t *pixels;    /* 4bpp, построчно, старший ниббл — левый пиксель */
} WahAssetImage;

extern const WahAssetImage wah_assets_sprites[WAH_SPRITES_COUNT];
extern const char *const wah_asset_sprite_names[WAH_SPRITES_COUNT];
extern const WahAssetImage wah_assets_icons[WAH_ICONS_COUNT];
extern const WahAssetImage wah_assets_backgrounds[WAH_BG_COUNT];

#endif /* WAH_ASSETS_DATA_H */
