#ifndef WAH_ASSETS_V3_GEN_DATA_H
#define WAH_ASSETS_V3_GEN_DATA_H

#include <stdint.h>
#include "assets_v3_data.h"

/* T-0066: сгенерированный графический пак (Polza.ai): 54 спрайта (9 рангов x 6 состояний),
 * 54 кадра анимации f2, 6 фонов 240x240. Упаковано tools_gen_pack.py. Руками не править. */
#define WAH_V3_GEN_SPRITES_COUNT 54
#define WAH_V3_GEN_SPRITE_RANKS 9
#define WAH_V3_GEN_SPRITE_STATES 6
#define WAH_V3_GEN_ANIM_COUNT 54
#define WAH_V3_GEN_BG_COUNT 6

enum {
    WAH_V3_GEN_BG_BRIDGE = 0,
    WAH_V3_GEN_BG_DROP_BAY = 1,
    WAH_V3_GEN_BG_FORGE = 2,
    WAH_V3_GEN_BG_CHAPEL = 3,
    WAH_V3_GEN_BG_COGITATOR = 4,
    WAH_V3_GEN_BG_SPACE_HULK = 5
};

extern const WahV3Image wah_v3_gen_sprites[54];
extern const char *const wah_v3_gen_sprites_names[54];
extern const WahV3Image wah_v3_gen_anim[54];
extern const char *const wah_v3_gen_anim_names[54];
extern const WahV3Image wah_v3_gen_bg[6];
extern const char *const wah_v3_gen_bg_names[6];

#endif /* WAH_ASSETS_V3_GEN_DATA_H */
