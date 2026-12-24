/* T-0117: Жажда/Ярость v2 — Ярость не уменьшается, проверка 100→75% с
 * повтором через 24 ч, перелив TH→RG 12/ч (оффлайн/Дредноут ×0.5), новые
 * ставки TH/RG. Плюс аналитическая симуляция «дней до 100 TH / 100 RG». */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "curse.h"
#include "game.h"
#include "model.h"
#include "patrol.h"
#include "progression.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    int i;

    /* --- 1. Ставки TH: парирование 1, прорыв 2 --- */
    game_init(&g, 1u, 0u);
    CHECK(wah_combat_th_gain(&g, 1u) == 1u);
    CHECK(wah_combat_th_gain(&g, 2u) == 2u);
    /* Штурмовик ×1.2 вверх: парирование 2, прорыв 3 */
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    CHECK(wah_combat_th_gain(&g, 1u) == 2u);
    CHECK(wah_combat_th_gain(&g, 2u) == 3u);

    /* --- 2. Ярость не уменьшается ничем --- */
    game_init(&g, 2u, 0u);
    g.marine.level = 10u;
    g.marine.rage = 50u;
    CHECK(wah_min_rage(10u) == 0u); /* пол Ярости отменён */
    wah_curse_add_rage_src(&g, -12, WAH_CURSE_SRC_VICTORY);
    CHECK(g.marine.rage == 50u);
    wah_curse_add_rage_src(&g, -4, WAH_CURSE_SRC_VICTORY);
    CHECK(g.marine.rage == 50u);
    wah_curse_add_rage_src(&g, 2, WAH_CURSE_SRC_BREACH);
    CHECK(g.marine.rage == 52u);
    /* Чаша: TH −40, RG стоит */
    g.progress.requisitionPoints = 100u;
    g.marine.thirst = 60u;
    CHECK(game_ritual_chalice_trial(&g, 0u, 3) == 0);
    CHECK(g.marine.thirst == 20u);
    CHECK(g.marine.rage == 52u);
    /* T-0119: Молитва — Жажда в ноль, Ярость −5 (6 ч), 0 промахов */
    g.marine.thirst = 80u;
    g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
    g.marine.actionParam = 0u;
    g.marine.prayerHours = 6u;
    game_art_complete(&g);
    CHECK(g.marine.thirst == 0u);
    CHECK(g.marine.rage == 47u);
    /* T-0119: Молитва 1/3 — −5 и +2 за 2 промаха испытания (T-0079d) */
    g.marine.thirst = 80u;
    g.marine.rage = 52u;
    g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
    g.marine.actionParam = 2u; /* hits=1 → 2 промаха */
    g.marine.prayerHours = 6u;
    game_art_complete(&g);
    CHECK(g.marine.rage == 49u);
    CHECK(g.marine.thirst == 0u);

    /* --- 3. Перелив TH=100 → RG (T-0120): +1 RG / 4 ч онлайн (25 сотых/ч),
     *        ×0.5 оффлайн/Дредноут (12 сотых/ч) --- */
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.thirst = 100u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u); /* 25 сотых за 1 ч */
    wah_tick_passive_one(&g, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 75u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 1u && g.marine.rageFrac == 0u); /* 4-й час → +1 RG */
    {
        int i2;
        g.marine.rage = 0u;
        g.marine.rageFrac = 0u;
        for (i2 = 0; i2 < 24; i2++) {
            wah_tick_passive_one(&g, 0u);
        }
        CHECK(g.marine.rage == 6u && g.marine.rageFrac == 0u); /* 6 RG/сутки онлайн */
    }
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    g.marine.thirst = 100u;
    g.marine.thirstFrac = 0u;
    wah_tick_passive_one(&g, 1u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 12u); /* оффлайн ×0.5: 12 сотых/ч */
    {
        int i2;
        for (i2 = 0; i2 < 23; i2++) {
            wah_tick_passive_one(&g, 1u);
        }
        /* 24 ч оффлайн = 288 сотых → 2 RG 88 (1 RG за ~8.3 ч) */
        CHECK(g.marine.rage == 2u && g.marine.rageFrac == 88u);
    }
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.thirst = 100u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    wah_tick_passive_one(&g, 0u);
    /* Дредноут ×0.5: (25 перелив + 400 своих T-0078)/2 = 212 сотых → 2 RG 12 */
    CHECK(g.marine.rage == 2u && g.marine.rageFrac == 12u);
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
    g.marine.thirst = 100u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 12u); /* Библиарий ×0.5: 12 сотых */
    /* TH=99 в этом тике — перелив начинается только со следующего */
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.thirst = 99u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u); /* дотянул до 100 — перелив пошёл сразу */

    /* --- 4. Проверка воли: успех → RG остаётся 100, повтор через 24 ч --- */
    {
        int resisted = 0;
        int fell = 0;
        int i2;
        for (i2 = 1; i2 <= 1000 && !resisted; i2++) {
            game_init(&g, (uint64_t)i2 * 7919u + 13u, 0u);
            g.marine.level = 1u;
            g.marine.rage = 100u;
            g.marine.lastUpdateEpoch = 500000u;
            if (wah_curse_roll(&g) == WAH_RAGE_RESISTED) {
                resisted = 1;
                CHECK(g.marine.rage == 100u);
                CHECK(g.marine.hadBlackRage == 1u);
                CHECK(g.marine.rageCheckEpoch == 500000u);
                /* через час — не бросается */
                g.marine.lastUpdateEpoch = 500000u + 3600u;
                CHECK(wah_curse_roll(&g) == WAH_RAGE_CALM);
                CHECK(g.marine.rage == 100u);
                /* через 24 ч + 1 с — бросается снова */
                g.marine.lastUpdateEpoch = 500000u + 86401u;
                CHECK(wah_curse_roll(&g) != WAH_RAGE_CALM);
            }
        }
        CHECK(resisted == 1);
        for (i = 1; i <= 1000; i++) {
            game_init(&g, (uint64_t)i * 7919u + 13u, 0u);
            g.marine.level = 1u;
            g.marine.rage = 100u;
            g.marine.lastUpdateEpoch = 600000u;
            if (wah_curse_roll(&g) == WAH_RAGE_FELL) {
                fell++;
            }
        }
        CHECK(fell > 660 && fell < 840); /* базовые 75% */
    }

    /* --- 5. Оффлайн-кап 75 снят: RG=95 после оффлайн-тика остаётся --- */
    {
        wah_tick_result res;
        game_init(&g, 5u, 0u);
        g.marine.level = 1u;
        g.marine.thirst = 0u;
        g.marine.rage = 95u;
        g.marine.lastUpdateEpoch = 0u;
        wah_tick_advance_ex(&g, 3600u, 1u, &res);
        CHECK(g.marine.rage >= 95u);
        CHECK(g.marine.rage <= 100u);
    }

    /* --- 5b. Модификатор Жажды от ранга (T-0117 доп.): ×(1 + 0.05·ранг) --- */
    {
        static const uint8_t lv[7] = { 1u, 6u, 11u, 16u, 21u, 26u, 31u };
        int ri;
        for (ri = 0; ri < 7; ri++) {
            game_init(&g, 4u, 0u);
            g.marine.level = lv[ri];
            g.marine.xp = 0u;
            CHECK(wah_rank_for_level(lv[ri]) == (uint8_t)ri);
            g.marine.rank = (uint8_t)ri;
            CHECK(wah_curse_th_rank_pct(&g) == 100 + 5 * ri);
            g.marine.thirst = 0u;
            g.marine.thirstFrac = 0u;
            wah_curse_add_thirst_src(&g, 10, WAH_CURSE_SRC_FRAG);
            /* 10 × (1 + 0.05·ri), округление до сотых */
            {
                int want = (10 * (100 + 5 * ri) * 100 + 50) / 100 / 100;
                int got = (int)g.marine.thirst * 100 + (int)g.marine.thirstFrac;
                (void)want;
                CHECK(got == ((1000 * (100 + 5 * ri) + 50) / 100));
            }
        }
        /* сброс не масштабируется */
        game_init(&g, 4u, 0u);
        g.marine.level = 31u;
        g.marine.rank = WAH_RANK_SANGUINARY_GUARD;
        g.marine.thirst = 50u;
        g.marine.thirstFrac = 0u;
        wah_curse_add_thirst_src(&g, -40, WAH_CURSE_SRC_RITUAL);
        CHECK(g.marine.thirst == 10u && g.marine.thirstFrac == 0u);
        /* пассив +1/ч тоже масштабируется: Гвардия +1.3 */
        game_init(&g, 4u, 0u);
        g.marine.level = 31u;
        g.marine.rank = WAH_RANK_SANGUINARY_GUARD;
        g.marine.thirst = 10u;
        g.marine.thirstFrac = 0u;
        wah_tick_passive_one(&g, 0u);
        CHECK(g.marine.thirst == 11u && g.marine.thirstFrac == 30u);
    }

    /* --- 6. Арифметика активного дня (ставки T-0117) --- */
    {
        /* вылазка 2 мин (20 фрагов, 3 прорыва, 1 парир., 5 промахов) = 10.5 TH */
        int th_sortie_x10 = 10 + 60 + 10 + 25; /* 1.0 + 6 + 1 + 2.5 = 10.5 */
        /* активный день: 2 вылазки + патруль 2 ч + пассив 24 ч + миссия (10 фрагов) */
        int th_day_x10 = 2 * th_sortie_x10 + 80 + 240 + 5;
        /* 100 TH / суточная ставка = 1000 / th_day_x10 дней */
        CHECK(th_day_x10 == 535);        /* 53.5 TH/день */
        CHECK(1000 / th_day_x10 == 1);   /* до 100 TH ≈ 1.9 дня без лечения */
        printf("T-0117: TH активный день = %d.%d, дней до 100 TH = %d.%d\n",
               th_day_x10 / 10, th_day_x10 % 10,
               (1000 / th_day_x10), ((1000 % th_day_x10) * 10) / th_day_x10);
    }

    return 0;
}
