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

    /* Старт: кольца 3 (2/3 мин) и 4 (5 мин), луч ×2 = 5.0 с (v3.3) */
    game_init(&g, 1u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    CHECK(g.radar.status == WAH_RADAR_ACTIVE);
    CHECK(g.radar.rings == 3u);
    CHECK(g.radar.duration_ms == 120000u);
    CHECK(g.radar.beam_period_ms == 6500u); /* T-0149: 5000 → 6500 */
    CHECK(g.radar.fade_ms == 1300u); /* T-0133: было 1800 */
    CHECK(g.radar.sector < WCH_PLACES_COUNT);
    CHECK(g.marine.activeActionType == WAH_ACTION_SORTIE);

    /* Первый спавн через 1 с; луч вращается (оборот 6.5 с, T-0149) */
    wah_radar_advance(&g, 1000u);
    CHECK(g.radar.blip_count == 1u);
    CHECK(g.radar.elapsed_ms == 1000u);
    CHECK(g.radar.beam_angle ==
          (uint16_t)((1000u % g.radar.beam_period_ms) * 360u / g.radar.beam_period_ms));
    CHECK(g.radar.blips[0].active == 1u);
    CHECK(g.radar.blips[0].lit == 1u);
    CHECK(g.radar.blips[0].lit_age_ms == 0u);
    CHECK(wah_radar_first_visible(&g) != NULL);
    wah_radar_advance(&g, 1250u);
    CHECK(g.radar.elapsed_ms == 2250u);
    CHECK(g.radar.beam_angle ==
          (uint16_t)((2250u % g.radar.beam_period_ms) * 360u / g.radar.beam_period_ms));

    /* Подготовим детерминированный блип: 4 микро-шага на кольцо за оборот */
    {
        wah_blip *b = &g.radar.blips[0];
        uint32_t period;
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
        b->micro = 0u;
        b->hp = 30u;
        b->max_hp = 30u;
        b->lit = 1u;
        b->lit_age_ms = 0u;
        period = g.radar.beam_period_ms;
        {
            uint32_t step = wah_radar_blip_step_ms(&g, b); /* T-0111: 1475 мс */
            b->next_move_ms = g.radar.elapsed_ms + step;
            b->turns = 0u;
            /* Микро-шаги 1/4 кольца; движение своим таймером, независимо от луча */
            wah_radar_advance(&g, step);
            CHECK(g.radar.blips[0].ring == 0u && g.radar.blips[0].micro == 1u);
            wah_radar_advance(&g, step);
            CHECK(g.radar.blips[0].ring == 0u && g.radar.blips[0].micro == 2u);
            /* Один оборот: 4 микро-шага -> следующее кольцо */
            wah_radar_advance(&g, 2u * step);
            CHECK(g.radar.blips[0].ring == 1u);
            CHECK(g.radar.blips[0].micro == 0u);
            CHECK(g.radar.blips[0].lit == 1u);
            CHECK(g.radar.blips[0].lit_age_ms < 200u);
            CHECK(wah_radar_visible_count(&g) == 1u);
            /* T-0079c: блип горит, пока идёт к внутреннему кольцу (~5 с), не 1.8 с */
            wah_radar_advance(&g, 2000u);
            CHECK(g.radar.blips[0].active == 1u);
            CHECK(g.radar.blips[0].lit_age_ms > g.radar.fade_ms);
            CHECK(wah_radar_visible_count(&g) == 1u);
            /* T-0098: дошёл до ближнего кольца — виден всегда, не затухает. */
            {
                int guard = 0;
                while (g.radar.blips[0].ring < 2u && g.radar.blips[0].active &&
                       guard++ < 60) {
                    wah_radar_advance(&g, step);
                }
            }
            CHECK(g.radar.blips[0].active == 1u && g.radar.blips[0].ring == 2u);
            wah_radar_advance(&g, 2000u);
            CHECK(g.radar.blips[0].active == 1u);
            /* T-0111: на ближнем кольце — яркое состояние (2), лит может быть
             * пережжён лучом (возрождение), но цель всегда бьётся. */
            CHECK(wah_radar_blip_state(&g.radar, &g.radar.blips[0]) == 2u);
            CHECK(wah_radar_visible_count(&g) == 1u);
        }
        (void)period;
    }

    /* Блип доходит до центра и бьёт по AR; ПРОПУЩЕНО++ */
    {
        wah_blip *b = &g.radar.blips[0];
        b->ring = 2u; /* внутреннее кольцо при 3 кольцах */
        b->micro = 3u; /* последний микро-шаг до границы кольца */
        b->lit = 0u;
        b->lit_age_ms = 9999u;
        b->next_move_ms = g.radar.elapsed_ms + g.radar.beam_period_ms / 4u;
        b->turns = 0u;
    }
    {
        uint16_t armor_before = g.marine.armor;
        uint8_t th_before = g.marine.thirst;
        wah_radar_advance(&g, g.radar.beam_period_ms);
        CHECK(g.radar.blips[0].active == 1u || g.radar.missed == 1u);
        CHECK(g.radar.missed == 1u);
        CHECK(g.marine.armor < armor_before);
        CHECK(g.marine.thirst == (uint8_t)(th_before + 2u)); /* T-0117: прорыв +2 TH */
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

    /* T-0098: блипы быстрее на 18%, вплотную видно всегда, урон — вспышка 200 мс. */
    game_init(&g, 5u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    memset(g.radar.blips, 0, sizeof(g.radar.blips));
    g.radar.blip_count = 1u;
    g.radar.next_spawn_ms = 100000000u;
    g.radar.boss_at_ms = 0u;
    g.radar.boss_spawned = 1u;
    {
        wah_blip *b = &g.radar.blips[0];
        uint32_t step;
        uint32_t t0;

        b->active = 1u;
        b->kind = WAH_BLIP_SINGLE;
        b->ring = 0u;
        b->micro = 0u;
        b->hp = 30u;
        b->max_hp = 30u;
        b->lit = 1u;
        b->lit_age_ms = 0u;
        b->speed_pct = 100u;
        b->turns = 0u;
        /* 6500/4 = 1625 мс; T-0111 ×118/100 = 1917.5 → округл. вверх 1918 (медленнее). */
        CHECK(WAH_RADAR_STEP_SLOW_PCT == 118u);
        step = wah_radar_blip_step_ms(&g, b);
        CHECK(step == 1918u);
        b->next_move_ms = g.radar.elapsed_ms + step;
        t0 = g.radar.elapsed_ms;
        for (i = 0; i < 4; i++) {
            wah_radar_advance(&g, step);
        }
        CHECK(g.radar.blips[0].ring == 1u);
        CHECK(g.radar.elapsed_ms - t0 == 7672u); /* 4×1918 */
        /* Рота Смерти: ещё −20% к шагу (T-0072 сохранён). */
        g.marine.rank = WAH_RANK_DEATH_COMPANY;
        CHECK(wah_radar_blip_step_ms(&g, b) == (1918u * 4u) / 5u);
        g.marine.rank = WAH_RANK_SCOUT;
    }

    /* T-0137: ближний бой — ТОЛЬКО малое кольцо ring rings-1 (для 3 колец ring 2;
     * среднее кольцо ring 1 — ещё НЕ мили-зона, порог T-0111 rings-2 отменён). */
    {
        wah_blip *b = &g.radar.blips[0];
        b->ring = (uint8_t)(g.radar.rings - 2u);
        b->lit = 0u;
        b->lit_age_ms = 9999999u;
        CHECK(wah_radar_blip_point_blank(&g.radar, b) == 0u);
        b->ring = (uint8_t)(g.radar.rings - 1u);
        CHECK(wah_radar_blip_point_blank(&g.radar, b) == 1u);
        CHECK(wah_radar_blip_state(&g.radar, b) == 2u);
        b->ring = 0u;
        CHECK(wah_radar_blip_point_blank(&g.radar, b) == 0u);
        CHECK(wah_radar_blip_state(&g.radar, b) == 0u);
        b->ring = (uint8_t)(g.radar.rings - 1u);
    }

    /* Вплотную (ближнее кольцо): лит погашен, но блип виден всегда и ловится в цель. */
    {
        wah_blip *b = &g.radar.blips[0];
        b->ring = (uint8_t)(g.radar.rings - 1u);
        b->micro = 0u;
        b->lit = 0u;
        b->lit_age_ms = 9999999u;
        b->hp = 30u;
        b->next_move_ms = g.radar.elapsed_ms + 100000000u;
        CHECK(wah_radar_blip_point_blank(&g.radar, b) == 1u);
        CHECK(wah_radar_visible_count(&g) == 1u);
        CHECK(wah_radar_first_visible(&g) == b);
        g.radar.auspex_ms = 0u;
        CHECK(wah_radar_visible_count(&g) == 1u); /* и без ауспекса */
        wah_radar_advance(&g, 6000u);
        CHECK(g.radar.blips[0].active == 1u);
        CHECK(wah_radar_visible_count(&g) == 1u);
        /* T-0134 поправка 24.12: вплотную — мили-цель, не крестик: [B] по ней
         * = мили-удар (патрон/нагрев не тратятся), крестика нет. */
        g.radar.heat = 0u;
        g.radar.jammed = 0u;
        g.radar.beam_angle = g.radar.blips[0].angle; /* T-0104: луч на цель */
        CHECK(wah_combat_aim_target(&g) == -1);
        CHECK(wah_combat_melee_target(&g) == 0);
        {
            uint16_t ammo0 = g.radar.ammo;
            uint16_t heat0 = g.radar.heat;

            CHECK(wah_radar_press_b(&g) == 2); /* мили-удар, не выстрел */
            CHECK(g.radar.blips[0].hp < 30u && g.radar.blips[0].active == 1u);
            CHECK(g.radar.ammo == ammo0 && g.radar.heat == heat0);
        }
    }

    /* T-0133: трассер выстрела — 200 мс, гаснет по времени; база затухания 1300. */
    {
        wah_blip *b = &g.radar.blips[0];

        CHECK(WAH_RADAR_FADE_MS == 1300u);
        CHECK(WAH_RADAR_FADE_REF_MS == 1800u);
        CHECK(WAH_RADAR_TRACER_MS == 200u);
        CHECK(g.radar.fade_ms == 1300u);
        b->ring = 0u; /* T-0134 доп.: ring 1 — мили-цель (крестика нет), берём ring 0 */
        b->micro = 0u;
        b->hp = 100u;
        b->max_hp = 100u;
        b->angle = 90u;
        b->lit = 1u;
        b->lit_age_ms = 400u;
        b->next_move_ms = g.radar.elapsed_ms + 100000000u;
        b->active = 1u;
        g.radar.blip_count = 1u;
        g.radar.beam_angle = 90u;
        g.radar.auspex_ms = 0u;
        if (g.radar.ammo_max == 0u) {
            g.radar.ammo_max = 10u;
        }
        g.radar.ammo = g.radar.ammo_max;
        g.radar.heat = 0u;
        g.radar.jammed = 0u;
        g.radar.reload_until_ms = 0u;
        g.radar.shot_flash_ms = 0u;
        /* T-0149: оборот 6500 → 13000*1300/1800 = 9388 мс (было 7222 при 5000) */
        CHECK(wah_radar_blip_lit_ms(&g.radar, b) == 9388u);
        CHECK(wah_combat_aim_target(&g) == 0);
        CHECK(wah_combat_press_b(&g) > 0);
        CHECK(g.radar.shot_flash_ms == WAH_RADAR_TRACER_MS);
        CHECK(g.radar.shot_angle == 90u);
        CHECK(g.radar.shot_pos_milli == 0u);
        wah_radar_advance(&g, 100u);
        CHECK(g.radar.shot_flash_ms == 100u);
        wah_radar_advance(&g, 150u);
        CHECK(g.radar.shot_flash_ms == 0u);
    }

    /* Урон: вспышка 200 мс, гаснет по времени. */
    {
        uint16_t ar_before = g.marine.armor;
        g.radar.hit_flash_ms = 0u;
        wah_combat_damage_apply(&g, 15u);
        CHECK(g.marine.armor < ar_before || g.marine.hp < 100u);
        CHECK(g.radar.hit_flash_ms == WAH_HIT_FLASH_MS);
        CHECK(WAH_HIT_FLASH_MS == 200u);
        wah_radar_advance(&g, 100u);
        CHECK(g.radar.hit_flash_ms == 100u);
        wah_radar_advance(&g, 150u);
        CHECK(g.radar.hit_flash_ms == 0u);
    }

    return 0;
}
