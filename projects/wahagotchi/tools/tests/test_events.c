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
    wah_order_modifiers mods;
    int i;
    int j;

    game_init(&g, 15u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    CHECK(g.order_pending == 1u);
    CHECK(g.order_offer[0] < WAH_DAY_ORDERS_COUNT);
    CHECK(g.order_offer[1] < WAH_DAY_ORDERS_COUNT);
    CHECK(g.order_offer[2] < WAH_DAY_ORDERS_COUNT);
    CHECK(g.order_offer[0] != g.order_offer[1]);
    CHECK(g.order_offer[0] != g.order_offer[2]);
    CHECK(g.order_offer[1] != g.order_offer[2]);
    CHECK(events_choose_day_order(&g, 1u) == 0);
    CHECK(g.order_pending == 0u);
    CHECK(g.day_order_id == g.order_offer[1]);
    CHECK(g.order_day == g.day);
    events_order_modifiers(g.day_order_id, &mods);
    {
        wah_order_modifiers cur;
        events_get_current_modifiers(&g, &cur);
        CHECK(cur.xp_multiplier == mods.xp_multiplier);
        CHECK(cur.requisition_multiplier == mods.requisition_multiplier);
    }
    CHECK(events_choose_day_order(&g, 3u) == -1);

    events_default_modifiers(&mods);
    CHECK(mods.xp_multiplier == 1.0f);
    CHECK(mods.requisition_multiplier == 1.0f);
    CHECK(mods.injury_risk_multiplier == 1.0f);
    CHECK(mods.blip_rate_multiplier == 1.0f);

    /* На границе суток — новый приказ. */
    game_init(&g, 16u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    CHECK(events_choose_day_order(&g, 0u) == 0);
    g.tick = 1439u;
    g.day = 1u;
    tick_advance(&g, 1u);
    CHECK(g.day == 2u);
    CHECK(g.order_pending == 1u);
    CHECK(g.day_order_id == WAH_DAY_ORDER_NONE);
    {
        wah_order_modifiers d;
        events_get_current_modifiers(&g, &d);
        CHECK(d.xp_multiplier == 1.0f);
    }

    /* Имена приказов/операций. */
    for (i = 0; i < WAH_DAY_ORDERS_COUNT; i++) {
        CHECK(events_order_name((uint8_t)i)[0] != '\0');
        CHECK(events_order_desc((uint8_t)i) != NULL);
    }
    CHECK(events_urgent_name(0)[0] != '\0');
    (void)j;

    /* Срочная операция: окно 15–60 мин, подтверждение даёт награду. */
    game_init(&g, 17u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.requisition = 100;
    events_urgent_start(&g, 0u, 5u);
    CHECK(g.urgent_active == 1u);
    CHECK(g.urgent_deadline_tick == 15u);
    CHECK(events_urgent_ack(&g) == 1);
    CHECK(g.urgent_active == 0u);
    CHECK(g.urgent_result == 2u);
    CHECK(g.fighter.requisition == 115);
    CHECK(events_urgent_ack(&g) == 0);

    /* Просрочка: потеря ресурса (чётный вид), травма (нечётный). */
    game_init(&g, 18u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.requisition = 100;
    events_urgent_start(&g, 0u, 60u);
    CHECK(g.urgent_deadline_tick == 60u);
    tick_advance(&g, 61u);
    CHECK(g.urgent_active == 0u);
    CHECK(g.urgent_result == 1u);
    CHECK(g.fighter.requisition == 75);

    game_init(&g, 19u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    CHECK(g.fighter.injury_count == 0u);
    events_urgent_start(&g, 1u, 20u);
    tick_advance(&g, 21u);
    CHECK(g.urgent_result == 1u);
    CHECK(g.fighter.injury_count >= 1u);

    for (i = 0; i < (int)WAH_DAY_ORDERS_COUNT; i++) {
        events_order_modifiers((uint8_t)i, &mods);
        CHECK(mods.xp_multiplier > 0.0f);
        CHECK(mods.requisition_multiplier > 0.0f);
        CHECK(mods.injury_risk_multiplier > 0.0f);
        CHECK(mods.blip_rate_multiplier > 0.0f);
    }
    return 0;
}
