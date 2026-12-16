#include <stdio.h>

#include "curse.h"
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
    int i;

    game_init(&g, 1u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    curse_add_thirst(&g, 500);
    curse_add_rage(&g, 500);
    CHECK(g.fighter.curse.thirst == 100u);
    CHECK(g.fighter.curse.rage == 100u);
    curse_add_thirst(&g, -500);
    curse_add_rage(&g, -500);
    CHECK(g.fighter.curse.thirst == 0u);
    CHECK(g.fighter.curse.rage == 0u);

    /* Вход в Роту Смерти: счётчик 3..5, скрыт от игрока (в модели есть, в CLI нет). */
    for (i = 0; i < 30; i++) {
        game_init(&g, 100u + (uint32_t)i, WAH_SKIN_BLOOD_ANGELS);
        g.state = ST_MAIN;
        g.fighter.curse.rage = 100;
        CHECK(curse_check_death_company(&g) == 1);
        CHECK(g.fighter.flag_black_rage == 1u);
        CHECK(g.fighter.dc_raids_total >= 3u && g.fighter.dc_raids_total <= 5u);
        CHECK(g.fighter.dc_raids_used == 0u);
        CHECK(curse_check_death_company(&g) == 0);
    }

    /* Гарантированная гибель ровно на N-й вылазке (N = скрытый счётчик). */
    game_init(&g, 55u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.curse.rage = 100;
    CHECK(curse_check_death_company(&g) == 1);
    {
        uint8_t total = g.fighter.dc_raids_total;
        for (i = 1; i < (int)total; i++) {
            CHECK(curse_mission_finished(&g) == 0);
            CHECK(g.pending_death == 0u);
        }
        CHECK(curse_mission_finished(&g) == 1);
        CHECK(g.pending_death == 1u);
        CHECK(g.death_cause == WAH_DEATH_CAUSE_BLACK_RAGE);
        CHECK(g.state == ST_DEATH);
    }

    /* Голод → Жажда → Ярость на тике. */
    game_init(&g, 77u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.care.satiety = 0;
    g.fighter.curse.thirst = 90;
    g.fighter.curse.rage = 95;
    g.tick = 30;
    curse_tick(&g);
    CHECK(g.fighter.curse.thirst == 91u);
    CHECK(g.fighter.curse.rage == 96u);
    g.fighter.curse.rage = 100;
    curse_tick(&g);
    CHECK(g.fighter.flag_black_rage == 1u);

    /* Тяжёлая травма добавляет Ярость; 2 тяжёлых — Рубикон. */
    game_init(&g, 88u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.curse.rage = 0;
    (void)progression_add_injury(&g, WAH_INJURY_BURN, WAH_SEVERITY_HEAVY);
    CHECK(g.fighter.curse.rage >= 15u);
    CHECK(g.fighter.pending_rubicon == 0u);
    (void)progression_add_injury(&g, WAH_INJURY_TBI, WAH_SEVERITY_LIGHT);
    CHECK(g.fighter.pending_rubicon == 0u);
    (void)progression_add_injury(&g, WAH_INJURY_LOST_LIMB, WAH_SEVERITY_HEAVY);
    CHECK(g.fighter.pending_rubicon == 1u);
    CHECK(wah_model_heavy_injury_count(&g.fighter) == 2u);

    return 0;
}
