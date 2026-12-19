#ifndef WAH_ASSETS_V3_GEN_DATA_H
#define WAH_ASSETS_V3_GEN_DATA_H

#include <stdint.h>
#include "assets_v3_data.h"

/* T-0066: сгенерированный графический пак (Polza.ai): 72 спрайта (9 рангов x 8 состояний),
 * 72 кадра анимации f2, 12 фонов 240x240. Упаковано tools_gen_pack.py. Руками не править. */
#define WAH_V3_GEN_SPRITES_COUNT 72
#define WAH_V3_GEN_SPRITE_RANKS 9
#define WAH_V3_GEN_SPRITE_STATES 8
#define WAH_V3_GEN_ANIM_COUNT 72
#define WAH_V3_GEN_BG_COUNT 12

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

extern const WahV3Image wah_v3_gen_sprites[72];
extern const char *const wah_v3_gen_sprites_names[72];
extern const WahV3Image wah_v3_gen_anim[72];
extern const char *const wah_v3_gen_anim_names[72];
extern const WahV3Image wah_v3_gen_bg[12];
extern const char *const wah_v3_gen_bg_names[12];

#endif /* WAH_ASSETS_V3_GEN_DATA_H */
