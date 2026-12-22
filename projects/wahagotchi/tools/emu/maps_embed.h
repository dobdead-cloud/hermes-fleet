/* Автогенерация: python3 tools/maps/gen_map_embed.py (T-0082). Руками не править. */
#ifndef WAH_MAPS_EMBED_H
#define WAH_MAPS_EMBED_H

#include "mapwalk.h"

int emu_map_count(void);
const wah_map_def *emu_map_get(int idx);
const wah_map_def *emu_map_find(const char *id);

#endif /* WAH_MAPS_EMBED_H */
