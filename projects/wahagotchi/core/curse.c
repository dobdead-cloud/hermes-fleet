#include "curse.h"

#include "game.h"
#include "progression.h"

static uint8_t clamp_curse(int v)
{
    if (v < 0) {
        return 0;
    }
    if (v > WAH_SCALE_MAX) {
        return (uint8_t)WAH_SCALE_MAX;
    }
    return (uint8_t)v;
}

void curse_add_thirst(wah_game *g, int delta)
{
    if (g == NULL) {
        return;
    }
    g->fighter.curse.thirst = clamp_curse((int)g->fighter.curse.thirst + delta);
}

void curse_add_rage(wah_game *g, int delta)
{
    if (g == NULL) {
        return;
    }
    g->fighter.curse.rage = clamp_curse((int)g->fighter.curse.rage + delta);
}

int curse_check_death_company(wah_game *g)
{
    wah_fighter *f;

    if (g == NULL) {
        return 0;
    }
    f = &g->fighter;
    if (f->flag_black_rage || f->curse.rage < 100) {
        return 0;
    }
    f->flag_black_rage = 1;
    f->curse.rage = 100;
    f->dc_raids_total = (uint8_t)(3u + wah_rng_bounded(&g->rng, 3u)); /* 3..5, скрыто */
    f->dc_raids_used = 0;
    game_chronicle_add(g, WAH_CHRON_DEATH_COMPANY, 0, 0);
    return 1;
}

void curse_tick(wah_game *g)
{
    wah_fighter *f;
    uint64_t t;

    if (g == NULL) {
        return;
    }
    f = &g->fighter;
    t = g->tick;
    if (f->flag_black_rage) {
        return;
    }
    if (f->care.satiety == 0 && (t % 30u) == 0u) {
        curse_add_thirst(g, 1);
    } else if (f->care.satiety < 25 && (t % 60u) == 0u) {
        curse_add_thirst(g, 1);
    }
    if (f->curse.thirst > 70 && (t % 30u) == 0u) {
        curse_add_rage(g, 1);
    }
    (void)curse_check_death_company(g);
}

void curse_after_combat(wah_game *g, int intensity)
{
    if (g == NULL) {
        return;
    }
    if (intensity < 1) {
        intensity = 1;
    }
    curse_add_thirst(g, intensity * 2);
    if (g->fighter.curse.thirst > 70) {
        curse_add_rage(g, 1 + intensity / 3);
    }
    (void)curse_check_death_company(g);
}

int curse_mission_finished(wah_game *g)
{
    wah_fighter *f;

    if (g == NULL) {
        return 0;
    }
    f = &g->fighter;
    if (!f->flag_black_rage) {
        return 0;
    }
    if (f->dc_raids_used < 255) {
        f->dc_raids_used++;
    }
    if (f->dc_raids_used >= f->dc_raids_total) {
        progression_die(g, WAH_DEATH_CAUSE_BLACK_RAGE);
        return 1;
    }
    return 0;
}
