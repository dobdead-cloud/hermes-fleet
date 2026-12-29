/* T-0149: луч радара 6500 мс + выстрел в пустоту (патрон/жар/жажда). */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "curse.h"
#include "game.h"
#include "radar.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static void clear_blips(wah_game *g)
{
    int i;
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        memset(&g->radar.blips[i], 0, sizeof(g->radar.blips[i]));
    }
    g->radar.blip_count = 0u;
}

static int start_radar(wah_game *g)
{
    g->state = ST_SORTIE;
    wah_radar_start(g, 2u, 1000u);
    clear_blips(g);
    g->radar.next_spawn_ms = 100000000u;
    return g->radar.status == WAH_RADAR_ACTIVE;
}

int main(void)
{
    wah_game g;
    int i;
    uint16_t amax;

    /* Оборот луча: 6500 мс, множитель реликвии #38 (луч +15%) остаётся. */
    game_init(&g, 1u, 1000u);
    CHECK(WAH_RADAR_BEAM_MS == 6500u);
    CHECK(start_radar(&g));
    CHECK(g.radar.beam_period_ms == 6500u);
    (void)wah_relic_unlock(&g.progress, 37u); /* №38 Кристалл: луч +15% */
    CHECK(wah_combat_beam_period_ms(&g) == 6500u * 100u / 115u);
    CHECK(wah_combat_beam_period_ms(&g) == 5652u);

    /* Выстрел в пустоту: −1 патрон, heat += w->heat, missed++, crit_streak = 0,
     * +0.5 TH (WAH_CURSE_SRC_MISS), +1 RG, трассер по лучу. */
    game_init(&g, 2u, 1000u);
    CHECK(start_radar(&g));
    amax = g.radar.ammo_max;
    CHECK(amax > 0u);
    g.radar.beam_angle = 137u;
    g.radar.crit_streak = 4u;
    CHECK(wah_radar_press_b(&g) == 0); /* промах */
    CHECK(g.radar.ammo == (uint16_t)(amax - 1u));
    CHECK(g.radar.heat == 8u);
    CHECK(g.radar.missed == 1u);
    CHECK(g.radar.crit_streak == 0u);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 50u);
    CHECK(g.marine.rage == 1u);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_MISS) == 50);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_MISS) == 1);
    CHECK(g.radar.shot_flash_ms == WAH_RADAR_TRACER_MS);
    CHECK(g.radar.shot_angle == 137u);
    CHECK(g.radar.shot_pos_milli == 0u); /* трассер до внешнего кольца */
    CHECK(g.radar.reload_until_ms == 0u);

    /* Спам [B] в пустоту: магазин заканчивается → ПЕРЕЗАРЯДКА — стрельбы нет. */
    i = 0;
    while (g.radar.ammo > 0u && i < 64) {
        CHECK(wah_radar_press_b(&g) == 0 || g.radar.jammed);
        i++;
        if (g.radar.jammed) {
            break;
        }
    }
    CHECK(g.radar.ammo == 0u);
    CHECK(g.radar.reload_until_ms == g.radar.elapsed_ms + g.radar.reload_ms);
    {
        uint16_t ammo0 = g.radar.ammo;
        uint16_t th0 = g.marine.thirst;
        uint8_t frac0 = g.marine.thirstFrac;

        CHECK(wah_radar_press_b(&g) == -2); /* перезарядка — молчит */
        CHECK(g.radar.ammo == ammo0);
        CHECK(g.marine.thirst == th0 && g.marine.thirstFrac == frac0);
    }

    /* Жар от выстрелов в пустоту копится и доводит до клина (100). */
    game_init(&g, 3u, 1000u);
    CHECK(start_radar(&g));
    g.radar.heat = 96u;
    CHECK(wah_radar_press_b(&g) == 0);
    CHECK(g.radar.jammed == 1u);
    CHECK(wah_radar_press_b(&g) == -2); /* клин — молчит, патрон цел */
    CHECK(g.radar.ammo == (uint16_t)(g.radar.ammo_max - 1u)); /* −1 только от первого выстрела */

    /* Без ствола (melee_only) — по-прежнему холостой (4), ничего не тратится. */
    game_init(&g, 4u, 1000u);
    CHECK(start_radar(&g));
    g.radar.melee_only = 1u;
    g.radar.ammo_max = 0u;
    g.radar.ammo = 0u;
    CHECK(wah_radar_press_b(&g) == 4);
    CHECK(g.radar.heat == 0u);
    CHECK(g.radar.missed == 0u);
    CHECK(g.marine.rage == 0u);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 0u);

    printf("OK test_t0149\n");
    return 0;
}
