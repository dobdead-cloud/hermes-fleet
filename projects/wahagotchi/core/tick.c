#include "tick.h"

#include "curse.h"
#include "events.h"
#include "game.h"

static void dec_care(uint8_t *v)
{
    if (*v > 0) {
        (*v)--;
    }
}

uint32_t tick_day(const wah_game *g)
{
    if (g == NULL) {
        return 1;
    }
    return (uint32_t)(g->tick / 1440u) + 1u;
}

void tick_advance(wah_game *g, uint32_t minutes)
{
    uint32_t i;

    if (g == NULL) {
        return;
    }
    if (g->state == ST_SLEEP) {
        return; /* в ST_SLEEP тик стоит */
    }
    for (i = 0; i < minutes; i++) {
        uint64_t t;
        g->tick++;
        t = g->tick;
        if ((t % 10u) == 0u) {
            dec_care(&g->fighter.care.satiety); /* 6/ч */
        }
        if ((t % 90u) == 0u) {
            dec_care(&g->fighter.care.energy); /* 1 за 90 мин */
        }
        if ((t % 30u) == 0u) {
            dec_care(&g->fighter.care.equipment); /* 2/ч */
        }
        if ((t % 30u) == 0u) {
            dec_care(&g->fighter.care.tradition); /* 2/ч */
        }
        curse_tick(g);
        if ((t % 60u) == 0u) {
            wah_order_modifiers mods;
            events_get_current_modifiers(g, &mods);
            if (mods.thirst_per_hour != 0) {
                curse_add_thirst(g, (int)mods.thirst_per_hour);
            }
            if (mods.rage_per_hour != 0) {
                curse_add_rage(g, (int)mods.rage_per_hour);
                (void)curse_check_death_company(g);
            }
        }
        events_tick(g);
    }
}

void tick_catch_up(wah_game *g, uint64_t saved_abs_tick, uint64_t now_abs_tick)
{
    uint64_t delta;

    if (g == NULL || now_abs_tick <= saved_abs_tick) {
        return;
    }
    delta = now_abs_tick - saved_abs_tick;
    if (delta > (uint64_t)WAH_CATCHUP_MAX_MIN) {
        delta = (uint64_t)WAH_CATCHUP_MAX_MIN;
    }
    tick_advance(g, (uint32_t)delta);
}
