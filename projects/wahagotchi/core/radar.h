#ifndef WAH_RADAR_H
#define WAH_RADAR_H

#include <stdint.h>

#define WAH_BLIP_WINDOW_MS 5000u
#define WAH_BLIP_WINDOW_FAST_MS 4000u

typedef enum {
    WAH_MISSION_NONE = 0,
    WAH_MISSION_ACTIVE = 1,
    WAH_MISSION_DONE = 2,
    WAH_MISSION_RETREAT = 3
} wah_mission_status;

typedef enum {
    WAH_BLIP_CONTACT = 0,
    WAH_BLIP_STALKER = 1,
    WAH_BLIP_CEILING = 2,
    WAH_BLIP_SWARM = 3,
    WAH_BLIP_RITUAL = 4,
    WAH_BLIP_WARP = 5,
    WAH_BLIP_KIND_COUNT = 6
} wah_blip_kind;

typedef struct {
    uint8_t status;
    uint8_t sector;
    uint8_t equipment;
    uint8_t duration_min;
    uint8_t started_dc;
    uint8_t result_applied;
    uint8_t blip_rate_pct;
    uint8_t fuel_shots;
    uint64_t seed;
    uint32_t elapsed_ms;
    uint32_t duration_ms;
    uint32_t next_blip_index;
    uint32_t next_blip_at_ms;
    uint8_t blip_active;
    uint8_t blip_kind;
    uint32_t blip_born_ms;
    uint32_t blip_window_ms;
    uint16_t blips_spawned;
    uint16_t blips_dodged;
    uint16_t blips_missed;
    uint16_t empty_dozors;
    uint16_t ambushes;
    uint8_t ambush_pending;
    uint32_t xp_gained;
    int32_t req_gained;
    uint16_t finds_gained;
} wah_mission;

struct wah_game;

uint32_t radar_interval_ms(uint64_t seed, uint32_t blip_index, uint8_t rate_pct);
uint32_t radar_window_ms(uint8_t sector, uint8_t equipment);
uint8_t radar_sector_blip_kind(uint8_t sector, uint32_t blip_index, uint64_t seed);
const char *radar_blip_kind_name(uint8_t kind);
void radar_start(struct wah_game *g, uint8_t sector, uint8_t equipment, uint8_t duration_min);
void radar_spawn_blip(struct wah_game *g);
int radar_press_dozor(struct wah_game *g);
void radar_resolve_ambush(struct wah_game *g);
void radar_advance(struct wah_game *g, uint32_t ms);
void radar_retreat(struct wah_game *g);

#endif /* WAH_RADAR_H */
