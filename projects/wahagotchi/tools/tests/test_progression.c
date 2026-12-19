#include <stdio.h>
#include <string.h>

#include "content.h"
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
    wah_game g2;
    int i;
    int saved_yes = 0;
    int saved_no = 0;

    /* Пороги уровней и смена рангов */
    game_init(&g, 1234u, 1000u);
    CHECK(g.marine.level == 1u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 124u);
    CHECK(g.marine.level == 1u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 1u); /* 125 */
    CHECK(g.marine.level == 2u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 125u); /* 250 */
    CHECK(g.marine.level == 3u);
    CHECK(g.marine.rank == WAH_RANK_DEVASTATOR);
    CHECK(g.marine.armor == 100u);
    CHECK(g.marine.xp == 250u);
    wah_progression_add_xp(&g, 850u); /* 1100 */
    CHECK(g.marine.level == 6u && g.marine.rank == WAH_RANK_STORMTROOPER);
    wah_progression_add_xp(&g, 1500u); /* 2600 */
    CHECK(g.marine.level == 9u && g.marine.rank == WAH_RANK_TACTICAL);
    wah_progression_add_xp(&g, 5400u); /* 8000 */
    CHECK(g.marine.level == 15u && g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(!wah_progression_guard_eligible(&g));

    /* 12500 XP без условий: остаётся Терминатором, 18–20 */
    (void)g;
    game_init(&g, 1234u, 1000u);
    wah_progression_add_xp(&g, 12500u);
    CHECK(g.marine.level == 18u);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(!wah_progression_guard_eligible(&g));
    CHECK(wah_progression_guard_path_open(&g) == 1);
    /* 2 реликвии IV — мало */
    (void)wah_relic_unlock(&g.progress, 30u);
    (void)wah_relic_unlock(&g.progress, 31u);
    wah_progression_update_rank(&g);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    /* 3-я, но без Пера (#33) — мало */
    (void)wah_relic_unlock(&g.progress, 33u);
    wah_progression_update_rank(&g);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(!wah_progression_guard_eligible(&g));
    /* Перо (#33 index 32) → Гвардия */
    wah_progression_add_relic(&g, 32u);
    CHECK(wah_relic_has(&g.progress, 32u));
    CHECK(wah_progression_guard_eligible(&g));
    CHECK(g.marine.rank == WAH_RANK_SANGUINARY_GUARD);
    CHECK(g.marine.level == 18u);

    /* Срыв (hadBlackRage) закрывает путь навсегда */
    game_init(&g, 99u, 0u);
    g.marine.hadBlackRage = 1u;
    wah_progression_add_xp(&g, 12600u);
    CHECK(wah_progression_guard_path_open(&g) == 0);
    CHECK(!wah_progression_guard_eligible(&g));
    (void)wah_relic_unlock(&g.progress, 30u);
    (void)wah_relic_unlock(&g.progress, 31u);
    (void)wah_relic_unlock(&g.progress, 32u);
    wah_progression_update_rank(&g);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(g.marine.level == 18u);

    /* XP: timeScale 60 → ×5; бонус реликвий */
    game_init(&g, 5u, 0u);
    CHECK(wah_progression_award_xp(&g, 10u) == 10u);
    CHECK(g.marine.xp == 10u);
    game_set_time_scale(&g, 60u, 100u);
    CHECK(g.progress.timeScale == 60u);
    CHECK(g.marine.lastUpdateEpoch == 100u);
    CHECK(wah_progression_award_xp(&g, 10u) == 50u);
    CHECK(g.marine.xp == 60u);
    (void)wah_relic_unlock(&g.progress, 0u); /* #1 +2% XP */
    CHECK(wah_progression_award_xp(&g, 10u) == 51u);
    CHECK(g.marine.xp == 111u);

    /* Рота Смерти: лечение/ранг/уровень заблокированы */
    game_init(&g, 6u, 0u);
    g.marine.level = 5u;
    g.marine.xp = 300u;
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.deathCompanyRuns = 3u;
    g.marine.hp = 50u;
    g.progress.requisitionPoints = 100u;
    CHECK(game_ritual_repair(&g) == -1);
    CHECK(game_ritual_apothecary(&g) == -1);
    CHECK(game_ritual_chalice(&g) == -1);
    CHECK(game_ritual_art_start(&g, 0u) == -1);
    wah_progression_add_xp(&g, 5000u);
    CHECK(g.marine.level == 5u);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.marine.xp == 5300u);
    CHECK(g.marine.hp == 50u);
    CHECK(g.progress.requisitionPoints == 100u);

    /* Рота Смерти: 3 завершённые вылазки → героическая гибель и Мемориал */
    game_init(&g, 7u, 0u);
    (void)wah_relic_unlock(&g.progress, 5u);
    g.progress.requisitionPoints = 77u;
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 5u;
    g.marine.deathCompanyRuns = 3u;
    strncpy(g.marine.name, "Брат Тест", WAH_NAME_MAX - 1);
    CHECK(wah_progression_dc_complete_run(&g) == 0);
    CHECK(g.marine.deathCompanyRuns == 2u);
    CHECK(wah_progression_dc_complete_run(&g) == 0);
    CHECK(g.marine.deathCompanyRuns == 1u);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(wah_progression_dc_complete_run(&g) == 1);
    CHECK(g.newRecruit == 1u);
    CHECK(g.marine.rank == WAH_RANK_SCOUT);
    CHECK(g.marine.level == 1u);
    CHECK(g.marine.xp == 0u);
    CHECK(g.memorialCount == 1u);
    CHECK(g.progress.deadMarinesCount == 1u);
    CHECK(strcmp(g.memorial[0].name, "Брат Тест") == 0);
    CHECK(wah_relic_has(&g.progress, 5u));
    CHECK(g.progress.requisitionPoints == 77u);
    CHECK(wah_achievement_has(&g.progress, 9u)); /* Клятва Роты Смерти */

    /* Смерть на низком ранге: Мемориал → новый Скаут, прогресс сохранён.
     * С 2026-12-19 Дредноут возможен с любой ступени (75%), поэтому ищем
     * сид, на котором бросок не спас: так проверяем именно ветку смерти. */
    {
        uint64_t death_seed = 0u;
        uint64_t s;
        for (s = 1u; s <= 500u; s++) {
            game_init(&g2, s, 0u);
            g2.marine.rank = WAH_RANK_STORMTROOPER;
            g2.marine.level = 6u;
            g2.marine.hp = 0u;
            if (wah_progression_handle_zero_hp(&g2) == 2) {
                death_seed = s;
                break;
            }
        }
        CHECK(death_seed != 0u);
        game_init(&g, death_seed, 0u);
    }
    (void)wah_relic_unlock(&g.progress, 12u);
    g.progress.requisitionPoints = 55u;
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.xp = 1200u;
    g.marine.hp = 0u;
    strncpy(g.marine.name, "Брат Павший", WAH_NAME_MAX - 1);
    CHECK(wah_progression_handle_zero_hp(&g) == 2);
    CHECK(g.newRecruit == 1u);
    CHECK(g.memorialCount == 1u);
    CHECK(g.progress.deadMarinesCount == 1u);
    CHECK(strcmp(g.memorial[0].name, "Брат Павший") == 0);
    CHECK(g.marine.rank == WAH_RANK_SCOUT);
    CHECK(g.marine.level == 1u);
    CHECK(g.marine.xp == 0u);
    CHECK(g.marine.hp == 100u);
    CHECK(g.marine.armor == 50u); /* 40 + 10 (#13 Наплечник Крыла Смерти) */
    CHECK(wah_relic_has(&g.progress, 12u));
    CHECK(g.progress.requisitionPoints == 55u);
    CHECK(strcmp(g.marine.name, "Брат Павший") != 0);

    /* Дредноут: гарантия Саркофага (#37 index 36), подтип по RG */
    game_init(&g, 9u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_TERMINATOR;
    g.marine.level = 15u;
    g.marine.hp = 0u;
    g.marine.rage = 60u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO);
    CHECK(g.marine.hp == 100u);
    CHECK(g.marine.armor == 100u);
    CHECK(g.newRecruit == 0u);
    CHECK(wah_achievement_has(&g.progress, 8u)); /* Даже после смерти… */
    /* Второго спасения нет */
    g.marine.hp = 0u;
    CHECK(wah_progression_handle_zero_hp(&g) == 2);
    CHECK(g.newRecruit == 1u);
    CHECK(g.progress.deadMarinesCount == 1u);

    game_init(&g, 10u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_SANGUINARY_GUARD;
    g.marine.level = 18u;
    g.marine.hp = 0u;
    g.marine.rage = 10u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_LIB);

    /* Дредноут со Скаута: даже на 1-й ступени бросок HP=0 идёт в спасение */
    game_init(&g, 12u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u); /* Саркофаг Фуриозо — 100% */
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    g.marine.hp = 0u;
    g.marine.rage = 60u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO);
    CHECK(g.marine.hp == 100u && g.marine.armor == 100u);

    game_init(&g, 13u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    g.marine.hp = 0u;
    g.marine.rage = 10u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_LIB);

    /* Базовый шанс спасения 75%: без реликвий в 400 бросках большинство спасается */
    for (i = 1; i <= 400; i++) {
        game_init(&g2, (uint64_t)i * 2654435761u, 0u);
        g2.marine.rank = WAH_RANK_SCOUT;
        g2.marine.level = 1u;
        g2.marine.hp = 0u;
        if (wah_progression_handle_zero_hp(&g2) == 1) {
            saved_yes++;
        } else {
            saved_no++;
        }
    }
    CHECK(saved_yes > 240);
    CHECK(saved_yes < 360);
    CHECK(saved_no > 40);
    CHECK(saved_no < 160);

    /* Череп Литониуса (#22 index 21) добавляет +15% к шансу */
    game_init(&g, 11u, 0u);
    (void)wah_relic_unlock(&g.progress, 21u);
    CHECK(wah_relic_param_sum(&g.progress, WCH_RP_DREAD_SAVE_BONUS_PCT) == 15);

    return 0;
}
