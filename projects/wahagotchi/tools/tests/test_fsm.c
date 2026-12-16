#include <stdio.h>

#include "game.h"
#include "progression.h"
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
    uint8_t s;
    uint16_t mask;
    uint16_t expected;
    uint64_t t0;

    /* Все состояния машины состояний §7 имеют имя. */
    for (s = 0; s < ST_COUNT; s++) {
        CHECK(fsm_state_name(s)[0] != '\0');
        if (s < WAH_MENU_COUNT) {
            CHECK(fsm_menu_item_name(s)[0] != '\0');
        }
    }
    CHECK(ST_COUNT >= 17u);

    /* ST_BOOT: нет сейва -> новый боец; идёт зачистка -> радар. */
    game_init(&g, 101u, WAH_SKIN_BLOOD_ANGELS);
    fsm_boot(&g, 0);
    CHECK(g.state == ST_NEW_RECRUIT);
    fsm_boot(&g, 1);
    CHECK(g.state == ST_MAIN);
    fsm_set_state(&g, ST_RADAR);
    radar_start(&g, 0u, 0u, 5u);
    fsm_boot(&g, 1);
    CHECK(g.state == ST_RADAR);

    /* ST_ORDER как модалка при невыданном приказе. */
    game_init(&g, 102u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    CHECK(g.order_pending == 1u);
    fsm_to_main(&g);
    CHECK(g.state == ST_ORDER);
    CHECK(events_choose_day_order(&g, 0u) == 0);
    fsm_to_main(&g);
    CHECK(g.state == ST_MAIN);

    /* Меню: обычный режим. */
    fsm_open_menu(&g);
    CHECK(g.state == ST_MENU);
    mask = fsm_menu_visible_mask(&g);
    CHECK((mask & (uint16_t)(1u << WAH_MENU_MISSION)) != 0u);
    CHECK((mask & (uint16_t)(1u << WAH_MENU_BACK)) != 0u);
    CHECK((mask & (uint16_t)(1u << WAH_MENU_ORDER)) == 0u); /* приказ на сегодня уже выдан */
    CHECK(fsm_menu_visible_count(&g) == 11u);
    CHECK(fsm_menu_item_at(&g, 0u) == WAH_MENU_MISSION);
    {
        uint8_t first = fsm_menu_current_item(&g);
        (void)fsm_menu_move(&g, 1);
        CHECK(fsm_menu_current_item(&g) != first);
        (void)fsm_menu_move(&g, -1);
        CHECK(fsm_menu_current_item(&g) == first);
    }

    /* Рота Смерти: меню урезано до Зачистки, Реликвария, Хроники, Настроек, Назад. */
    g.fighter.flag_black_rage = 1u;
    expected = (uint16_t)((1u << WAH_MENU_MISSION) | (1u << WAH_MENU_RELIQUARY) |
                          (1u << WAH_MENU_CHRONICLE) | (1u << WAH_MENU_SETTINGS) |
                          (1u << WAH_MENU_BACK));
    CHECK(fsm_menu_visible_mask(&g) == expected);
    CHECK(fsm_menu_visible_count(&g) == 5u);
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_FEED));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_HEAL));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_ART));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_CHALICE));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_TRAIN));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_ORDER));
    CHECK(!fsm_menu_is_visible(&g, WAH_MENU_UNIT_CARD));
    CHECK(fsm_menu_current_item(&g) == WAH_MENU_MISSION);
    fsm_enter_order(&g); /* в Роте Смерти приказ не открывается */
    CHECK(g.state == ST_MENU);
    (void)fsm_menu_move(&g, -1);
    CHECK(fsm_menu_current_item(&g) == WAH_MENU_BACK);

    /* Полный путь: меню -> подэкран -> брифинг -> радар -> дозор -> отступление -> результат -> главный. */
    game_init(&g, 103u, WAH_SKIN_BLOOD_ANGELS);
    events_choose_day_order(&g, 0u);
    g.state = ST_MAIN;
    CHECK(g.order_pending == 0u);
    fsm_open_menu(&g);
    CHECK(g.state == ST_MENU);
    fsm_enter_sub(&g);
    CHECK(g.state == ST_SUB);
    fsm_enter_mission_brief(&g, 0u, 0u, 5u);
    CHECK(g.state == ST_MISSION_BRIEF);
    CHECK(fsm_launch_mission(&g) == 0);
    CHECK(g.state == ST_RADAR);
    CHECK(g.mission.status == WAH_MISSION_ACTIVE);
    fsm_radar_advance(&g, g.mission.next_blip_at_ms);
    CHECK(g.mission.blip_active == 1u);
    CHECK(fsm_radar_dozor(&g) == 1);
    fsm_radar_retreat(&g);
    CHECK(g.mission.status == WAH_MISSION_RETREAT);
    CHECK(g.state == ST_RESULT);
    fsm_result_ack(&g);
    CHECK(g.state == ST_MAIN);

    /* Засада: ST_AMBUSH -> назад в радар, либо Рубикон/смерть. */
    game_init(&g, 104u, WAH_SKIN_BLOOD_ANGELS);
    events_choose_day_order(&g, 0u);
    g.state = ST_MAIN;
    radar_start(&g, 0u, 0u, 5u);
    g.mission.ambush_pending = 1u;
    g.state = ST_AMBUSH;
    fsm_ambush_ack(&g);
    CHECK(g.mission.ambush_pending == 0u);
    CHECK(g.state == ST_RADAR);
    g.state = ST_AMBUSH;
    g.fighter.pending_rubicon = 1u;
    fsm_ambush_ack(&g);
    CHECK(g.state == ST_RUBICON);
    g.fighter.pending_rubicon = 0u;
    g.state = ST_AMBUSH;
    g.pending_death = 1u;
    fsm_ambush_ack(&g);
    CHECK(g.state == ST_DEATH);

    /* ST_DEATH -> ST_MEMORIAL -> ST_NEW_RECRUIT -> ST_MAIN (наследник). */
    game_init(&g, 105u, WAH_SKIN_BLOOD_ANGELS);
    events_choose_day_order(&g, 0u);
    g.state = ST_MAIN;
    progression_die(&g, WAH_DEATH_CAUSE_MISSION);
    CHECK(g.state == ST_DEATH);
    fsm_death_ack(&g);
    CHECK(g.state == ST_MEMORIAL);
    fsm_memorial_successor(&g);
    CHECK(g.state == ST_NEW_RECRUIT);
    fsm_confirm_recruit(&g, WAH_SKIN_LAMENTERS);
    CHECK(g.state == ST_MAIN);
    CHECK(g.pending_death == 0u);
    CHECK(g.fighter.skin == WAH_SKIN_LAMENTERS);

    /* ST_SLEEP: тик стоит, пробуждение возвращает в ST_MAIN. */
    game_init(&g, 106u, WAH_SKIN_BLOOD_ANGELS);
    events_choose_day_order(&g, 0u);
    g.state = ST_MAIN;
    fsm_sleep(&g);
    CHECK(g.state == ST_SLEEP);
    t0 = g.tick;
    tick_advance(&g, 100u);
    CHECK(g.tick == t0);
    fsm_wake(&g);
    CHECK(g.state == ST_MAIN);

    /* Очередь модалок: FIFO, максимум 3. */
    game_init(&g, 107u, WAH_SKIN_BLOOD_ANGELS);
    CHECK(fsm_push_modal(&g, ST_CARD) == 0);
    CHECK(fsm_push_modal(&g, ST_ORDER) == 0);
    CHECK(fsm_push_modal(&g, ST_CARD) == 0);
    CHECK(fsm_push_modal(&g, ST_ORDER) == -1);
    CHECK(fsm_pop_modal(&g) == ST_CARD);
    CHECK(fsm_pop_modal(&g) == ST_ORDER);
    CHECK(fsm_pop_modal(&g) == ST_CARD);
    CHECK(fsm_pop_modal(&g) == 0);

    return 0;
}
