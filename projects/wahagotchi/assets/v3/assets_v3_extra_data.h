#ifndef WAH_ASSETS_V3_EXTRA_DATA_H
#define WAH_ASSETS_V3_EXTRA_DATA_H

#include <stdint.h>

#include "assets_v3_data.h"

/* Сгенерировано assets/v3/tools/pack_extra_assets.py (T-0057). Руками не править.
 * Атмосферный декор (visual/extra_assets), отдельно от 42 спрайтов T-0055. */
#define WAH_V3_EXTRA_COUNT 9

enum {
    WAH_V3_EXTRA_EMBLEM_BA = 0,
    WAH_V3_EXTRA_BANNER_LEFT = 1,
    WAH_V3_EXTRA_BANNER_RIGHT = 2,
    WAH_V3_EXTRA_SERVO_ARM = 3,
    WAH_V3_EXTRA_SERVO_ARM_MIRROR = 4,
    WAH_V3_EXTRA_SERVITOR_HUMAN = 5,
    WAH_V3_EXTRA_SERVITOR_FLY_A = 6,
    WAH_V3_EXTRA_SERVITOR_FLY_B = 7,
    WAH_V3_EXTRA_SERVITOR_FLY_C = 8
};

extern const WahV3Image wah_v3_extra[9];
extern const char *const wah_v3_extra_names[9];

#endif /* WAH_ASSETS_V3_EXTRA_DATA_H */
