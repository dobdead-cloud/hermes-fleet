/* T-0120: перелив TH→RG порезан — 12/ч → +1 RG за 4 часа (25 сотых RG за
 * 60-мин тик = 6 RG/сутки онлайн); оффлайн и Дредноут ×0.5 (12 сотых/ч);
 * остальное из T-0117 (RG не уменьшается, проверка на барже, ставки) не тронуто. */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "model.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static void set_full(wah_game *g, uint8_t rage, uint8_t frac)
{
    g->marine.thirst = 100u;
    g->marine.thirstFrac = 0u;
    g->marine.rage = rage;
    g->marine.rageFrac = frac;
}

int main(void)
{
    wah_game g;
    int i;

    /* --- 1. Онлайн: +1 RG за 4 часа (25 сотых/ч), 24 ч = 6 RG --- */
    game_init(&g, 1u, 0u);
    g.marine.level = 1u;
    set_full(&g, 0u, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u); /* 1 ч — ровно 25 сотых */
    wah_tick_passive_one(&g, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 75u); /* 3 ч — ещё без RG */
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 1u && g.marine.rageFrac == 0u);  /* 4-й час → +1 RG */
    set_full(&g, 0u, 0u);
    for (i = 0; i < 24; i++) {
        wah_tick_passive_one(&g, 0u);
    }
    CHECK(g.marine.rage == 6u && g.marine.rageFrac == 0u);  /* 6 RG/сутки */
    CHECK(WAH_SPILL_RG_CENTI == 25);

    /* --- 2. Оффлайн ×0.5: 12 сотых/ч, 1 RG за ~8.3 ч, 24 ч = 2.88 RG --- */
    game_init(&g, 2u, 0u);
    g.marine.level = 1u;
    set_full(&g, 0u, 0u);
    wah_tick_passive_one(&g, 1u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 12u);
    for (i = 0; i < 23; i++) {
        wah_tick_passive_one(&g, 1u);
    }
    CHECK(g.marine.rage == 2u && g.marine.rageFrac == 88u); /* 288 сотых = 2.88 RG */
    /* 9 ч оффлайн = 108 сотых → первый целый RG на 9-м часе (онлайн — на 4-м) */
    set_full(&g, 0u, 0u);
    for (i = 0; i < 8; i++) {
        wah_tick_passive_one(&g, 1u);
    }
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 96u);
    wah_tick_passive_one(&g, 1u);
    CHECK(g.marine.rage == 1u && g.marine.rageFrac == 8u);

    /* --- 3. Дредноут ×0.5: Библиарий 12 сотых/ч, Фуриозо (25+400)/2 = 212 --- */
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
    set_full(&g, 0u, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 12u);
    game_init(&g, 3u, 0u);
    g.marine.level = 1u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    set_full(&g, 0u, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 2u && g.marine.rageFrac == 12u); /* 2 своих + 12 сотых перелива */

    /* --- 4. TH=99: дотянул до 100 — перелив с этого же тика --- */
    game_init(&g, 4u, 0u);
    g.marine.level = 1u;
    g.marine.thirst = 99u;
    g.marine.thirstFrac = 0u;
    g.marine.rage = 0u;
    g.marine.rageFrac = 0u;
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.thirst == 100u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u);

    /* --- 5. Копилка ВРЕМЯ: дробь копится, целая засчитывается на 4-м часе --- */
    game_init(&g, 5u, 0u);
    g.marine.level = 1u;
    set_full(&g, 10u, 0u);
    wah_curse_src_reset(&g);
    wah_tick_passive_one(&g, 0u);
    wah_tick_passive_one(&g, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 0);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 11u && g.marine.rageFrac == 0u);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_TICK) == 1);

    /* --- 6. T-0127: «Слеза Сангвиния» больше не режет пассивный RG
     * (эффект — −25% Ярости в бою): пассивный RG остаётся 25 сотых --- */
    game_init(&g, 6u, 0u);
    g.marine.level = 1u;
    (void)wah_relic_unlock(&g.progress, 30u);
    set_full(&g, 0u, 0u);
    wah_tick_passive_one(&g, 0u);
    CHECK(g.marine.rage == 0u && g.marine.rageFrac == 25u);

    /* --- 7. Остальное из T-0117 цело: RG не уменьшается, кап 100 --- */
    game_init(&g, 7u, 0u);
    g.marine.level = 1u;
    g.marine.rage = 50u;
    g.marine.rageFrac = 0u;
    wah_curse_add_rage_src(&g, -12, WAH_CURSE_SRC_VICTORY);
    CHECK(g.marine.rage == 50u);
    game_init(&g, 8u, 0u);
    g.marine.level = 1u;
    set_full(&g, 99u, 90u);
    for (i = 0; i < 8; i++) {
        wah_tick_passive_one(&g, 0u);
    }
    CHECK(g.marine.rage == 100u); /* кап 100: перелив не пробивает потолок */

    printf("ok, T-0120 spill 1 RG/4h online (6/day), x0.5 offline/dreadnought\n");
    return 0;
}
