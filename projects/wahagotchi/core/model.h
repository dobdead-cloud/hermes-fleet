#ifndef WAH_MODEL_H
#define WAH_MODEL_H

#include <stddef.h>
#include <stdint.h>

#include "rng.h"

#define WAH_STAT_MAX 99
#define WAH_SCALE_MAX 100
#define WAH_NAME_MAX 40
#define WAH_MAX_INJURIES 12
#define WAH_MAX_RELICS 40
#define WAH_CHRONICLE_MAX 60
#define WAH_MEMORIAL_MAX 20
#define WAH_STAGE_MAX 4

typedef enum {
    WAH_STAT_STRENGTH = 0,
    WAH_STAT_AGILITY = 1,
    WAH_STAT_WILL = 2,
    WAH_STAT_ENDURANCE = 3,
    WAH_STAT_COUNT = 4
} wah_stat;

typedef enum {
    WAH_SKIN_BLOOD_ANGELS = 0,
    WAH_SKIN_FLESH_TEARERS = 1,
    WAH_SKIN_ANGELS_VERMILLION = 2,
    WAH_SKIN_LAMENTERS = 3,
    WAH_SKIN_COUNT = 4
} wah_skin;

typedef enum {
    WAH_BRANCH_NONE = 0,
    WAH_BRANCH_STORMTROOPER = 1,
    WAH_BRANCH_TERMINATOR = 2
} wah_branch;

typedef enum {
    WAH_DREAD_NONE = 0,
    WAH_DREAD_FURIOSO = 1,
    WAH_DREAD_LIBRARIAN = 2
} wah_dreadnought;

typedef enum {
    WAH_INJURY_LOST_LIMB = 0,
    WAH_INJURY_LOST_EYE = 1,
    WAH_INJURY_BURN = 2,
    WAH_INJURY_TBI = 3,
    WAH_INJURY_GENE_INSTABILITY = 4,
    WAH_INJURY_CRACKED_RIBS = 5,
    WAH_INJURY_NERVE_DAMAGE = 6,
    WAH_INJURY_KIND_COUNT = 7
} wah_injury_kind;

typedef enum {
    WAH_SEVERITY_LIGHT = 1,
    WAH_SEVERITY_HEAVY = 2
} wah_severity;

typedef enum {
    WAH_DEATH_CAUSE_NONE = 0,
    WAH_DEATH_CAUSE_BLACK_RAGE = 1,
    WAH_DEATH_CAUSE_RUBICON = 2,
    WAH_DEATH_CAUSE_BOSS = 3,
    WAH_DEATH_CAUSE_MISSION = 4
} wah_death_cause;

typedef struct {
    uint8_t strength;
    uint8_t agility;
    uint8_t will;
    uint8_t endurance;
} wah_stats;

typedef struct {
    uint8_t satiety;
    uint8_t energy;
    uint8_t equipment;
    uint8_t tradition;
} wah_care;

typedef struct {
    uint8_t thirst;
    uint8_t rage;
} wah_curse;

typedef struct {
    uint8_t kind;
    uint8_t severity;
    uint8_t treated;
} wah_injury;

typedef struct {
    char name[WAH_NAME_MAX];
    uint8_t skin;
    uint8_t career_stage;
    uint8_t branch;
    uint8_t primaris;
    uint8_t dreadnought;
    uint8_t pending_branch;
    uint8_t flag_black_rage;
    uint8_t dc_raids_total;
    uint8_t dc_raids_used;
    uint8_t injury_count;
    wah_injury injuries[WAH_MAX_INJURIES];
    uint8_t relic_count;
    uint16_t relic_ids[WAH_MAX_RELICS];
    uint32_t xp;
    uint32_t missions;
    uint32_t kills;
    int32_t requisition;
    uint16_t gene_seed;
    uint8_t pending_rubicon;
    uint32_t achievement_bits;
    uint32_t flags;
    uint32_t chalice_ready_tick; /* тик, раньше которого чаша недоступна */
    wah_stats stats;
    wah_care care;
    wah_curse curse;
} wah_fighter;

void wah_generate_name(char out[WAH_NAME_MAX], wah_rng *rng);
void wah_fighter_init(wah_fighter *f, uint8_t skin, wah_rng *rng);
const char *wah_skin_name(uint8_t skin);
const char *wah_stat_name(uint8_t stat);
const char *wah_injury_name(uint8_t kind);
void wah_model_apply_skin(wah_fighter *f);
int wah_model_add_stat(wah_fighter *f, uint8_t stat, int delta);
uint8_t wah_model_heavy_injury_count(const wah_fighter *f);

#endif /* WAH_MODEL_H */
