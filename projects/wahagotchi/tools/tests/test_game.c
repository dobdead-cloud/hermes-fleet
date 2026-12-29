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

    /* T-0116: Ремонт: цена 10 рекв. + 1 за каждые 10 AR (10 AR = 11 рекв.) */
    game_init(&g, 1u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.armor = 20u;
    CHECK(game_ritual_repair(&g, 1000u) == 0);
    CHECK(g.marine.armor == 30u);
    CHECK(g.progress.requisitionPoints == 89u);
    /* T-0103: кулдаун отменён — второй ремонт можно сразу. */
    CHECK(game_ritual_cooldown_left(&g, 0, 1000u) == 0u);
    CHECK(game_ritual_repair(&g, 1000u) == 0);
    CHECK(g.marine.armor == 40u);
    CHECK(g.progress.requisitionPoints == 78u);
    CHECK(game_ritual_repair(&g, 1300u) == -3); /* уже полна */
    g.marine.armor = 10u;
    g.progress.requisitionPoints = 3u;
    CHECK(game_ritual_repair(&g, 1300u) == -2); /* не хватает реквизиции */
    CHECK(g.marine.armor == 10u);

    /* T-0127: Инфопланшет техножреца (#4 index 3) — −15% к времени ремонта;
     * скидки на цену нет (11 рекв. за 10 AR). */
    game_init(&g, 2u, 1000u);
    (void)wah_relic_unlock(&g.progress, 3u);
    g.progress.requisitionPoints = 100u;
    g.marine.armor = 20u;
    CHECK(game_ritual_repair_sec(&g, 10) == 51u); /* 60 − 15% */
    CHECK(game_ritual_repair(&g, 1000u) == 0);
    CHECK(g.marine.armor == 30u);
    CHECK(g.progress.requisitionPoints == 89u); /* 11, без скидки */

    /* T-0116: Апотекарион: 10 рекв. + 1 за каждые 10 HP (10 HP = 11 рекв.) */
    game_init(&g, 3u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u;
    CHECK(game_ritual_apothecary(&g, 1000u) == 0);
    CHECK(g.marine.hp == 50u);
    CHECK(g.progress.requisitionPoints == 89u);
    /* T-0103: кулдаун отменён — лечение можно начинать сразу. */
    CHECK(game_ritual_cooldown_left(&g, 1, 1000u) == 0u);
    CHECK(game_ritual_apothecary(&g, 1000u) == 0);
    CHECK(g.marine.hp == 60u);
    CHECK(g.progress.requisitionPoints == 78u);
    g.marine.hp = 100u;
    CHECK(game_ritual_apothecary(&g, 1000u) == -3);
    g.marine.hp = 40u;
    g.progress.requisitionPoints = 5u;
    CHECK(game_ritual_apothecary(&g, 1000u) == -2);

    /* T-0121: Медальон Апотекария (#17 index 16) — теперь шанс эвакуации при
     * 0 HP; объём лечения без бонуса (10 HP → 10 HP). */
    game_init(&g, 4u, 1000u);
    (void)wah_relic_unlock(&g.progress, 16u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u;
    CHECK(game_ritual_apothecary(&g, 1000u) == 0);
    CHECK(g.marine.hp == 50u); /* 10 HP, без бонуса */
    CHECK(g.progress.requisitionPoints == 89u); /* T-0116: 10 HP = 11 рекв. */

    /* T-0102/T-0103: Апотекарион — выбор HP шагом 10, время 60 с × (HP/10),
     * потолок 3600 с, кулдауна после нет. */
    game_init(&g, 6u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u; /* недостаёт 60 */
    CHECK(game_ritual_apothecary_max_choice(&g) == 60); /* T-0116: до недостающего HP */
    CHECK(game_ritual_apothecary_sec(NULL, 10) == 60u);
    CHECK(game_ritual_apothecary_sec(NULL, 30) == 180u);
    CHECK(game_ritual_apothecary_sec(NULL, 50) == 300u);
    CHECK(game_ritual_apothecary_sec(NULL, 600) == 3600u);
    CHECK(game_ritual_apothecary_sec(NULL, 1000) == 3600u); /* потолок 1 час */
    CHECK(game_ritual_apothecary_heal(&g, 30) == 30);
    CHECK(game_ritual_apothecary_cost(&g, 30) == 13); /* 10 + 3 */
    CHECK(game_ritual_apothecary_choice(&g, 1000u, 30) == 0);
    CHECK(g.marine.hp == 70u);
    CHECK(g.progress.requisitionPoints == 87u);
    CHECK(game_ritual_cooldown_left(&g, 1, 1000u) == 0u);
    CHECK(game_ritual_apothecary_choice(&g, 1000u, 20) == 0); /* сразу ещё 20 */
    CHECK(g.marine.hp == 90u);
    CHECK(g.progress.requisitionPoints == 75u); /* 87 − 12 */

    /* T-0103: Ремонт — выбор объёма AR шагом 10, 60 с за 10 AR, потолок 3600. */
    game_init(&g, 9u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.armor = 10u; /* недостаёт 30 (скаут: макс. броня 40) */
    CHECK(game_ritual_repair_max_choice(&g) == 30);
    CHECK(game_ritual_repair_sec(NULL, 10) == 60u);
    CHECK(game_ritual_repair_sec(NULL, 30) == 180u);
    CHECK(game_ritual_repair_sec(NULL, 600) == 3600u);
    CHECK(game_ritual_repair_sec(NULL, 1000) == 3600u); /* потолок 1 час */
    CHECK(game_ritual_repair_heal(&g, 20) == 20);
    CHECK(game_ritual_repair_cost(&g, 20) == 12); /* 10 + 2 */
    CHECK(game_ritual_repair_choice(&g, 1000u, 10) == 0);
    CHECK(g.marine.armor == 20u);
    CHECK(g.progress.requisitionPoints == 89u);
    CHECK(game_ritual_cooldown_left(&g, 0, 1000u) == 0u);
    CHECK(game_ritual_repair_choice(&g, 1000u, 20) == 0); /* сразу ещё 20 */
    CHECK(g.marine.armor == 40u);
    CHECK(g.progress.requisitionPoints == 77u);
    CHECK(game_ritual_repair_choice(&g, 1000u, 10) == -3); /* уже полна */
    CHECK(game_ritual_repair_max_choice(&g) == 0);
    game_init(&g, 7u, 1000u);
    (void)wah_relic_unlock(&g.progress, 16u); /* Медальон: эвакуация, не +10% */
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 40u;
    CHECK(game_ritual_apothecary_heal(&g, 30) == 30);
    CHECK(game_ritual_apothecary_cost(&g, 30) == 13); /* T-0116: за выбор 30 */
    /* Недостаёт 5 HP — потолок выбора 10 (шаг 10, округление вверх). */
    game_init(&g, 8u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.hp = 95u;
    CHECK(game_ritual_apothecary_max_choice(&g) == 10);
    CHECK(game_ritual_apothecary_choice(&g, 1000u, 30) == 0);
    CHECK(g.marine.hp == 100u);
    CHECK(g.progress.requisitionPoints == 89u); /* 5 HP → 10 рекв. + 1 = 11 */
    CHECK(game_ritual_apothecary_choice(&g, 1000u, 10) == -3); /* уже полон */

    /* Красная чаша: 20 рекв., TH −40; T-0117: RG не снижается */
    game_init(&g, 5u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 50u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice(&g, 1000u) == 0);
    CHECK(g.progress.requisitionPoints == 80u);
    CHECK(g.marine.thirst == 10u);
    CHECK(g.marine.rage == 10u); /* T-0117: Чаша больше не снижает RG */
    CHECK(game_ritual_cooldown_left(&g, 2, 1000u) == 600u);
    CHECK(game_ritual_chalice(&g, 1100u) == -6); /* T-0097: откат 10 мин */
    CHECK(game_ritual_chalice(&g, 1600u) == 0); /* 10 мин прошли */
    CHECK(g.progress.requisitionPoints == 60u);
    game_init(&g, 6u, 1000u);
    g.progress.requisitionPoints = 19u;
    CHECK(game_ritual_chalice(&g, 1000u) == -2);
    CHECK(g.marine.thirst == 15u);

    /* T-0121: Чаша Сангвинарного жреца (#24 index 23) — Молитва дополнительно
     * −2 Ярости (6 ч) / −5 (12 ч); сама Красная чаша RG не снижает (T-0117). */
    game_init(&g, 7u, 1000u);
    (void)wah_relic_unlock(&g.progress, 23u);
    g.progress.requisitionPoints = 50u;
    g.marine.thirst = 50u;
    g.marine.rage = 30u;
    CHECK(game_ritual_chalice(&g, 1000u) == 0);
    CHECK(g.marine.thirst == 10u);
    CHECK(g.marine.rage == 30u);
    CHECK(game_prayer_rg_relief(&g, 6u) == 7);  /* 5 + 2 */
    CHECK(game_prayer_rg_relief(&g, 12u) == 17); /* 12 + 5 */

    /* Красная чаша с RG 99 — T-0117: RG остаётся 99, броска срыва нет */
    game_init(&g, 5u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 50u;
    g.marine.rage = 99u;
    CHECK(game_ritual_chalice(&g, 1000u) == 0);
    CHECK(g.marine.rage == 99u); /* T-0117: RG не снижается */
    CHECK(g.marine.rank == WAH_RANK_SCOUT);

    /* Искусство/Молитва (T-0119): 0 рекв., выбор 6/12 ч; TH→0, RG −5/−12 */
    game_init(&g, 8u, 1000u);
    g.progress.requisitionPoints = 0u;
    g.marine.lastUpdateEpoch = 1000u;
    CHECK(game_ritual_art_start(&g, 1000u) == 0);
    CHECK(g.progress.requisitionPoints == 0u);
    CHECK(g.marine.prayerHours == 6u);
    CHECK(g.marine.actionEndEpoch - 1000u == 21600u); /* T-0119: 6 ч */
    CHECK(game_ritual_cooldown_left(&g, 3, 1000u) == 900u);
    CHECK(game_ritual_art_start(&g, 1000u) == -4); /* уже идёт */
    g.marine.activeActionType = WAH_ACTION_NONE;
    CHECK(game_ritual_art_start_choice(&g, 1800u, 12u, 3) == -6); /* откат 15 мин ещё идёт */
    CHECK(game_ritual_art_start_choice(&g, 1900u, 5u, 3) == -7);  /* T-0119: не 6 и не 12 ч */
    CHECK(game_ritual_art_start_choice(&g, 1900u, 12u, 3) == 0);  /* откат прошёл */
    CHECK(g.marine.prayerHours == 12u);
    CHECK(g.marine.actionEndEpoch - 1900u == 43200u); /* T-0119: 12 ч */

    /* T-0121: Хроника Девятого легиона (#39 index 38) — 15% мгновенного
     * завершения; бонусов «эффективность ритуала» нет: 6 ч → −5 Ярости. */
    game_init(&g, 9u, 0u);
    (void)wah_relic_unlock(&g.progress, 38u);
    g.marine.thirst = 80u;
    g.marine.rage = 30u;
    g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
    g.marine.prayerHours = 6u;
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u); /* T-0119: Жажда в ноль */
    CHECK(g.marine.rage == 25u);  /* −5 без бонуса */

    /* T-0079d: Красная чаша — испытание на 3 импульса (hits из 3).
     * 3/3 — полный эффект T-0078, промах — слабее сброс и +1 Ярости. */
    game_init(&g, 21u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 60u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 0) == 0);
    CHECK(g.marine.thirst == 40u); /* 40 × 3/6 = 20 */
    CHECK(g.marine.rage == 13u);   /* T-0117: 3 промаха = +3 */
    game_init(&g, 21u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 60u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 1) == 0);
    CHECK(g.marine.thirst == 34u); /* 40 × 4/6 = 26 */
    CHECK(g.marine.rage == 12u);   /* T-0117: 2 промаха = +2 */
    game_init(&g, 21u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 60u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 2) == 0);
    CHECK(g.marine.thirst == 27u); /* 40 × 5/6 = 33 */
    CHECK(g.marine.rage == 11u);   /* T-0117: 1 промах = +1 */
    game_init(&g, 21u, 1000u);
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 60u;
    g.marine.rage = 10u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 3) == 0);
    CHECK(g.marine.thirst == 20u); /* полный эффект: TH −40 */
    CHECK(g.marine.rage == 10u);   /* T-0117: полный эффект — RG не меняется */
    g.progress.requisitionPoints = 10u;
    CHECK(game_ritual_chalice_trial(&g, 1000u, 0) == -2); /* реквизиция уже потрачена (10 < 20) */

    /* T-0079d: Молитва — результат испытания в actionParam (hits + 1);
     * T-0119: Жажда в ноль, Ярость −5 (6 ч), промах — +1 RG. */
    game_init(&g, 22u, 1000u);
    g.marine.thirst = 80u;
    g.marine.rage = 40u;
    CHECK(game_ritual_art_start_trial(&g, 1000u, 0) == 0);
    CHECK(g.marine.actionParam == 1u);
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u); /* T-0119: в ноль */
    CHECK(g.marine.rage == 38u);  /* T-0119: −5, +3 за 3 промаха */
    game_init(&g, 22u, 1000u);
    g.marine.thirst = 80u;
    g.marine.rage = 40u;
    CHECK(game_ritual_art_start_trial(&g, 1000u, 3) == 0);
    CHECK(g.marine.actionParam == 4u);
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u); /* T-0119: в ноль */
    CHECK(g.marine.rage == 35u);  /* T-0119: −5, 0 промахов */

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
    (void)wah_relic_unlock(&g.progress, 9u); /* #10 +50% (T-0127) */
    g.progress.requisitionPoints = 0u;
    (void)game_daily_assign(&g, 2u);
    game_daily_progress(&g, 2u);
    CHECK(game_daily_claim(&g) == 0);
    CHECK(g.marine.xp == 60u); /* T-0127: 40 × +50% */
    CHECK(g.progress.requisitionPoints == 22u); /* T-0127: 15 × +50% */

    /* В «УСКОРЕНИЕ ×5» награда Приказа дня: XP ×5, реквизиция не умножается */
    game_init(&g, 12u, 0u);
    game_set_time_scale(&g, 5u, 0u);
    (void)game_daily_assign(&g, 1u);
    game_daily_progress(&g, 1u);
    CHECK(game_daily_claim(&g) == 0);
    CHECK(g.marine.xp == 200u);
    CHECK(g.progress.requisitionPoints == 15u);

    /* T-0141 (TZ_V10 §1E): в «УСКОРЕНИЕ ×5» лечение и ремонт мгновенные (0 с),
     * в ×1 — обычная длительность 60 с на 10 единиц. */
    game_init(&g, 13u, 0u);
    g.marine.hp = 10u;
    g.marine.armor = 10u;
    CHECK(game_ritual_apothecary_sec(&g, 10) == 60u);
    CHECK(game_ritual_repair_sec(&g, 10) == 60u);
    game_set_time_scale(&g, 5u, 0u);
    CHECK(g.progress.timeScale == 5u);
    CHECK(game_ritual_apothecary_sec(&g, 10) == 0u);
    CHECK(game_ritual_repair_sec(&g, 10) == 0u);
    CHECK(game_ritual_apothecary_sec(&g, 600) == 0u);
    CHECK(game_ritual_repair_sec(&g, 600) == 0u);
    game_set_time_scale(&g, 1u, 0u);
    CHECK(game_ritual_apothecary_sec(&g, 10) == 60u);
    CHECK(game_ritual_repair_sec(&g, 10) == 60u);

    return 0;
}
