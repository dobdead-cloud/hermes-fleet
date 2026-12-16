#include <stdio.h>
#include <string.h>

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
    wah_fighter fv;
    wah_fighter *f;
    wah_rng rng;

    wah_rng_seed(&rng, 1u);
    wah_fighter_init(&fv, WAH_SKIN_BLOOD_ANGELS, &rng);
    CHECK(fv.stats.strength == 30 && fv.stats.agility == 30);
    CHECK(fv.stats.will == 30 && fv.stats.endurance == 30);
    CHECK(fv.name[0] != '\0');
    CHECK(strlen(fv.name) < WAH_NAME_MAX);

    /* Скины дают заявленные сдвиги. */
    wah_fighter_init(&fv, WAH_SKIN_FLESH_TEARERS, &rng);
    CHECK(fv.stats.strength == 35 && fv.stats.will == 25);
    wah_fighter_init(&fv, WAH_SKIN_ANGELS_VERMILLION, &rng);
    CHECK(fv.stats.will == 35 && fv.stats.endurance == 25);
    wah_fighter_init(&fv, WAH_SKIN_LAMENTERS, &rng);
    CHECK(fv.stats.endurance == 35 && fv.stats.agility == 25);

    /* Генератор имён: непустые, разные, из пула. */
    {
        int i;
        int distinct = 0;
        char first[WAH_NAME_MAX];
        char name[WAH_NAME_MAX];
        wah_rng_seed(&rng, 42u);
        wah_generate_name(first, &rng);
        CHECK(first[0] != '\0');
        for (i = 0; i < 50; i++) {
            wah_generate_name(name, &rng);
            CHECK(name[0] != '\0');
            CHECK(strlen(name) < WAH_NAME_MAX);
            if (strcmp(name, first) != 0) {
                distinct = 1;
            }
        }
        CHECK(distinct == 1);
    }

    /* Клэмп статов. */
    game_init(&g, 7u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->stats.strength = 98;
    CHECK(wah_model_add_stat(f, WAH_STAT_STRENGTH, 5) == 1);
    CHECK(f->stats.strength == 99);
    CHECK(wah_model_add_stat(f, WAH_STAT_STRENGTH, -200) == -99);
    CHECK(f->stats.strength == 0);
    CHECK(wah_model_add_stat(f, WAH_STAT_COUNT, 5) == 0);

    /* Кормить. */
    f->requisition = 100;
    f->care.satiety = 70;
    CHECK(game_action_feed(&g) == 0);
    CHECK(f->requisition == 90);
    CHECK(f->care.satiety == 95);
    f->requisition = 5;
    CHECK(game_action_feed(&g) == -1);

    /* Лечить. */
    game_init(&g, 8u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    (void)progression_add_injury(&g, WAH_INJURY_BURN, WAH_SEVERITY_LIGHT);
    CHECK(f->injury_count == 1u);
    CHECK(progression_heal_cost(f) == 20u);
    f->requisition = 100;
    {
        uint8_t sat = f->care.satiety;
        CHECK(game_action_heal(&g) == 0);
        CHECK(f->injury_count == 0u);
        CHECK(f->requisition == 80);
        CHECK(f->care.satiety > sat);
    }

    /* Искусство: -Жажда, -Ярость, +Традиция, 1 час тика. */
    game_init(&g, 9u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->curse.thirst = 50;
    f->curse.rage = 40;
    f->care.tradition = 50;
    {
        uint64_t t0 = g.tick;
        CHECK(game_action_art(&g) == 0);
        CHECK(g.tick == t0 + 60u);
        CHECK(f->curse.thirst <= 30u);
        CHECK(f->curse.rage <= 30u);
        CHECK(f->care.tradition >= 60u);
    }

    /* Красная чаша. */
    game_init(&g, 10u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->curse.rage = 50;
    f->care.tradition = 50;
    CHECK(game_action_chalice(&g) == 0);
    CHECK(f->curse.rage <= 25u);
    CHECK(f->care.tradition >= 58u);
    f->curse.rage = 90u;
    CHECK(game_action_chalice(&g) == -1); /* кулдаун: чаша не чаще раза в сутки */
    tick_advance(&g, WAH_CHALICE_COOLDOWN_MIN);
    CHECK(game_action_chalice(&g) == 0);
    CHECK(f->curse.rage <= 65u);

    /* Тренировка. */
    game_init(&g, 11u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->care.energy = 75;
    f->curse.thirst = 0;
    {
        uint8_t st0 = f->stats.strength;
        CHECK(game_action_train(&g, WAH_STAT_STRENGTH) == 0);
        CHECK(f->stats.strength == st0 + 1u);
        CHECK(f->curse.thirst >= 3u);
        CHECK(f->care.energy <= 60u);
    }
    CHECK(game_action_train(&g, 9u) == -3);

    /* Рота Смерти блокирует действия. */
    game_init(&g, 12u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->flag_black_rage = 1;
    f->care.energy = 100;
    CHECK(game_action_feed(&g) == -2);
    CHECK(game_action_heal(&g) == -2);
    CHECK(game_action_art(&g) == -2);
    CHECK(game_action_chalice(&g) == -2);
    CHECK(game_action_train(&g, WAH_STAT_WILL) == -2);

    return 0;
}
