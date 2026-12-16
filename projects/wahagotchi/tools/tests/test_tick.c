#include <stdio.h>

#include "game.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    wah_game g2;
    uint32_t i;

    /* Главный критерий этапа 1: 10 000 тиков без падения. */
    game_init(&g, 123456u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    tick_advance(&g, 10000u);
    CHECK(g.tick == 10000u);
    CHECK(g.fighter.care.satiety <= 100u);
    CHECK(g.fighter.care.energy <= 100u);
    CHECK(g.fighter.care.equipment <= 100u);
    CHECK(g.fighter.care.tradition <= 100u);
    CHECK(g.fighter.care.satiety == 0u);
    CHECK(g.fighter.care.energy == 0u);
    CHECK(g.fighter.curse.thirst <= 100u);
    CHECK(g.fighter.curse.rage <= 100u);
    CHECK(g.fighter.career_stage >= 1u && g.fighter.career_stage <= WAH_STAGE_MAX);
    CHECK(g.tick / 1440u + 1u == g.day);

    /* День/приказ: на границе суток появляется новый приказ. */
    game_init(&g, 5u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.tick = 1439u;
    g.day = 1u;
    events_choose_day_order(&g, 0u);
    CHECK(g.order_pending == 0u);
    tick_advance(&g, 1u);
    CHECK(g.day == 2u);
    CHECK(g.order_pending == 1u);
    CHECK(g.day_order_id == WAH_DAY_ORDER_NONE);

    /* Досчёт пропущенного с потолками. */
    game_init(&g, 9u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    tick_catch_up(&g, 100u, 100u);
    CHECK(g.tick == 0u);
    tick_catch_up(&g, 0u, 100000u);
    CHECK(g.tick == 100000u);
    CHECK(g.fighter.care.satiety == 0u);
    CHECK(g.pending_death == 0u);
    tick_catch_up(&g, 500000u, 100u); /* обратное время — игнор */
    CHECK(g.tick == 100000u);

    /* В ST_SLEEP тик стоит. */
    game_init(&g2, 3u, WAH_SKIN_BLOOD_ANGELS);
    g2.state = ST_SLEEP;
    tick_advance(&g2, 500u);
    CHECK(g2.tick == 0u);
    g2.state = ST_MAIN;
    tick_advance(&g2, 10u);
    CHECK(g2.tick == 10u);

    /* Массовый прогон на устойчивость диапазонов. */
    for (i = 0; i < 50u; i++) {
        game_init(&g, 1000u + i, (uint8_t)(i % WAH_SKIN_COUNT));
        g.state = ST_MAIN;
        tick_advance(&g, 2000u);
        CHECK(g.fighter.care.satiety <= 100u);
        CHECK(g.fighter.curse.rage <= 100u);
        CHECK(g.fighter.career_stage >= 1u);
    }
    return 0;
}
