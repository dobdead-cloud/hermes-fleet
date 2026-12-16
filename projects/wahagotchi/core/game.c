#include "game.h"

#include <string.h>

#include "curse.h"
#include "progression.h"
#include "tick.h"

static uint8_t clamp8_100(int v)
{
    if (v < 0) {
        return 0;
    }
    if (v > WAH_SCALE_MAX) {
        return (uint8_t)WAH_SCALE_MAX;
    }
    return (uint8_t)v;
}

void game_chronicle_add(wah_game *g, uint8_t kind, int16_t a, int16_t b)
{
    uint32_t idx;

    if (g == NULL) {
        return;
    }
    if (g->chronicle_count < WAH_CHRONICLE_MAX) {
        idx = ((uint32_t)g->chronicle_head + g->chronicle_count) % WAH_CHRONICLE_MAX;
        g->chronicle_count++;
    } else {
        idx = g->chronicle_head;
        g->chronicle_head = (uint16_t)((g->chronicle_head + 1u) % WAH_CHRONICLE_MAX);
    }
    g->chronicle[idx].tick = (uint32_t)g->tick;
    g->chronicle[idx].kind = kind;
    g->chronicle[idx].a = a;
    g->chronicle[idx].b = b;
}

void game_init(wah_game *g, uint64_t seed, uint8_t skin)
{
    if (g == NULL) {
        return;
    }
    memset(g, 0, sizeof(*g));
    wah_rng_seed(&g->rng, seed);
    g->tick = 0;
    g->day = 1;
    g->state = ST_MAIN;
    g->selected_sector = 0;
    g->selected_equipment = 0;
    g->selected_duration_idx = 0;
    g->menu_cursor = 0;
    g->sub_cursor = 0;
    g->day_order_id = WAH_DAY_ORDER_NONE;
    g->order_day = 0;
    g->order_pending = 0;
    g->pending_death = 0;
    g->death_cause = WAH_DEATH_CAUSE_NONE;
    g->mission.status = WAH_MISSION_NONE;
    g->chronicle_head = 0;
    g->chronicle_count = 0;
    g->memorial_count = 0;
    wah_fighter_init(&g->fighter, skin, &g->rng);
    events_offer_day_orders(g);
}

uint8_t game_duration_minutes(uint8_t duration_idx)
{
    switch (duration_idx) {
    case 0:
        return 5;
    case 1:
        return 15;
    case 2:
        return 45;
    default:
        return 0;
    }
}

uint8_t game_duration_index(uint8_t minutes)
{
    switch (minutes) {
    case 5:
        return 0;
    case 15:
        return 1;
    case 45:
        return 2;
    default:
        return 0xFF;
    }
}

int game_is_death_company(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    return g->fighter.flag_black_rage != 0;
}

int game_action_feed(wah_game *g)
{
    wah_fighter *f;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (f->flag_black_rage) {
        return -2; /* Рота Смерти: кормить нельзя */
    }
    if (f->requisition < 10) {
        return -1;
    }
    f->requisition -= 10;
    f->care.satiety = clamp8_100((int)f->care.satiety + 25);
    f->care.energy = clamp8_100((int)f->care.energy + 12);
    game_chronicle_add(g, WAH_CHRON_FEED, 10, (int16_t)f->care.satiety);
    return 0;
}

int game_action_heal(wah_game *g)
{
    wah_fighter *f;
    uint32_t cost;
    uint8_t had_injuries;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (f->flag_black_rage) {
        return -2;
    }
    cost = progression_heal_cost(f);
    if (f->requisition < (int32_t)cost) {
        return -1;
    }
    f->requisition -= (int32_t)cost;
    had_injuries = f->injury_count;
    if (had_injuries > 0) {
        progression_clear_injuries(f);
        f->care.satiety = clamp8_100((int)f->care.satiety + 10);
    } else {
        f->care.satiety = clamp8_100((int)f->care.satiety + 25);
    }
    game_chronicle_add(g, WAH_CHRON_HEAL, (int16_t)cost, (int16_t)had_injuries);
    return 0;
}

int game_action_art(wah_game *g)
{
    wah_fighter *f;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (f->flag_black_rage) {
        return -2;
    }
    curse_add_thirst(g, -20);
    curse_add_rage(g, -10);
    f->care.tradition = clamp8_100((int)f->care.tradition + 15);
    f->care.equipment = clamp8_100((int)f->care.equipment + 12);
    game_chronicle_add(g, WAH_CHRON_ART, (int16_t)f->curse.thirst, (int16_t)f->curse.rage);
    tick_advance(g, 60);
    return 0;
}

int game_action_chalice(wah_game *g)
{
    wah_fighter *f;
    uint8_t old_rage;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (f->flag_black_rage) {
        return -2;
    }
    if (g->tick < (uint64_t)f->chalice_ready_tick) {
        return -1; /* ритуал уже был менее суток назад */
    }
    old_rage = f->curse.rage;
    curse_add_rage(g, -25);
    f->care.tradition = clamp8_100((int)f->care.tradition + 10);
    f->chalice_ready_tick = (uint32_t)(g->tick + WAH_CHALICE_COOLDOWN_MIN);
    if (old_rage > 60 && wah_rng_bounded(&g->rng, 100) < 20) {
        progression_add_injury(g, (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                               WAH_SEVERITY_LIGHT);
    }
    game_chronicle_add(g, WAH_CHRON_CUP, (int16_t)f->curse.rage, 0);
    tick_advance(g, 30);
    return 0;
}

int game_action_train(wah_game *g, uint8_t stat)
{
    wah_fighter *f;

    if (g == NULL) {
        return -1;
    }
    f = &g->fighter;
    if (f->flag_black_rage) {
        return -2;
    }
    if (stat >= WAH_STAT_COUNT) {
        return -3;
    }
    if (f->care.energy < 15) {
        return -1;
    }
    f->care.energy = (uint8_t)(f->care.energy - 15);
    (void)wah_model_add_stat(f, stat, 1);
    curse_add_thirst(g, 3);
    game_chronicle_add(g, WAH_CHRON_TRAIN, (int16_t)stat, 1);
    tick_advance(g, 60);
    return 0;
}
