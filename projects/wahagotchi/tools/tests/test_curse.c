#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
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
    int i;
    int fell = 0;
    int resisted = 0;
    int fell_relic = 0;
    int found_death = 0;
    int found_resist = 0;

    /* T-0117: пол Ярости отменён, RG не уменьшается ничем */
    game_init(&g, 1u, 0u);
    g.marine.level = 10u;
    g.marine.rage = 20u;
    CHECK(wah_curse_floor_rage(&g) == 0u);
    wah_curse_add_rage(&g, -50);
    CHECK(g.marine.rage == 20u);
    wah_curse_add_rage(&g, 5);
    CHECK(g.marine.rage == 25u);
    g.marine.thirst = 10u;
    wah_curse_add_thirst(&g, -50);
    CHECK(g.marine.thirst == 0u);
    wah_curse_add_thirst(&g, 500);
    CHECK(g.marine.thirst == 100u);

    /* Срыв: базовый шанс 75% (статистика на 1000 сидах) */
    for (i = 1; i <= 1000; i++) {
        game_init(&g, (uint64_t)i * 7919u + 13u, 0u);
        g.marine.level = 1u;
        g.marine.rage = 100u;
        {
            int out = wah_curse_roll(&g);
            CHECK(out == WAH_RAGE_FELL || out == WAH_RAGE_RESISTED);
            if (out == WAH_RAGE_FELL) {
                CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
                CHECK(g.pendingDcScreen == 1u);
                CHECK(g.marine.dcDaysSurvived == 0u && g.marine.dcSortiesSurvived == 0u);
                CHECK(g.marine.rage == 100u);
                fell++;
            } else {
                CHECK(g.marine.rage == 100u); /* T-0117: успех не сбрасывает RG */
                CHECK(g.marine.hadBlackRage == 1u);
                resisted++;
            }
        }
    }
    CHECK(fell > 660 && fell < 840);
    CHECK(resisted > 160 && resisted < 340);

    /* Фолиант Библиариума (#26 index 25): +12% к сопротивлению → срыв 63% */
    for (i = 1; i <= 1000; i++) {
        game_init(&g, (uint64_t)i * 104729u + 7u, 0u);
        (void)wah_relic_unlock(&g.progress, 25u);
        g.marine.level = 1u;
        g.marine.rage = 100u;
        if (wah_curse_roll(&g) == WAH_RAGE_FELL) {
            fell_relic++;
        }
    }
    CHECK(fell_relic > 540 && fell_relic < 720);

    /* Успех: RG=80, hadBlackRage=1; затем путь в Гвардию закрыт */
    for (i = 1; i <= 200 && !found_resist; i++) {
        game_init(&g, (uint64_t)i * 31337u, 0u);
        g.marine.rage = 100u;
        if (wah_curse_roll(&g) == WAH_RAGE_RESISTED) {
            found_resist = 1;
            CHECK(g.marine.rage == 100u); /* T-0117: успех не сбрасывает RG */
            CHECK(g.marine.hadBlackRage == 1u);
            CHECK(g.marine.rank == WAH_RANK_SCOUT);
        }
    }
    CHECK(found_resist == 1);

    /* T-0079a: Фуриозо при срыве RG100 -> Рота Смерти (не пси-шок), HP не теряет */
    for (i = 1; i <= 200; i++) {
        game_init(&g, (uint64_t)i * 99991u + 3u, 0u);
        g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        g.marine.level = 18u;
        g.marine.rage = 100u;
        {
            int out = wah_curse_roll(&g);
            if (out == WAH_RAGE_RESISTED) {
                CHECK(g.marine.rage == 100u); /* T-0117: успех не сбрасывает RG */
                CHECK(g.marine.hadBlackRage == 1u);
            } else {
                CHECK(out == WAH_RAGE_FELL);
                CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
                CHECK(g.marine.hp == 100u);
            }
        }
    }
    CHECK(found_death == 0);
    /* T-0076: пси-шок Библиария — смерть только когда HP доходит до 0 */
    for (i = 1; i <= 200 && !found_death; i++) {
        game_init(&g, (uint64_t)i * 99991u + 3u, 0u);
        g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
        g.marine.level = 18u;
        g.marine.rage = 100u;
        {
            int out = wah_curse_roll(&g);
            if (out == WAH_RAGE_RESISTED) {
                CHECK(g.marine.rage == 100u); /* T-0117: успех не сбрасывает RG */
                CHECK(g.marine.hadBlackRage == 1u);
            } else {
                CHECK(out == WAH_RAGE_SHOCK);
                CHECK(g.marine.hp == 75u);
                CHECK(g.marine.rage == 50u);
                CHECK(g.marine.rank == WAH_RANK_DREADNOUGHT_LIB);
            }
        }
    }
    CHECK(found_death == 0);
    for (i = 1; i <= 200 && !found_death; i++) {
        game_init(&g, (uint64_t)i * 99991u + 3u, 0u);
        g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
        g.marine.level = 18u;
        g.marine.hp = 25u;
        g.marine.rage = 100u;
        {
            int out = wah_curse_roll(&g);
            if (out == WAH_RAGE_DEATH) {
                found_death = 1;
                CHECK(g.newRecruit == 1u);
                CHECK(g.marine.rank == WAH_RANK_SCOUT);
                CHECK(g.progress.deadMarinesCount == 1u);
                CHECK(g.memorialCount == 1u);
            } else if (out == WAH_RAGE_SHOCK) {
                CHECK(g.marine.hp == 0u);
            } else {
                CHECK(out == WAH_RAGE_RESISTED);
            }
        }
    }
    CHECK(found_death == 1);

    /* T-0072: Рота Смерти — ремонт/Апотекарион доступны, Чаша/Молитва нет */
    game_init(&g, 55u, 0u);
    g.marine.rage = 100u;
    wah_curse_enter_dc(&g);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.pendingDcScreen == 1u);
    CHECK(g.marine.rage == 100u);
    CHECK(g.marine.dcDaysSurvived == 0u && g.marine.dcSortiesSurvived == 0u);
    CHECK(g.marine.dcSeconds == 0u);
    wah_curse_enter_dc(&g);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.marine.dcSeconds == 0u);
    wah_curse_add_rage(&g, -50);
    CHECK(g.marine.rage == 100u);
    g.marine.level = 5u;
    g.marine.xp = 300u;
    g.marine.hp = 50u;
    g.marine.armor = 0u;
    g.progress.requisitionPoints = 100u;
    CHECK(game_ritual_repair(&g, 0u) == 0);
    CHECK(g.marine.armor > 0u);
    CHECK(game_ritual_apothecary(&g, 0u) == 0);
    CHECK(g.marine.hp > 50u);
    CHECK(game_ritual_chalice(&g, 0u) == -1);
    CHECK(game_ritual_art_start(&g, 0u) == -1);
    {
        uint32_t req_before = g.progress.requisitionPoints;
        wah_progression_add_xp(&g, 5000u);
        CHECK(g.marine.level == 5u);
        CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
        CHECK(g.marine.xp == 300u);
        CHECK(g.progress.requisitionPoints == req_before + 500u);
        CHECK(g.marine.dcXpRemainder == 0u);
    }

    /* T-0075: в Роте Смерти повторные проверки Ярости не бросают срыв и не меняют RG */
    game_init(&g, 77u, 0u);
    g.marine.rage = 100u;
    wah_curse_enter_dc(&g);
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);
    CHECK(wah_curse_roll(&g) == WAH_RAGE_CALM);
    CHECK(g.marine.rage == 100u);
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);

    /* T-0080: копилки источников — вклад по источникам, сброс, фактическое изменение */
    game_init(&g, 88u, 0u);
    g.marine.thirst = 20u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 10u;
    wah_curse_src_reset(&g);
    wah_curse_add_thirst_src(&g, 5, WAH_CURSE_SRC_BREACH);
    wah_curse_add_thirst_centi_src(&g, 50, WAH_CURSE_SRC_MISS);
    wah_curse_add_thirst_centi_src(&g, 30, WAH_CURSE_SRC_FRAG);
    wah_curse_add_rage_src(&g, 4, WAH_CURSE_SRC_BREACH);
    wah_curse_add_rage_src(&g, 3, WAH_CURSE_SRC_MISS);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_BREACH) == 500);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_MISS) == 50);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_FRAG) == 30);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_BREACH) == 4);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_MISS) == 3);
    CHECK(g.marine.thirst == 25u && g.marine.thirstFrac == 80u);
    CHECK(g.marine.rage == 17u);
    /* обрез по потолку: в копилку идёт фактическое изменение, а не запрошенное */
    g.marine.thirst = 98u;
    g.marine.thirstFrac = 0u;
    wah_curse_src_reset(&g);
    wah_curse_add_thirst_src(&g, 10, WAH_CURSE_SRC_EVENT);
    CHECK(g.marine.thirst == 100u);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_EVENT) == 200);
    /* Дредноут: вклад в копилку — уже с коэффициентом 0.5 */
    game_init(&g, 89u, 0u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.thirst = 10u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 10u;
    wah_curse_src_reset(&g);
    wah_curse_add_thirst_src(&g, 5, WAH_CURSE_SRC_BREACH);
    wah_curse_add_rage_src(&g, 4, WAH_CURSE_SRC_BREACH);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_BREACH) == 325); /* 5 ×1.30 (ранг 6) /2 */
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_BREACH) == 2);
    wah_curse_src_reset(&g);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_BREACH) == 0);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_BREACH) == 0);

    /* T-0080 ревью: пассивный тик — источник ВРЕМЯ. note-функции пишут в
     * копилку фактическую дельту, шкалу не трогают. */
    game_init(&g, 90u, 0u);
    g.marine.thirst = 40u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 10u;
    g.marine.rageFrac = 0u;
    wah_curse_src_reset(&g);
    wah_curse_note_th_centi(&g, 100, WAH_CURSE_SRC_TICK);
    wah_curse_note_rage(&g, 2, WAH_CURSE_SRC_TICK);
    CHECK(g.marine.thirst == 40u && g.marine.rage == 10u);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_TICK) == 100);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 2);

    game_init(&g, 91u, 0u);
    g.marine.level = 1u;
    g.marine.thirst = 40u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 10u;
    g.marine.rageFrac = 0u;
    wah_curse_src_reset(&g);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.thirst == 41u);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_TICK) == 100);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 0);
    /* перелив TH=100 -> RG: в копилку ВРЕМЯ идёт фактическая дельта RG */
    game_init(&g, 92u, 0u);
    g.marine.level = 1u;
    g.marine.thirst = 99u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 10u;
    g.marine.rageFrac = 0u;
    wah_curse_src_reset(&g);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 10u && g.marine.rageFrac == 25u); /* T-0120: 25 сотых/ч */
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 0); /* дробь < 1 RG — целых 0 */
    wah_tick_passive_one(&g, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 0); /* 75 сотых — ещё 0 целых */
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 11u && g.marine.rageFrac == 0u); /* 4-й час: +1 RG */
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 1); /* целая дошла в копилку */

    return 0;
}
