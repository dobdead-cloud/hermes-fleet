#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "progression.h"
#include "save.h"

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

    /* Пороги уровней и смена рангов (T-0097: 35 уровней, ранги каждые 5) */
    game_init(&g, 1234u, 1000u);
    CHECK(g.marine.level == 1u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 149u);
    CHECK(g.marine.level == 1u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 1u); /* 150 */
    CHECK(g.marine.level == 2u && g.marine.rank == WAH_RANK_SCOUT);
    wah_progression_add_xp(&g, 700u); /* 850 → ур. 6 */
    CHECK(g.marine.level == 6u);
    CHECK(g.marine.rank == WAH_RANK_DEVASTATOR);
    /* T-0106: 100 + 2·(6−1) = 110, рефилл на новом уровне — полная шкала. */
    CHECK(g.marine.armor == 110u);
    CHECK(g.marine.xp == 850u);
    wah_progression_add_xp(&g, 1200u); /* 2050 → ур. 11 */
    CHECK(g.marine.level == 11u && g.marine.rank == WAH_RANK_STORMTROOPER);
    wah_progression_add_xp(&g, 1750u); /* 3800 → ур. 16 */
    CHECK(g.marine.level == 16u && g.marine.rank == WAH_RANK_TACTICAL);
    wah_progression_add_xp(&g, 5800u); /* 9600 → ур. 26 */
    CHECK(g.marine.level == 26u && g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(!wah_progression_guard_eligible(&g));

    /* 14200 XP (ур. 31) без условий: остаётся Терминатором, 31–35 */
    (void)g;
    game_init(&g, 1234u, 1000u);
    wah_progression_add_xp(&g, 14200u);
    CHECK(g.marine.level == 31u);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(!wah_progression_guard_eligible(&g));
    CHECK(wah_progression_guard_path_open(&g) == 1);
    /* T-0071: 2 реликвии IV без Пера — мало */
    (void)wah_relic_unlock(&g.progress, 30u);
    (void)wah_relic_unlock(&g.progress, 31u);
    wah_progression_update_rank(&g);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    /* 2-я реликвия IV с Пером (#33 index 32) → Гвардия */
    (void)wah_relic_unlock(&g.progress, 32u);
    wah_progression_update_rank(&g);
    CHECK(wah_relic_has(&g.progress, 32u));
    CHECK(wah_progression_guard_eligible(&g));
    CHECK(g.marine.rank == WAH_RANK_SANGUINARY_GUARD);
    CHECK(g.marine.level == 31u);

    /* Срыв (hadBlackRage) закрывает путь навсегда */
    game_init(&g, 99u, 0u);
    g.marine.hadBlackRage = 1u;
    wah_progression_add_xp(&g, 14400u);
    CHECK(wah_progression_guard_path_open(&g) == 0);
    CHECK(!wah_progression_guard_eligible(&g));
    (void)wah_relic_unlock(&g.progress, 30u);
    (void)wah_relic_unlock(&g.progress, 31u);
    (void)wah_relic_unlock(&g.progress, 32u);
    wah_progression_update_rank(&g);
    CHECK(g.marine.rank == WAH_RANK_TERMINATOR);
    CHECK(g.marine.level == 31u);

    /* XP: «УСКОРЕНИЕ ×5» (timeScale 5) → ×5; бонус реликвий */
    game_init(&g, 5u, 0u);
    CHECK(wah_progression_award_xp(&g, 10u) == 10u);
    CHECK(g.marine.xp == 10u);
    game_set_time_scale(&g, 5u, 100u);
    CHECK(g.progress.timeScale == 5u);
    CHECK(g.marine.lastUpdateEpoch == 100u);
    CHECK(wah_progression_award_xp(&g, 10u) == 50u);
    CHECK(g.marine.xp == 60u);
    (void)wah_relic_unlock(&g.progress, 0u); /* #1 +3% XP (T-0121) */
    CHECK(wah_progression_award_xp(&g, 10u) == 52u); /* 50 × 1.03, округл. вверх */
    CHECK(g.marine.xp == 112u);

    /* T-0072: Рота Смерти — ремонт/Апотекарион (+50% цена), Чаша/Молитва закрыты */
    game_init(&g, 6u, 0u);
    g.marine.level = 5u;
    g.marine.xp = 300u;
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.rage = 100u;
    g.marine.hp = 50u;
    g.marine.armor = 0u;
    g.progress.requisitionPoints = 100u;
    CHECK(game_ritual_repair(&g, 0u) == 0);
    CHECK(g.marine.armor > 0u);
    CHECK(g.progress.requisitionPoints == 89u); /* T-0116: 10 AR = 11 рекв. */
    CHECK(game_ritual_apothecary(&g, 0u) == 0);
    CHECK(g.marine.hp == 60u);
    CHECK(g.progress.requisitionPoints == 73u); /* T-0116: 11 × 1.5 = 16 */
    CHECK(game_ritual_chalice(&g, 0u) == -1);
    CHECK(game_ritual_art_start(&g, 0u) == -1);
    wah_progression_add_xp(&g, 5005u);
    CHECK(g.marine.level == 5u);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.marine.xp == 300u);
    CHECK(g.marine.dcXpRemainder == 5u);
    CHECK(g.progress.requisitionPoints == 573u); /* 500 + 73; 5 XP в остаток */

    /* T-0072: в Роте Смерти нет лимита 3 выхода — только HP<=0 */
    game_init(&g, 7u, 0u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 5u;
    g.marine.rage = 100u;
    g.marine.hp = 37u;
    strncpy(g.marine.name, "Брат Тест", WAH_NAME_MAX - 1);
    wah_progression_dc_survived_sortie(&g);
    wah_progression_dc_survived_sortie(&g);
    wah_progression_dc_survived_sortie(&g);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.marine.dcSortiesSurvived == 3u);
    CHECK(g.newRecruit == 0u);
    g.marine.hp = 0u;
    CHECK(wah_progression_handle_zero_hp(&g) == 2);
    CHECK(g.newRecruit == 1u);
    CHECK(g.marine.rank == WAH_RANK_SCOUT);
    CHECK(g.memorialCount == 1u);
    CHECK(g.memorial[0].cause == WAH_DEATH_DEATH_COMPANY);
    CHECK(g.memorial[0].dcSortiesSurvived == 3u);

    /* Дредноут: гарантия Саркофага (#37 index 36), подтип по RG */
    game_init(&g, 9u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_TERMINATOR;
    g.marine.level = 15u;
    g.marine.hp = 0u;
    g.marine.rage = 60u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO);
    CHECK(g.marine.hp == 220u);
    CHECK(g.marine.armor == 140u);
    /* T-0108: Апотекарион Дредноуту недоступен (−5), ремонт брони — доступен. */
    g.marine.hp = 100u;
    g.marine.armor = 0u;
    g.progress.requisitionPoints = 100u;
    CHECK(game_ritual_apothecary_choice(&g, 0u, 10) == -5);
    CHECK(g.marine.hp == 100u && g.progress.requisitionPoints == 100u);
    CHECK(game_ritual_apothecary_max_choice(&g) == 0);
    CHECK(game_ritual_repair_max_choice(&g) == 140); /* T-0116: недостающее AR 140 */
    CHECK(game_ritual_repair_choice(&g, 0u, 10) == 0);
    CHECK(g.marine.armor == 10u && g.progress.requisitionPoints == 89u);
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
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO); /* T-0079: первый саркофаг всегда Фуриозо */

    /* Дредноут со Скаута: даже на 1-й ступени бросок HP=0 идёт в спасение */
    game_init(&g, 12u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u); /* Саркофаг Фуриозо — 100% */
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    g.marine.hp = 0u;
    g.marine.rage = 60u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO);
    CHECK(g.marine.hp == 220u && g.marine.armor == 140u);

    game_init(&g, 13u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    g.marine.hp = 0u;
    g.marine.rage = 10u;
    CHECK(wah_progression_handle_zero_hp(&g) == 1);
    CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO); /* T-0079: первый саркофаг всегда Фуриозо */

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


    /* T-0071: вес Пера (idx 32) в пуле IV тира ×2 против обычной реликвии */
    {
        int k;
        int feather = 0;
        for (k = 1; k <= 400; k++) {
            uint8_t j;
            game_init(&g, (uint64_t)k * 37u + 11u, 0u);
            g.marine.level = 20u;
            for (j = 30u; j < 40u; j++) {
                if (j != 30u && j != 32u) {
                    (void)wah_relic_unlock(&g.progress, j);
                }
            }
            if (wah_progression_grant_relic_tier(&g, 4u) == 32) {
                feather++;
            }
        }
        CHECK(feather > 180 && feather < 320); /* ожидание ~267 из 400 (2/3) */
    }

    /* T-0106: рост maxHP/maxAR с уровнем и полный рефилл на новом уровне */
    {
        wah_progress p0;
        wah_marine m0;
        wah_rng rng0;
        uint8_t buf[2048];
        int lv;
        size_t n;

        wah_progress_init(&p0);
        wah_rng_seed(&rng0, 7u);
        wah_marine_init_scout(&m0, &p0, &rng0);
        m0.rank = WAH_RANK_DEVASTATOR;
        m0.level = 1u;
        CHECK(wah_max_hp(&p0, &m0) == 100u && wah_max_armor(&p0, &m0) == 100u);
        m0.level = 6u;
        CHECK(wah_max_hp(&p0, &m0) == 110u && wah_max_armor(&p0, &m0) == 110u);
        m0.level = 35u;
        CHECK(wah_max_hp(&p0, &m0) == 168u && wah_max_armor(&p0, &m0) == 168u);
        for (lv = 1; lv <= 35; lv++) {
            m0.level = (uint8_t)lv;
            CHECK(wah_max_hp(&p0, &m0) == (uint16_t)(100 + 2 * (lv - 1)));
            CHECK(wah_max_armor(&p0, &m0) == (uint16_t)(100 + 2 * (lv - 1)));
        }
        /* Скаут: база 40 + 2·(ур−1) */
        m0.rank = WAH_RANK_SCOUT;
        m0.level = 1u;
        CHECK(wah_max_armor(&p0, &m0) == 40u);
        m0.level = 5u;
        CHECK(wah_max_armor(&p0, &m0) == 48u);
        /* Дредноуты — фиксированные HP/AR, без роста */
        m0.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        m0.level = 20u;
        CHECK(wah_max_hp(&p0, &m0) == WAH_DREAD_FUR_HP);
        CHECK(wah_max_armor(&p0, &m0) == WAH_DREAD_FUR_AR);
        m0.rank = WAH_RANK_DREADNOUGHT_LIB;
        CHECK(wah_max_hp(&p0, &m0) == WAH_DREAD_LIB_HP);
        CHECK(wah_max_armor(&p0, &m0) == WAH_DREAD_LIB_AR);

        /* Рефилл при левелапе и сейв/лоад (T-0106) */
        game_init(&g, 77u, 0u);
        g.marine.rank = WAH_RANK_DEVASTATOR;
        g.marine.level = 5u;
        g.marine.xp = 650u;
        g.marine.hp = 30u;
        g.marine.armor = 10u;
        wah_progression_add_xp(&g, 200u); /* 850 → ур.6 */
        CHECK(g.marine.level == 6u);
        CHECK(g.marine.hp == 110u && g.marine.armor == 110u);
        /* Без нового уровня — HP/AR не трогаются */
        g.marine.hp = 50u;
        g.marine.armor = 20u;
        wah_progression_add_xp(&g, 10u);
        CHECK(g.marine.level == 6u && g.marine.hp == 50u && g.marine.armor == 20u);
        /* Сейв/лоад: уровень и макс сохраняются, рефилла при загрузке нет */
        n = save_serialize(&g, buf, sizeof(buf));
        CHECK(n > 0u);
        CHECK(save_deserialize(&g2, buf, n) == 0);
        CHECK(g2.marine.level == 6u && g2.marine.hp == 50u && g2.marine.armor == 20u);
        CHECK(wah_max_hp(&g2.progress, &g2.marine) == 110u);
        CHECK(wah_max_armor(&g2.progress, &g2.marine) == 110u);
        /* Ещё один левелап после загрузки — снова полный максимум */
        wah_progression_add_xp(&g2, 200u); /* 1060 → ур.7 */
        CHECK(g2.marine.level == 7u && g2.marine.hp == 112u && g2.marine.armor == 112u);
    }

    return 0;
}
