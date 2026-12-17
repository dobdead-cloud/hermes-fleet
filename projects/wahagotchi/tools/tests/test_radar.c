#include <stdio.h>
#include <string.h>

#include "content.h"
#include "game.h"
#include "progression.h"
#include "radar.h"
#include "combat.h"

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

    /* Старт: кольца 3 (2/3 мин) и 4 (5 мин), период луча 2–3 с */
    game_init(&g, 1u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    CHECK(g.radar.status == WAH_RADAR_ACTIVE);
    CHECK(g.radar.rings == 3u);
    CHECK(g.radar.duration_ms == 120000u);
    CHECK(g.radar.beam_period_ms >= 2000u && g.radar.beam_period_ms <= 3000u);
    CHECK(g.radar.sector < WCH_PLACES_COUNT);
    CHECK(g.marine.activeActionType == WAH_ACTION_SORTIE);

    /* Первый спавн через 1 с; луч вращается (оборот 2.5 с) */
    wah_radar_advance(&g, 1000u);
    CHECK(g.radar.blip_count == 1u);
    CHECK(g.radar.elapsed_ms == 1000u);
    CHECK(g.radar.beam_angle == (uint16_t)((1000u % 2500u) * 360u / 2500u));
    CHECK(g.radar.blips[0].active == 1u);
    CHECK(g.radar.blips[0].lit == 1u);
    CHECK(g.radar.blips[0].lit_age_ms == 0u);
    CHECK(wah_radar_first_visible(&g) != NULL);
    wah_radar_advance(&g, 1250u);
    CHECK(g.radar.elapsed_ms == 2250u);
    CHECK(g.radar.beam_angle == (uint16_t)((2250u % 2500u) * 360u / 2500u));

    /* Подготовим детерминированный блип: сдвиг на кольцо за оборот и затухание ~1 с */
    {
        wah_blip *b = &g.radar.blips[0];
        for (i = 1; i < (int)WAH_MAX_BLIPS; i++) {
            g.radar.blips[i].active = 0u;
        }
        g.radar.blip_count = 1u;
        g.radar.next_spawn_ms = 100000000u;
        g.radar.boss_at_ms = 0u;
        g.radar.boss_spawned = 1u;
        b->active = 1u;
        b->kind = WAH_BLIP_SINGLE;
        b->ring = 0u;
        b->hp = 30u;
        b->max_hp = 30u;
        b->lit = 1u;
        b->lit_age_ms = 0u;
        b->next_move_ms = g.radar.elapsed_ms + g.radar.beam_period_ms;
        b->turns = 0u;
    }
    /* Один оборот: выживший блип сдвигается на кольцо ближе к центру */
    wah_radar_advance(&g, 2500u);
    CHECK(g.radar.blips[0].ring == 1u);
    CHECK(g.radar.blips[0].lit == 1u);
    CHECK(g.radar.blips[0].lit_age_ms < 200u);
    CHECK(wah_radar_visible_count(&g) == 1u);
    /* Через ~1 с блип гаснет */
    wah_radar_advance(&g, 1500u);
    CHECK(g.radar.blips[0].lit_age_ms >= g.radar.fade_ms);
    CHECK(wah_radar_visible_count(&g) == 0u);

    /* Блип доходит до центра и бьёт по AR; ПРОПУЩЕНО++ */
    {
        wah_blip *b = &g.radar.blips[0];
        b->ring = 2u; /* внутреннее кольцо при 3 кольцах */
        b->lit = 0u;
        b->lit_age_ms = 9999u;
        b->next_move_ms = g.radar.elapsed_ms + g.radar.beam_period_ms;
        b->turns = 0u;
    }
    {
        uint16_t armor_before = g.marine.armor;
        uint8_t th_before = g.marine.thirst;
        wah_radar_advance(&g, g.radar.beam_period_ms);
        CHECK(g.radar.blips[0].active == 1u || g.radar.missed == 1u);
        CHECK(g.radar.missed == 1u);
        CHECK(g.marine.armor < armor_before);
        CHECK(g.marine.thirst == (uint8_t)(th_before + 8u));
        (void)g.radar.blips[0].active;
    }

    /* Смерть от урона: HP 0 → Мемориал → новый Скаут, отчёт DEATH */
    game_init(&g, 2u, 1000u);
    g.marine.hp = 5u;
    g.marine.armor = 0u;
    wah_radar_start(&g, 2u, 1000u);
    memset(&g.radar.blips[0], 0, sizeof(g.radar.blips[0]));
    g.radar.next_spawn_ms = 100000000u;
    g.radar.boss_at_ms = 0u;
    g.radar.boss_spawned = 1u;
    g.radar.blip_count = 1u;
    g.radar.blips[0].active = 1u;
    g.radar.blips[0].kind = WAH_BLIP_SINGLE;
    g.radar.blips[0].ring = 2u;
    g.radar.blips[0].hp = 30u;
    g.radar.blips[0].max_hp = 30u;
    g.radar.blips[0].lit = 0u;
    g.radar.blips[0].lit_age_ms = 9999u;
    g.radar.blips[0].next_move_ms = g.radar.elapsed_ms + g.radar.beam_period_ms;
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.status == WAH_RADAR_DEAD);
    CHECK(g.newRecruit == 1u);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.kind == WAH_REPORT_DEATH);
    CHECK(g.report.died == 1u);
    CHECK(g.progress.deadMarinesCount == 1u);
    CHECK(g.memorialCount == 1u);
    CHECK(g.marine.rank == WAH_RANK_SCOUT);
    CHECK(g.marine.level == 1u);
    CHECK(g.marine.hp == 100u);

    /* Библиарий-дредноут: [C] сжигает все цели на радаре; Фуриозо — нет */
    game_init(&g, 3u, 1000u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
    g.marine.level = 18u;
    g.marine.hp = 100u;
    g.marine.armor = 100u;
    wah_radar_start(&g, 5u, 1000u);
    memset(g.radar.blips, 0, sizeof(g.radar.blips));
    g.radar.blip_count = 0u;
    g.radar.next_spawn_ms = 100000000u;
    g.radar.boss_at_ms = 0u;
    g.radar.boss_spawned = 1u;
    g.radar.blips[0].active = 1u;
    g.radar.blips[0].kind = WAH_BLIP_SINGLE;
    g.radar.blips[0].hp = 30u;
    g.radar.blips[1].active = 1u;
    g.radar.blips[1].kind = WAH_BLIP_SWARM;
    g.radar.blips[1].hp = 50u;
    g.radar.blip_count = 2u;
    CHECK(wah_radar_press_c_short(&g) == 1);
    CHECK(g.radar.kills == 2u);
    CHECK(g.radar.blip_count == 0u);
    CHECK(!g.radar.blips[0].active && !g.radar.blips[1].active);
    CHECK(g.marine.killsTotal == 2u);
    CHECK(g.radar.req_frag == 2u);
    CHECK(g.radar.auspex_ready_ms == 45000u);

    game_init(&g, 4u, 1000u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.level = 18u;
    wah_radar_start(&g, 5u, 1000u);
    CHECK(g.radar.rings == 4u);
    CHECK(wah_radar_press_c_short(&g) == 0);

    return 0;
}
