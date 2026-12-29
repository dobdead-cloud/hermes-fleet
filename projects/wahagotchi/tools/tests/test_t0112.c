/* T-0112: жажда/Рота Смерти.
 * 1) срыв в Роту Смерти — только на барже: в вылазке/миссии/патруле RG=100 —
 *    флаг «на грани», превращения нет;
 * 2) новые ставки TH: фраг 0.05, парирование 4, прорыв 3 (Штурмовик ×1.2 вверх);
 * 3) проверка на барже — тот же бросок 75% (T-0071/T-0072 сохранены). */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "curse.h"
#include "game.h"
#include "mapmission.h"
#include "progression.h"
#include "radar.h"
#include "tick.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static void put_blip(wah_game *g, uint8_t ring, uint32_t hp)
{
    wah_blip *b = &g->radar.blips[0];

    memset(b, 0, sizeof(*b));
    b->active = 1u;
    b->kind = WAH_BLIP_SINGLE;
    b->ring = ring;
    b->lit = 1u;
    b->lit_age_ms = 0u;
    b->angle = 0u;
    b->hp = hp;
    b->max_hp = hp;
    b->micro = 0u;
    b->next_move_ms = g->radar.elapsed_ms + 60000u;
    b->turns = 0u;
    g->radar.blip_count = 1u;
    g->radar.next_spawn_ms = 100000000u;
    g->radar.boss_at_ms = 0u;
    g->radar.boss_spawned = 1u;
}

int main(void)
{
    wah_game g;
    int guard;
    int fell;

    /* --- 1. Срыв только на барже --- */
    game_init(&g, 7u, 1000u);
    g.marine.rage = 100u;
    g.state = ST_MAIN; /* баржа */
    CHECK(wah_curse_on_edge(&g) == 1);
    for (guard = 0; guard < 200 && g.marine.rank != WAH_RANK_DEATH_COMPANY; guard++) {
        g.marine.rage = 100u;
        (void)wah_curse_on_rage(&g);
    }
    CHECK(g.marine.rank == WAH_RANK_DEATH_COMPANY);
    CHECK(g.pendingDcScreen == 1u);

    /* Вылазка (ST_SORTIE, радар активен): RG=100 — только флаг */
    game_init(&g, 8u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    g.marine.rage = 100u;
    CHECK(wah_curse_on_edge(&g) == 1);
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);
    CHECK(wah_curse_check_rage_online(&g) == WAH_RAGE_CALM);
    wah_curse_add_rage_src(&g, 4, WAH_CURSE_SRC_BREACH); /* прорыв в бою */
    CHECK(g.marine.rage == 100u);
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);
    CHECK(g.marine.rank != WAH_RANK_DEATH_COMPANY);

    /* Миссия на карте (mapMission=1, state ST_MAIN): тоже только флаг */
    game_init(&g, 9u, 1000u);
    g.state = ST_MAIN;
    g.mapMission = 1u;
    g.marine.rage = 100u;
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);
    CHECK(wah_curse_check_rage_online(&g) == WAH_RAGE_CALM);
    CHECK(g.marine.rank != WAH_RANK_DEATH_COMPANY);
    g.mapMission = 0u;

    /* Патруль (активное действие PATROL): только флаг */
    game_init(&g, 10u, 1000u);
    g.state = ST_MAIN;
    g.marine.activeActionType = WAH_ACTION_PATROL;
    g.marine.rage = 100u;
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);
    CHECK(g.marine.rank != WAH_RANK_DEATH_COMPANY);
    g.marine.activeActionType = WAH_ACTION_NONE;

    /* ST_TITLE (до входа на баржу): не срывает, проверка только на Мостике */
    game_init(&g, 11u, 1000u);
    g.state = ST_TITLE;
    g.marine.rage = 100u;
    CHECK(wah_curse_on_rage(&g) == WAH_RAGE_CALM);

    /* Шанс срыва на барже сохранён: 75% (400 сидов) */
    fell = 0;
    for (guard = 1; guard <= 400; guard++) {
        game_init(&g, (uint64_t)guard * 7919u + 5u, 0u);
        g.state = ST_MAIN;
        g.marine.rage = 100u;
        if (wah_curse_on_rage(&g) == WAH_RAGE_FELL) {
            fell++;
        }
    }
    CHECK(fell > 240 && fell < 360);

    /* --- 2. Новые ставки TH --- */
    /* Фраг в вылазке (Скаут): +0.05 TH */
    game_init(&g, 12u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    put_blip(&g, 0u, 30u);
    CHECK(wah_radar_press_b(&g) == 1); /* крит 40 >= 30 → фраг */
    CHECK(g.radar.kills == 1u);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 5u); /* +0.05 */

    /* Штурмовик: фраг 0.05 ×1.2 вверх = 0.06 */
    game_init(&g, 13u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.xp = 1100u;
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    put_blip(&g, 0u, 30u);
    CHECK(wah_radar_press_b(&g) == 1);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 7u); /* T-0117: 6 ×1.10 (ранг 2) = 6.6 → 7 */

    /* Прорыв к центру: +2 TH (Скаут) — ставка T-0117 */
    game_init(&g, 14u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    put_blip(&g, 2u, 30u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.marine.thirst == 17u); /* 15 + 2 (T-0117) */

    /* Прорыв к центру у Штурмовика (окно парирования истекло):
     * T-0117: 2 × 1.2 вверх = 3 → 15 + 3 = 18 */
    game_init(&g, 15u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.xp = 1100u;
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    put_blip(&g, 2u, 30u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    wah_combat_parry_timeout(&g);
    CHECK(g.marine.thirst == 18u);

    /* Парирование: +1 TH (Штурмовик ×1.2 вверх = 2) — ставка T-0117 */
    game_init(&g, 16u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.xp = 1100u;
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    put_blip(&g, 2u, 30u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    CHECK(wah_combat_parry(&g) == 3);
    CHECK(g.marine.thirst == 17u); /* 15 + ceil(1×1.2) = 17 */

    /* T-0149 (владелец 29.12): выстрел в пустоту (без крестика) — не холостой:
     * +0.5 TH (WAH_CURSE_SRC_MISS), +1 RG, патрон и жар. Промах по тусклой цели
     * в луче — только heat и missed++ (T-0111), без TH. */
    game_init(&g, 17u, 1000u);
    wah_radar_start(&g, 2u, 1000u);
    g.state = ST_SORTIE;
    CHECK(wah_radar_press_b(&g) == 0); /* T-0149: выстрел в пустоту */
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 50u); /* +0.5 TH */

    /* Миссия на карте: 20 фрагов → +1.00 TH (по 0.05) */
    game_init(&g, 18u, 1000u);
    {
        wah_mission m;
        wah_mission_reward rw;

        memset(&m, 0, sizeof(m));
        m.mission_no = 1u;
        m.goal = WAH_GOAL_EXIT; /* не relic-цель: без гарантии реликвии */
        m.mission_done = 1u;
        m.kills = 20u;
        m.rng = 12345u;
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
        CHECK(g.marine.thirst == 16u && g.marine.thirstFrac == 0u); /* 15 + 1.00 */
    }

    /* --- 3. TH за вылазку не доходит до 100 --- */
    /* Типовая зачистка 2 мин (ставки T-0117): 20 фрагов + 3 прорыва +
     * 1 парирование + 5 промахов (Скаут) = 1.00 + 6 + 1 + 2.50 = 10.5 TH. */
    game_init(&g, 19u, 1000u);
    g.state = ST_SORTIE;
    wah_curse_add_thirst_centi_src(&g, 20 * 5, WAH_CURSE_SRC_FRAG);
    wah_curse_add_thirst_src(&g, 3 * 2, WAH_CURSE_SRC_BREACH);
    wah_curse_add_thirst_src(&g, 1, WAH_CURSE_SRC_PARRY);
    wah_curse_add_thirst_centi_src(&g, 5 * 50, WAH_CURSE_SRC_MISS);
    CHECK(g.marine.thirst == 25u && g.marine.thirstFrac == 50u); /* 15 + 10.5 */
    CHECK(g.marine.thirst < 100u);

    return 0;
}
