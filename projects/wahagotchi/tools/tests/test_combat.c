#include <stdio.h>

#include "combat.h"
#include "game.h"
#include "progression.h"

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
    wah_game g1;
    wah_game g2;
    wah_boss_result out;
    int i;
    int saw_win = 0;

    for (i = 0; i < 6; i++) {
        CHECK(combat_sector_name((uint8_t)i)[0] != '\0');
        CHECK(combat_sector_danger((uint8_t)i) >= 1u);
    }
    for (i = 0; i < 3; i++) {
        CHECK(combat_equipment_name((uint8_t)i)[0] != '\0');
    }
    CHECK(combat_boss_name(0u)[0] != '\0');
    CHECK(combat_boss_name(1u)[0] != '\0');

    /* Авторасчёт вылазки: награды и запись в Хронику. */
    game_init(&g, 202u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.day_order_id = WAH_DAY_ORDER_NONE;
    radar_start(&g, 0u, 0u, 5u);
    radar_advance(&g, g.mission.duration_ms);
    CHECK(g.mission.status == WAH_MISSION_DONE);
    CHECK(g.mission.result_applied == 1u);
    CHECK(g.fighter.missions == 1u);
    CHECK(g.mission.xp_gained > 0u);
    CHECK(g.fighter.xp >= g.mission.xp_gained);
    CHECK(g.chronicle_count >= 1u);
    CHECK(g.state == ST_RESULT || g.state == ST_RUBICON || g.state == ST_DEATH);

    /* Приказ дня меняет награду (сиды и состояние RNG идентичны). */
    game_init(&g, 909u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    events_choose_day_order(&g, 0u);
    g.day_order_id = 0u; /* +15% опыта */
    g.order_day = g.day;
    g.order_pending = 0u;
    radar_start(&g, 0u, 0u, 5u);
    radar_advance(&g, g.mission.duration_ms);
    g1 = g;

    game_init(&g, 909u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    events_choose_day_order(&g, 0u);
    g.day_order_id = 8u; /* +25% опыта */
    g.order_day = g.day;
    g.order_pending = 0u;
    radar_start(&g, 0u, 0u, 5u);
    radar_advance(&g, g.mission.duration_ms);
    g2 = g;

    CHECK(g2.mission.xp_gained > g1.mission.xp_gained);

    /* Отступление: штраф уже применён, базовой награды нет. */
    game_init(&g, 203u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.day_order_id = WAH_DAY_ORDER_NONE;
    g.fighter.requisition = 100;
    radar_start(&g, 0u, 0u, 45u);
    radar_retreat(&g);
    CHECK(g.mission.status == WAH_MISSION_RETREAT);
    CHECK(g.mission.result_applied == 1u);
    CHECK(g.mission.xp_gained == 0u);
    CHECK(g.fighter.requisition == 80);
    CHECK(g.fighter.missions == 1u);
    CHECK(g.state == ST_RESULT);

    /* Босс: 5–10 ходов, исход ведёт в ST_RESULT или ST_RUBICON/ST_DEATH. */
    for (i = 0; i < 12; i++) {
        game_init(&g, 300u + (uint32_t)i, WAH_SKIN_BLOOD_ANGELS);
        g.state = ST_MAIN;
        g.selected_equipment = 0u;
        combat_boss_fight(&g, 0u, &out);
        CHECK(out.boss_id == 0u);
        CHECK(out.turns >= 5u && out.turns <= 10u);
        CHECK(out.damage_dealt > 0u);
        if (out.win) {
            CHECK(g.state == ST_RESULT);
            CHECK(g.fighter.requisition > 100);
            saw_win = 1;
        } else {
            CHECK(g.state == ST_RUBICON || g.state == ST_DEATH);
        }
    }
    CHECK(saw_win == 1);

    /* Слабый боец обязан проиграть Патриарху (нет урона на 100 HP за 10 ходов). */
    for (i = 0; i < 5; i++) {
        game_init(&g, 400u + (uint32_t)i, WAH_SKIN_BLOOD_ANGELS);
        g.state = ST_MAIN;
        g.fighter.stats.strength = 1;
        g.fighter.stats.endurance = 1;
        g.fighter.stats.will = 1;
        g.selected_equipment = 2u;
        combat_boss_fight(&g, 1u, &out);
        CHECK(out.boss_id == 1u);
        CHECK(out.turns >= 5u && out.turns <= 10u);
        CHECK(out.win == 0u);
        CHECK(g.state == ST_RUBICON || g.state == ST_DEATH);
        if (out.died) {
            CHECK(g.pending_death == 1u);
            CHECK(g.death_cause == WAH_DEATH_CAUSE_BOSS);
        } else {
            CHECK(out.heavy_injury == 1u);
            CHECK(g.fighter.pending_rubicon == 1u);
        }
    }

    /* Сильный боец побеждает Патриарха. */
    game_init(&g, 555u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.stats.strength = 99;
    g.fighter.stats.endurance = 99;
    g.fighter.stats.will = 99;
    g.selected_equipment = 2u;
    combat_boss_fight(&g, 1u, &out);
    CHECK(out.win == 1u);
    CHECK(out.turns >= 5u && out.turns <= 10u);
    CHECK(g.state == ST_RESULT);

    return 0;
}
