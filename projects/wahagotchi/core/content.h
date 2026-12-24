/*
 * Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править.
 * Источник: 8 JSON-файлов контента v3 в tools/content/; проверено validate.py.
 */
#ifndef WAH_CONTENT_H
#define WAH_CONTENT_H

#include <stddef.h>
#include <stdint.h>

#define WAH_CONTENT_SCHEMA_VERSION 3u
#define WAH_CONTENT_SOURCE_HASH 0x10F59273u
#define WCH_NAME_PREFIX "Брат "
#define WCH_NAMES_COUNT 24u
#define WCH_RANKS_COUNT 7u
#define WCH_PLACES_COUNT 6u
#define WCH_ENEMIES_COUNT 5u
#define WCH_RELICS_COUNT 40u
#define WCH_ACHIEVEMENTS_COUNT 12u
#define WCH_DAY_ORDERS_COUNT 10u
#define WCH_LINES_COUNT 334u
#define WCH_LINE_TEXT_MAX 5u

#define WCH_RELIC_FEATHER_IDX 32u /* «Перо из крыла Примарха» */

typedef enum {
    WCH_ENEMY_SINGLE = 0, WCH_ENEMY_SWARM = 1, WCH_ENEMY_JUMPER = 2,
    WCH_ENEMY_SHOOTER = 3, WCH_ENEMY_PATRIARCH = 4
} wah_content_enemy_kind;
typedef enum { WCH_RING_OUTER = 0, WCH_RING_MIDDLE = 1, WCH_RING_INNER = 2 } wah_content_ring;
typedef enum {
    WCH_LCAT_CALM = 0, WCH_LCAT_THIRST = 1, WCH_LCAT_RAGE = 2, WCH_LCAT_DEATH_COMPANY = 3,
    WCH_LCAT_DREADNOUGHT = 4, WCH_LCAT_PLACE = 5, WCH_LCAT_PATRIARCH = 6, WCH_LCAT_ADVICE = 7,
    WCH_LCAT_CHRONICLE = 8, WCH_LCAT_RANK_SCOUT = 9, WCH_LCAT_RANK_DEVASTATOR = 10, WCH_LCAT_RANK_STORMTROOPER = 11,
    WCH_LCAT_RANK_TACTICAL = 12, WCH_LCAT_RANK_SERGEANT = 13, WCH_LCAT_RANK_TERMINATOR = 14, WCH_LCAT_RANK_SANGUINARY_GUARD = 15
} wah_content_line_cat;
typedef enum {
    WCH_ACH_KILL_COUNT = 0,
    WCH_ACH_RADAR_NO_DAMAGE_SEC = 1,
    WCH_ACH_SORTIE_NO_JAM = 2,
    WCH_ACH_CRIT_STREAK = 3,
    WCH_ACH_PATRIARCH_KILLED = 4,
    WCH_ACH_RELIC_COUNT = 5,
    WCH_ACH_RANK_REACHED = 6,
    WCH_ACH_DREADNOUGHT = 7,
    WCH_ACH_DEATH_COMPANY_RUNS = 8,
    WCH_ACH_RITUAL_ART_COUNT = 9,
    WCH_ACH_DAY_ORDERS_DONE = 10
} wah_content_ach_trigger;
typedef enum {
    WCH_RP_XP_BONUS_PCT = 0,
    WCH_RP_CRIT_WINDOW_BONUS_PCT = 1,
    WCH_RP_DAMAGE_BONUS_PCT = 2,
    WCH_RP_COMBAT_RAGE_GROWTH_PCT = 3,
    WCH_RP_ARMOR_MAX_BONUS = 4,
    WCH_RP_PATROL_LOOT_BONUS_PCT = 5,
    WCH_RP_PASSIVE_THIRST_PCT = 6,
    WCH_RP_DAY_ORDER_REWARD_PCT = 7,
    WCH_RP_COOLING_BONUS_PCT = 8,
    WCH_RP_HP_MAX_BONUS = 9,
    WCH_RP_PATROL_DURATION_PCT = 10,
    WCH_RP_POST_BATTLE_THIRST_PCT = 11,
    WCH_RP_DREAD_SAVE_BONUS_PCT = 12,
    WCH_RP_ARMOR_DAMAGE_TAKEN_PCT = 13,
    WCH_RP_FALL_RESIST_BONUS_PCT = 14,
    WCH_RP_AUSPEX_COOLDOWN_PCT = 15,
    WCH_RP_TIER4_LOOT_BONUS_PCT = 16,
    WCH_RP_PASSIVE_RAGE_PCT = 17,
    WCH_RP_HP_MAX_PCT = 18,
    WCH_RP_ARMOR_MAX_PCT = 19,
    WCH_RP_GUARD_KEY = 20,
    WCH_RP_CENTER_AUTOKILL_SINGLE = 21,
    WCH_RP_MISS_NO_RAGE = 22,
    WCH_RP_DREAD_SAVE_GUARANTEE = 23,
    WCH_RP_BEAM_SPEED_PCT = 24,
    WCH_RP_BLIP_FADE_PCT = 25,
    WCH_RP_HEAT_GAIN_PCT = 26,
    WCH_RP_TIMER_HEAL_PCT = 27,
    WCH_RP_TIMER_REPAIR_PCT = 28,
    WCH_RP_TIMER_PRAYER_PCT = 29,
    WCH_RP_INSTANT_FINISH_PCT = 30,
    WCH_RP_EVAC_CHANCE_PCT = 31,
    WCH_RP_PARRY_WINDOW_PCT = 32,
    WCH_RP_MELEE_BLOCK_PCT = 33,
    WCH_RP_PATROL_DAMAGE_REDUCE_PCT = 34,
    WCH_RP_PRAYER_RAGE_EXTRA = 35,
    WCH_RP_RELIC_FIND_MISSION_PCT = 36,
    WCH_RP_DIM_NO_MISS = 37,
    WCH_RP_COMBAT_RAGE_ALL_PCT = 38,
    WCH_RP_JAM_CLEAR_SINGLE = 39
} wah_content_relic_param_key;

typedef struct {
    uint16_t flag;
    uint8_t min_rage, max_rage, min_thirst, max_thirst;
    int8_t rank;
    uint8_t death_company;
    const char *place_id;
    const char *enemy_id;
} wah_content_cond;

typedef struct { uint8_t key; int16_t value; } wah_content_relic_param;
typedef struct {
    const char *id;
    const char *name;
    uint8_t tier;
    const char *effect;
    const wah_content_relic_param *params;
    uint8_t param_count;
} wah_content_relic;

typedef struct {
    const char *id;
    const char *name;
    const char *description;
    uint8_t trigger;
    uint16_t value;
    const char *target;
    uint8_t hidden;
} wah_content_achievement;

typedef struct {
    const char *id;
    const char *name;
    uint8_t kind;
    uint16_t hp;
    uint8_t hits_normal, hits_crit, hit_damage;
    uint8_t center_damage_ar, center_damage_pct;
    uint8_t start_ring, rings_per_turn, attack_interval_turns;
    uint8_t phase_count;
    uint16_t phase2_threshold_hp;
    uint8_t vent_skip_turns;
    uint16_t boss_start_sec, boss_duration_sec;
    const char *description;
    const char *sprite_id;
} wah_content_enemy;

typedef struct {
    const char *id;
    uint8_t rank;
    const char *name;
    uint8_t level_min, level_max;
    uint16_t xp_min, xp_max;
    const char *equipment;
    const char *ability;
    const char *summary;
    uint8_t active_mask;
    uint8_t patrol_mask;
} wah_content_rank;

typedef struct { const char *id; const char *name; } wah_content_place;

typedef struct {
    const char *id;
    const char *title;
    const char *const *text;
    uint8_t text_count;
    struct {
        int16_t xp_milli, req_milli, loot_delta_milli;
        int8_t thirst_per_hour, rage_per_hour;
        int16_t heat_milli, cooling_milli, crit_window_milli;
        int16_t center_damage_milli, blip_rate_milli;
        int16_t patrol_reward_milli, sortie_reward_milli;
        uint8_t hp_max_bonus, ar_max_bonus;
    } modifiers;
} wah_content_day_order;

typedef struct {
    const char *id;
    uint8_t category;
    const char *const *text;
    uint8_t text_count;
    const char *speaker;
    wah_content_cond conditions;
    uint8_t tag_count;
    const char *const *tags;
} wah_content_line;

typedef struct {
    uint16_t schema_version;
    size_t names_count;
    size_t ranks_count;
    size_t places_count;
    size_t enemies_count;
    size_t relics_count;
    size_t achievements_count;
    size_t day_orders_count;
    size_t lines_count;
} wah_content_index;

extern const char *const wch_names[WCH_NAMES_COUNT];
extern const wah_content_rank wch_ranks[WCH_RANKS_COUNT];
extern const wah_content_place wch_places[WCH_PLACES_COUNT];
extern const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT];
extern const wah_content_relic wch_relics[WCH_RELICS_COUNT];
extern const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT];
extern const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT];
extern const wah_content_line wch_lines[WCH_LINES_COUNT];

const wah_content_index *wah_content_get(void);

#endif /* WAH_CONTENT_H */
