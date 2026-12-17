#include "curse.h"

#include "content.h"
#include "game.h"
#include "progression.h"

static uint8_t clamp_u8(int v, int lo, int hi)
{
    if (v < lo) {
        return (uint8_t)lo;
    }
    if (v > hi) {
        return (uint8_t)hi;
    }
    return (uint8_t)v;
}

uint32_t wah_curse_floor_rage(const wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return wah_min_rage(g->marine.level);
}

void wah_curse_add_thirst(wah_game *g, int delta)
{
    if (g == NULL) {
        return;
    }
    g->marine.thirst = clamp_u8((int)g->marine.thirst + delta, 0, 100);
    g->marine.thirstFrac = 0u;
}

void wah_curse_add_rage(wah_game *g, int delta)
{
    int floor_rage;
    int v;

    if (g == NULL) {
        return;
    }
    floor_rage = (int)wah_min_rage(g->marine.level);
    v = (int)g->marine.rage + delta;
    if (v < floor_rage) {
        v = floor_rage;
    }
    g->marine.rage = clamp_u8(v, floor_rage, 100);
    g->marine.rageFrac = 0u;
}

void wah_curse_enter_dc(wah_game *g)
{
    if (g == NULL || g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return;
    }
    g->marine.rank = WAH_RANK_DEATH_COMPANY;
    g->marine.deathCompanyRuns = 3u;
    g->marine.rage = 100u;
    g->marine.rageFrac = 0u;
    game_chronicle_add(g, WAH_CHRON_DEATH_COMPANY, 0, 0);
}

int wah_curse_roll(wah_game *g)
{
    int chance;
    int resist;
    uint32_t roll;

    if (g == NULL) {
        return WAH_RAGE_CALM;
    }
    if (g->marine.rage < 100u) {
        return WAH_RAGE_CALM;
    }
    resist = wah_relic_param_sum(&g->progress, WCH_RP_FALL_RESIST_BONUS_PCT);
    chance = 75 - resist;
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 100) {
        chance = 100;
    }
    roll = (chance >= 100) ? 0u : wah_rng_bounded(&g->rng, 100u);
    if ((int)roll < chance) {
        /* Провал сопротивления: Рота Смерти; у Дредноута второго спасения нет. */
        if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
            g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
            wah_progression_kill_marine(g, WAH_DEATH_BLACK_RAGE);
            return WAH_RAGE_DEATH;
        }
        wah_curse_enter_dc(g);
        return WAH_RAGE_FELL;
    }
    g->marine.rage = 80u;
    g->marine.rageFrac = 0u;
    g->marine.hadBlackRage = 1u;
    return WAH_RAGE_RESISTED;
}

int wah_curse_on_rage(wah_game *g)
{
    if (g == NULL || g->marine.rage < 100u) {
        return WAH_RAGE_CALM;
    }
    return wah_curse_roll(g);
}
