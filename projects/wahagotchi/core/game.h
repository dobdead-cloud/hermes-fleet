#ifndef WAH_GAME_H
#define WAH_GAME_H

#include <stdint.h>

#include "model.h"
#include "rng.h"
#include "radar.h"
#include "fsm.h"
#include "events.h"

#define WAH_MAX_RELICS_PER_SAVE 40
#define WAH_CHALICE_COOLDOWN_MIN 1440u /* Красная чаша — ритуал раз в сутки */

typedef struct {
    uint32_t tick;
    uint8_t kind;
    int16_t a;
    int16_t b;
} wah_chronicle_entry;

typedef struct {
    char name[WAH_NAME_MAX];
    uint32_t missions;
    uint8_t skin;
    uint8_t cause;
} wah_memorial_entry;

typedef struct wah_game {
    wah_fighter fighter;
    wah_rng rng;

    uint64_t tick;
    uint32_t day;
    uint8_t state;

    uint8_t order_pending;
    uint8_t order_offer[3];
    uint8_t day_order_id;
    uint32_t order_day;

    uint8_t selected_sector;
    uint8_t selected_equipment;
    uint8_t selected_duration_idx;
    uint8_t menu_cursor;
    uint8_t sub_cursor;

    uint8_t modal_queue[WAH_MODAL_QUEUE_MAX];
    uint8_t modal_count;

    uint8_t urgent_active;
    uint8_t urgent_kind;
    uint8_t urgent_result;
    uint32_t urgent_deadline_tick;

    uint8_t pending_death;
    uint8_t death_cause;
    uint32_t flags;

    wah_mission mission;

    uint16_t chronicle_head;
    uint16_t chronicle_count;
    wah_chronicle_entry chronicle[WAH_CHRONICLE_MAX];

    uint8_t memorial_count;
    wah_memorial_entry memorial[WAH_MEMORIAL_MAX];
} wah_game;

enum {
    WAH_CHRON_MISSION = 1,
    WAH_CHRON_DOZOR = 2,
    WAH_CHRON_INJURY = 3,
    WAH_CHRON_PROMOTION = 4,
    WAH_CHRON_DEATH_COMPANY = 5,
    WAH_CHRON_DEATH = 6,
    WAH_CHRON_ORDER = 7,
    WAH_CHRON_URGENT = 8,
    WAH_CHRON_RUBICON = 9,
    WAH_CHRON_FEED = 10,
    WAH_CHRON_ART = 11,
    WAH_CHRON_TRAIN = 12,
    WAH_CHRON_CUP = 13,
    WAH_CHRON_HEAL = 14,
    WAH_CHRON_SUCCESSION = 15
};

void game_chronicle_add(wah_game *g, uint8_t kind, int16_t a, int16_t b);
void game_init(wah_game *g, uint64_t seed, uint8_t skin);
int game_action_feed(wah_game *g);
int game_action_heal(wah_game *g);
int game_action_art(wah_game *g);
int game_action_chalice(wah_game *g);
int game_action_train(wah_game *g, uint8_t stat);
int game_is_death_company(const wah_game *g);
uint8_t game_duration_minutes(uint8_t duration_idx);
uint8_t game_duration_index(uint8_t minutes);

#endif /* WAH_GAME_H */
