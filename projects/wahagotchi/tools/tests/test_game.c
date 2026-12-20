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
    int i;
    int fell = 0;
    int resisted = 0;

    /* Ремонт: AR +1 за 1 рекв., шаг 10 AR, до макс. AR */
    game_init(&g, 1u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.armor = 20u;
    CHECK(game_ritual_repair(&g) == 0);
    CHECK(g.marine.armor == 30u);
    CHECK(g.progress.requisitionPoints == 90u);
    CHECK(game_ritual_repair(&g) == 0);
    CHECK(g.marine.armor == 40u);
    CHECK(g.progress.requisitionPoints == 80u);
    CHECK(game_ritual_repair(&g) == -3); /* уже полна */
    g.marine.armor = 10u;
    g.progress.requisitionPoints = 3u;
    CHECK(game_ritual_repair(&g) == -2); /* не хватает реквизиции */
    CHECK(g.marine.armor == 10u);

    /* Инфопланшет техножреца (#4 index 3): −5% к цене ремонта */
    game_init(&g, 2u, 1000u);
    (void)wah_relic_unlock(&g.progress, 3u);
    g.progress.requisitionPoints = 100u;
    g.marine.armor = 20u;
    CHECK(game_ritual_repair(&g) == 0);
    CHECK(g.marine.armor == 30u);
    CHECK(g.progress.requisitionPoints == 91u); /* 10 − 5% = 9 */

    /* Апотекарион: HP +1 за 2 рекв., шаг 10 HP */
    game_init(&g, 3u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u;
    CHECK(game_ritual_apothecary(&g) == 0);
    CHECK(g.marine.hp == 50u);
    CHECK(g.progress.requisitionPoints == 80u);
    g.marine.hp = 100u;
    CHECK(game_ritual_apothecary(&g) == -3);
    g.marine.hp = 40u;
    g.progress.requisitionPoints = 5u;
    CHECK(game_ritual_apothecary(&g) == -2);

    /* Медальон Апотекария (#17 index 16): +10% к восстановлению */
    game_init(&g, 4u, 1000u);
    (void)wah_relic_unlock(&g.progress, 16u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u;
    CHECK(game_ritual_apothecary(&g) == 0);
    CHECK(g.marine.hp == 51u); /* 11 HP */
    CHECK(g.progress.requisitionPoints == 78u); /* 2 × 11 */

    /* Красная чаша: 20 рекв., TH −45, RG +6 (не ниже пола) */
    game_init(&g, 5u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 50u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice(&g) == 0);
    CHECK(g.progress.requisitionPoints == 80u);
    CHECK(g.marine.thirst == 5u);
    CHECK(g.marine.rage == 16u);
    game_init(&g, 6u, 1000u);
    g.progress.requisitionPoints = 19u;
    CHECK(game_ritual_chalice(&g) == -2);
    CHECK(g.marine.thirst == 15u);

    /* Чаша Сангвинарного жреца (#24 index 23): RG не растёт */
    game_init(&g, 7u, 1000u);
    (void)wah_relic_unlock(&g.progress, 23u);
    g.progress.requisitionPoints = 50u;
    g.marine.thirst = 50u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice(&g) == 0);
    CHECK(g.marine.thirst == 5u);
    CHECK(g.marine.rage == 10u);

    /* Красная чаша с RG 99 — активный бросок срыва (75% Рота Смерти) */
    for (i = 1; i <= 200; i++) {
        game_init(&g, (uint64_t)i * 65537u + 5u, 1000u);
        g.progress.requisitionPoints = 100u;
        g.marine.thirst = 50u;
        g.marine.rage = 99u;
        CHECK(game_ritual_chalice(&g) == 0);
        if (g.marine.rank == WAH_RANK_DEATH_COMPANY) {
            fell++;
        } else {
            CHECK(g.marine.hadBlackRage == 1u);
            CHECK(g.marine.rage == 80u);
            resisted++;
        }
    }
    CHECK(fell > 100);
    CHECK(resisted > 20);

    /* Искусство/Молитва: 0 рекв., таймер 15–30 мин */
    game_init(&g, 8u, 1000u);
    g.progress.requisitionPoints = 0u;
    g.marine.lastUpdateEpoch = 1000u;
    CHECK(game_ritual_art_start(&g, 1000u) == 0);
    CHECK(g.progress.requisitionPoints == 0u);
    CHECK(g.marine.actionEndEpoch - 1000u >= 900u);
    CHECK(g.marine.actionEndEpoch - 1000u <= 1800u);
    CHECK(game_ritual_art_start(&g, 1000u) == -4); /* уже идёт */

    /* Хроника Девятого легиона (#39 index 38): +25% к Ритуалу */
    game_init(&g, 9u, 0u);
    (void)wah_relic_unlock(&g.progress, 38u);
    g.marine.thirst = 80u;
    g.marine.rage = 30u;
    g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
    game_art_complete(&g);
    /* T-0071: 30 × 1.25 = 37 (floor), 15 × 1.25 = 18 */
    CHECK(g.marine.thirst == 43u);
    CHECK(g.marine.rage == 12u);

    /* Приказ дня: награда +40 XP и +15 рекв., «Зуб генокрада» +5% */
    game_init(&g, 10u, 0u);
    g.progress.requisitionPoints = 100u;
    CHECK(game_daily_assign(&g, 4u) == 0);
    CHECK(g.progress.dailyQuestType == 4u);
    CHECK(game_daily_claim(&g) == -2);
    game_daily_progress(&g, 1u);
    CHECK(game_daily_claim(&g) == 0);
    CHECK(g.progress.dayOrdersDone == 1u);
    CHECK(g.progress.requisitionPoints == 115u);
    CHECK(g.marine.xp == 40u);
    CHECK(game_daily_claim(&g) == -1);

    game_init(&g, 11u, 0u);
    (void)wah_relic_unlock(&g.progress, 9u); /* #10 +5% */
    g.progress.requisitionPoints = 0u;
    (void)game_daily_assign(&g, 2u);
    game_daily_progress(&g, 2u);
    CHECK(game_daily_claim(&g) == 0);
    CHECK(g.marine.xp == 42u);
    CHECK(g.progress.requisitionPoints == 15u);

    /* В 60x награда Приказа дня: XP ×5, реквизиция не умножается */
    game_init(&g, 12u, 0u);
    game_set_time_scale(&g, 60u, 0u);
    (void)game_daily_assign(&g, 1u);
    game_daily_progress(&g, 1u);
    CHECK(game_daily_claim(&g) == 0);
    CHECK(g.marine.xp == 200u);
    CHECK(g.progress.requisitionPoints == 15u);

    return 0;
}
