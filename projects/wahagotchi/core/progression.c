#include "progression.h"

#include <stdio.h>
#include <string.h>

#include "curse.h"
#include "events.h"
#include "game.h"

static uint8_t stat_for_injury(uint8_t kind)
{
    switch (kind) {
    case WAH_INJURY_LOST_LIMB:
    case WAH_INJURY_LOST_EYE:
    case WAH_INJURY_NERVE_DAMAGE:
        return WAH_STAT_AGILITY;
    case WAH_INJURY_TBI:
        return WAH_STAT_WILL;
    case WAH_INJURY_BURN:
    case WAH_INJURY_GENE_INSTABILITY:
    case WAH_INJURY_CRACKED_RIBS:
    default:
        return WAH_STAT_ENDURANCE;
    }
}

uint32_t progression_next_stage_xp(uint8_t stage)
{
    switch (stage) {
    case 1:
        return 300u;
    case 2:
        return 900u;
    case 3:
        return 1800u;
    default:
        return 0xFFFFFFFFu;
    }
}

void progression_clear_injuries(wah_fighter *f)
{
    if (f == NULL) {
        return;
    }
    f->injury_count = 0;
    memset(f->injuries, 0, sizeof(f->injuries));
}

void progression_check_promotion(wah_game *g)
{
    wah_fighter *f;
    int guard = 0;

    if (g == NULL) {
        return;
    }
    f = &g->fighter;
    if (f->dreadnought != WAH_DREAD_NONE) {
        return;
    }
    while (guard++ < 4) {
        if (f->career_stage == 1 && f->xp >= 300u) {
            f->career_stage = 2;
            game_chronicle_add(g, WAH_CHRON_PROMOTION, (int16_t)f->career_stage, 0);
            continue;
        }
        if (f->career_stage == 2) {
            if (f->xp >= 900u) {
                f->pending_branch = 1;
            }
            break;
        }
        if (f->career_stage == 3) {
            if (f->xp >= 1800u && !f->flag_black_rage && f->branch != WAH_BRANCH_NONE &&
                f->dreadnought == WAH_DREAD_NONE) {
                f->career_stage = 4;
                game_chronicle_add(g, WAH_CHRON_PROMOTION, (int16_t)f->career_stage,
                                   (int16_t)f->branch);
            }
            break;
        }
        break;
    }
}

void progression_add_xp(wah_game *g, uint32_t xp)
{
    if (g == NULL) {
        return;
    }
    g->fighter.xp += xp;
    progression_check_promotion(g);
}

int progression_choose_branch(wah_game *g, uint8_t branch)
{
    wah_fighter *f;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (branch != WAH_BRANCH_STORMTROOPER && branch != WAH_BRANCH_TERMINATOR) {
        return -1;
    }
    if (f->career_stage != 2 || f->xp < 900u) {
        return -3;
    }
    if (f->flag_black_rage) {
        return -2; /* Рота Смерти не слушается приказов */
    }
    if (f->dreadnought != WAH_DREAD_NONE) {
        return -4;
    }
    f->branch = branch;
    f->pending_branch = 0;
    f->career_stage = 3;
    game_chronicle_add(g, WAH_CHRON_PROMOTION, 3, (int16_t)branch);
    progression_check_promotion(g);
    return 0;
}

int progression_add_injury(wah_game *g, uint8_t kind, uint8_t severity)
{
    wah_fighter *f;
    int idx = -1;
    int drop;

    if (g == NULL) {
        return -1;
    }
    if (kind >= WAH_INJURY_KIND_COUNT) {
        kind = WAH_INJURY_LOST_LIMB;
    }
    if (severity != WAH_SEVERITY_HEAVY) {
        severity = WAH_SEVERITY_LIGHT;
    }
    f = &g->fighter;
    if (f->injury_count < WAH_MAX_INJURIES) {
        idx = (int)f->injury_count;
        f->injuries[f->injury_count].kind = kind;
        f->injuries[f->injury_count].severity = severity;
        f->injuries[f->injury_count].treated = 0;
        f->injury_count++;
    }
    drop = (severity == WAH_SEVERITY_HEAVY) ? 4 : 1;
    (void)wah_model_add_stat(f, stat_for_injury(kind), -drop);
    if (severity == WAH_SEVERITY_HEAVY) {
        curse_add_rage(g, 25);
        if (wah_model_heavy_injury_count(f) >= 2 &&
            f->dreadnought == WAH_DREAD_NONE) {
            f->pending_rubicon = 1;
        }
    }
    game_chronicle_add(g, WAH_CHRON_INJURY, (int16_t)kind, (int16_t)severity);
    return idx;
}

uint32_t progression_heal_cost(const wah_fighter *f)
{
    uint32_t cost = 0;
    uint8_t i;

    if (f == NULL) {
        return 10u;
    }
    for (i = 0; i < f->injury_count && i < WAH_MAX_INJURIES; i++) {
        cost += (f->injuries[i].severity >= WAH_SEVERITY_HEAVY) ? 50u : 20u;
    }
    if (f->injury_count == 0) {
        return 10u;
    }
    return cost;
}

void progression_die(wah_game *g, uint8_t cause)
{
    wah_fighter *f;
    wah_memorial_entry *m;

    if (g == NULL || g->pending_death) {
        return;
    }
    f = &g->fighter;
    g->pending_death = 1;
    g->death_cause = cause;
    g->state = ST_DEATH;
    if (g->memorial_count < WAH_MEMORIAL_MAX) {
        m = &g->memorial[g->memorial_count];
        memset(m, 0, sizeof(*m));
        snprintf(m->name, WAH_NAME_MAX, "%s", f->name);
        m->missions = f->missions;
        m->skin = f->skin;
        m->cause = cause;
        g->memorial_count++;
    }
    game_chronicle_add(g, WAH_CHRON_DEATH, (int16_t)cause, 0);
}

int progression_resolve_rubicon(wah_game *g, uint8_t choice)
{
    wah_fighter *f;
    int roll;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (!f->pending_rubicon) {
        return -1;
    }
    if (choice == 0) {
        roll = (int)wah_rng_bounded(&g->rng, 100u) + (int)(f->stats.will / 2u);
        if (roll >= 65) {
            f->primaris = 1;
            progression_clear_injuries(f);
            f->pending_rubicon = 0;
            (void)wah_model_add_stat(f, WAH_STAT_STRENGTH, 5);
            (void)wah_model_add_stat(f, WAH_STAT_AGILITY, 5);
            (void)wah_model_add_stat(f, WAH_STAT_WILL, 5);
            (void)wah_model_add_stat(f, WAH_STAT_ENDURANCE, 5);
            game_chronicle_add(g, WAH_CHRON_RUBICON, 0, f->career_stage);
            g->state = ST_MAIN;
            return WAH_RUBICON_PRIMARIS;
        }
        progression_die(g, WAH_DEATH_CAUSE_RUBICON);
        return WAH_RUBICON_DEATH;
    }
    if (choice == 1) {
        f->dreadnought = (f->stats.will >= 60u) ? WAH_DREAD_LIBRARIAN : WAH_DREAD_FURIOSO;
        progression_clear_injuries(f);
        f->pending_rubicon = 0;
        (void)wah_model_add_stat(f, WAH_STAT_WILL, 5);
        game_chronicle_add(g, WAH_CHRON_RUBICON, 1, (int16_t)f->dreadnought);
        g->state = ST_MAIN;
        return WAH_RUBICON_DREADNOUGHT;
    }
    return -1;
}

void progression_successor(wah_game *g, uint8_t skin)
{
    uint16_t old_gene;
    uint8_t old_relic_count;
    uint16_t old_relic;
    int i;

    if (g == NULL) {
        return;
    }
    old_gene = g->fighter.gene_seed;
    old_relic_count = g->fighter.relic_count;
    old_relic = (old_relic_count > 0) ? g->fighter.relic_ids[0] : 16u;

    wah_fighter_init(&g->fighter, skin, &g->rng);
    g->fighter.gene_seed = old_gene;
    if (old_relic_count > 0) {
        g->fighter.relic_count = 1;
        g->fighter.relic_ids[0] = old_relic;
        for (i = 0; i < WAH_STAT_COUNT; i++) {
            (void)wah_model_add_stat(&g->fighter, (uint8_t)i, 2);
        }
    }

    g->pending_death = 0;
    g->death_cause = WAH_DEATH_CAUSE_NONE;
    memset(&g->mission, 0, sizeof(g->mission));
    g->mission.status = WAH_MISSION_NONE;
    g->urgent_active = 0;
    g->urgent_kind = 0;
    g->urgent_result = 0;
    g->urgent_deadline_tick = 0;
    g->day_order_id = WAH_DAY_ORDER_NONE;
    g->order_day = 0;
    g->order_pending = 1;
    events_offer_day_orders(g);
    g->state = ST_MAIN;
    game_chronicle_add(g, WAH_CHRON_SUCCESSION, (int16_t)g->memorial_count, 0);
}
