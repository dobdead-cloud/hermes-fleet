/*
 * Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править.
 * Источник: 11 JSON-файлов контента в tools/content/; ссылочная целостность проверена validate.py.
 */
#ifndef WAH_CONTENT_H
#define WAH_CONTENT_H

#include <stddef.h>
#include <stdint.h>

#define WAH_CONTENT_SCHEMA_VERSION 1u
#define WAH_CONTENT_SOURCE_HASH 0x91FD3892u
#define WCH_ORDERS_COUNT 4u
#define WCH_SECTORS_COUNT 6u
#define WCH_ENEMIES_COUNT 10u
#define WCH_EQUIPMENT_COUNT 3u
#define WCH_EVENTS_COUNT 31u
#define WCH_DAY_ORDERS_COUNT 10u
#define WCH_LINES_COUNT 336u
#define WCH_RELICS_COUNT 12u
#define WCH_ACHIEVEMENTS_COUNT 20u
#define WCH_BOSSES_COUNT 2u
#define WCH_BRANCHES_COUNT 7u
#define WCH_LINE_TEXT_MAX 5u

typedef enum {
    WCH_ORDER_ORDER = 0, WCH_ORDER_SKIN = 1
} wah_content_order_kind;
typedef enum {
    WCH_STAT_STRENGTH = 0, WCH_STAT_AGILITY = 1, WCH_STAT_WILL = 2, WCH_STAT_ENDURANCE = 3
} wah_content_stat;
typedef enum {
    WCH_LOOT_INFOPLATE = 0, WCH_LOOT_GENE_SEED = 1, WCH_LOOT_ARMOR_FRAGMENT = 2,
    WCH_LOOT_RELIC = 3, WCH_LOOT_COMMAND_PLATE = 4
} wah_content_loot_kind;
typedef enum {
    WCH_BLIP_CONTACT = 0, WCH_BLIP_STALKER = 1, WCH_BLIP_CEILING = 2,
    WCH_BLIP_SWARM = 3, WCH_BLIP_RITUAL = 4, WCH_BLIP_WARP = 5
} wah_content_blip_kind;
typedef enum {
    WCH_HAZARD_RADIATION = 0, WCH_HAZARD_REINFORCEMENTS = 1, WCH_HAZARD_PSYCHOSIS = 2,
    WCH_HAZARD_FLOODED = 3, WCH_HAZARD_HEAVY_COMBAT = 4, WCH_HAZARD_WARP = 5
} wah_content_hazard;
typedef enum {
    WCH_ECAT_SECTOR = 0, WCH_ECAT_CURSE = 1, WCH_ECAT_CAREER = 2,
    WCH_ECAT_BASE = 3, WCH_ECAT_URGENT = 4
} wah_content_event_cat;
typedef enum {
    WCH_LCAT_CALM = 0, WCH_LCAT_THIRST = 1, WCH_LCAT_RAGE = 2, WCH_LCAT_DEATH_COMPANY = 3,
    WCH_LCAT_DREADNOUGHT = 4, WCH_LCAT_SECTOR = 5, WCH_LCAT_BOSS = 6,
    WCH_LCAT_ADVICE = 7, WCH_LCAT_CAREER = 8, WCH_LCAT_EVENT = 9
} wah_content_line_cat;
typedef enum {
    WCH_ACH_CAREER_STAGE = 0, WCH_ACH_MISSION_COUNT = 1, WCH_ACH_SECTOR_CLEAR = 2,
    WCH_ACH_BOSS_DEFEATED = 3, WCH_ACH_RELIC_COUNT = 4, WCH_ACH_RAGE_REACHED = 5,
    WCH_ACH_DEATH_COMPANY = 6, WCH_ACH_DREADNOUGHT = 7, WCH_ACH_INJURY_COUNT = 8,
    WCH_ACH_LAST_STAND = 9
} wah_content_ach_type;
typedef enum {
    WCH_STAGE_NONE = -1, WCH_STAGE_NEOPHYTE = 0, WCH_STAGE_TACTICAL = 1,
    WCH_STAGE_STORMTROOPER = 2, WCH_STAGE_TERMINATOR = 3,
    WCH_STAGE_SANGUINARY_GUARD = 4, WCH_STAGE_DREAD_FURIOSO = 5,
    WCH_STAGE_DREAD_LIBRARIAN = 6
} wah_content_stage;

typedef enum {
    WCH_BOSS_KIND_MAGUS = 0, WCH_BOSS_KIND_PATRIARCH = 1,
    WCH_BOSS_KIND_CHAOS_TERMINATOR = 2, WCH_BOSS_KIND_WARP_HERALD = 3
} wah_content_boss_kind;
typedef enum {
    WCH_BOSS_EFFECT_NONE = 0, WCH_BOSS_EFFECT_BLEED = 1, WCH_BOSS_EFFECT_STUN = 2,
    WCH_BOSS_EFFECT_RAGE = 3, WCH_BOSS_EFFECT_THIRST = 4, WCH_BOSS_EFFECT_SUMMON = 5
} wah_content_boss_effect;

typedef struct {
    uint16_t flag;
    uint8_t min_rage, max_rage, min_thirst, max_thirst, career_min, death_company;
    const char *sector_id;
    const char *boss_id;
} wah_content_cond;

typedef struct {
    const char *id;
    uint8_t kind;
    const char *name;
    const uint16_t *palette;
    int8_t stat_shift[4];
    const char *base_order_id;
    const char *const *line_ids;
    uint8_t line_count;
    const char *description;
} wah_content_order;

typedef struct {
    const char *id;
    const char *name;
    uint8_t order;
    uint8_t hazard;
    const char *summary;
    uint16_t injury_milli;
    const char *const *enemy_ids;
    const char *boss_id;
    uint8_t enemy_count;
    uint8_t loot_mask;
    uint8_t blip_mask;
    const char *background_id;
} wah_content_sector;

typedef struct {
    const char *id;
    const char *name;
    uint8_t kind;
    uint8_t threat;
    uint8_t blip_kind;
    uint8_t reaction_window_sec;
    uint8_t attack_type;
    uint8_t armor;
    uint8_t attack_power;
    uint8_t xp;
    uint8_t requisition;
    const char *description;
    const char *sprite_id;
} wah_content_enemy;

typedef struct {
    const char *id;
    const char *name;
    uint8_t profile;
    const char *summary;
    struct {
        uint8_t ranged, melee, armor, mobility, heat_capacity, fuel_shots, block;
        int8_t blip_window_mod_sec;
    } modifiers;
    uint8_t special_mask;
    const char *sprite_id;
} wah_content_equipment;

typedef struct {
    const char *id;
    const char *title;
    const char *const *text;
    uint8_t text_count;
    struct {
        int16_t xp_milli, req_milli, loot_delta_milli;
        int8_t thirst_per_hour, rage_per_hour;
        int16_t injury_milli, blip_milli;
    } modifiers;
} wah_content_day_order;

typedef struct {
    uint8_t op;
    uint8_t target;
    int16_t delta;
    uint8_t flag_value;
    const char *relic_id;
    uint16_t light_per_mille, heavy_per_mille;
} wah_content_effect;

typedef struct {
    const char *id;
    const char *label;
    const char *const *result_text;
    uint8_t result_count;
    const wah_content_effect *effects;
    uint8_t effect_count;
} wah_content_choice;

typedef struct {
    const char *id;
    const char *title;
    uint8_t category;
    const char *const *text;
    uint8_t text_count;
    const wah_content_choice *choices;
    uint8_t choice_count;
    wah_content_cond conditions;
    uint8_t weight;
} wah_content_event;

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
    const char *id;
    const char *name;
    uint8_t kind;
    uint8_t rarity;
    const char *sector_id;
    const char *summary;
    struct {
        uint8_t melee_bonus, ranged_bonus, armor_bonus, thirst_reduction, rage_reduction;
        uint16_t xp_milli, req_milli;
        uint8_t blip_window_bonus_sec;
    } passive;
    const char *const *flavor;
    uint8_t flavor_count;
    const char *sprite_id;
} wah_content_relic;

typedef struct {
    const char *id;
    const char *name;
    const char *description;
    uint8_t type;
    uint16_t value;
    const char *target;
    uint8_t hidden;
    const char *icon_id;
} wah_content_achievement;

typedef struct {
    const char *name;
    uint8_t power;
    uint8_t effect;
} wah_content_boss_attack;

typedef struct {
    const char *id;
    const char *name;
    uint8_t kind;
    const char *sector_id;
    const char *enemy_id;
    uint8_t hp;
    uint8_t turn_limit;
    const wah_content_boss_attack *attacks;
    uint8_t attack_count;
    uint8_t weakness;
    const char *const *intro;
    uint8_t intro_count;
    const char *reward_relic_id;
    uint16_t reward_xp;
    uint16_t reward_requisition;
} wah_content_boss;

typedef struct {
    uint8_t present;
    uint8_t stat_min[4];
    uint8_t injuries_min, injuries_max, requires_will_high;
} wah_content_requirements;

typedef struct {
    int8_t stat[4];
    uint16_t melee_milli, damage_milli;
    uint8_t armor_bonus, blip_window_penalty_sec;
} wah_content_branch_mods;

typedef struct {
    const char *id;
    const char *name;
    uint8_t kind;
    int8_t from_stage;
    int8_t to_stage;
    uint8_t branch_group;
    const char *const *exclusive_with;
    uint8_t exclusive_count;
    wah_content_requirements requirements;
    uint8_t has_modifiers;
    wah_content_branch_mods modifiers;
    const char *description;
    const char *const *flavor;
    uint8_t flavor_count;
    const char *art_id;
} wah_content_branch;

typedef struct wah_content_index {
    uint16_t schema_version;
    size_t orders_count;
    size_t sectors_count;
    size_t enemies_count;
    size_t equipment_count;
    size_t events_count;
    size_t day_orders_count;
    size_t lines_count;
    size_t relics_count;
    size_t achievements_count;
    size_t bosses_count;
    size_t branches_count;
} wah_content_index;

extern const wah_content_order wch_orders[WCH_ORDERS_COUNT];
extern const wah_content_sector wch_sectors[WCH_SECTORS_COUNT];
extern const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT];
extern const wah_content_equipment wch_equipment[WCH_EQUIPMENT_COUNT];
extern const wah_content_event wch_events[WCH_EVENTS_COUNT];
extern const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT];
extern const wah_content_line wch_lines[WCH_LINES_COUNT];
extern const wah_content_relic wch_relics[WCH_RELICS_COUNT];
extern const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT];
extern const wah_content_boss wch_bosses[WCH_BOSSES_COUNT];
extern const wah_content_branch wch_branches[WCH_BRANCHES_COUNT];

/* Возвращает ненулевой указатель на статическую таблицу индексов. */
const wah_content_index *wah_content_get(void);

#endif /* WAH_CONTENT_H */
