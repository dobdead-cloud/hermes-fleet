/* T-0121: реликвии v2 — 40 шт. по 4 тирам под реальные механики (RELICS_V2.md).
 * Проверки новых эффектов: идеальный прицел (DIM_NO_MISS), таймеры лечения/
 * ремонта/Молитвы, мгновенное завершение, эвакуация при 0 HP, окно парирования,
 * блок удара генокрада, урон патруля, Молитва с доп. Яростью, шанс реликвии в
 * патруле и миссии, сумма без слотов и кап шансов 75%. */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "curse.h"
#include "game.h"
#include "mapmission.h"
#include "model.h"
#include "patrol.h"
#include "progression.h"
#include "radar.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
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

static void no_spawns(wah_game *g)
{
    g->radar.next_spawn_ms = 100000000u;
    g->radar.boss_at_ms = 0u;
    g->radar.boss_spawned = 1u;
}

static void add_blip(wah_game *g, uint8_t kind, uint8_t ring, uint16_t hp, uint32_t lit_age)
{
    wah_blip *b = &g->radar.blips[0];
    memset(b, 0, sizeof(*b));
    b->active = 1u;
    b->kind = kind;
    b->ring = ring;
    b->hp = hp;
    b->max_hp = hp;
    b->phase = (kind == WAH_BLIP_PATRIARCH) ? 1u : 0u;
    b->lit = 1u;
    b->lit_age_ms = lit_age;
    b->next_move_ms = g->radar.elapsed_ms +
                      ((kind == WAH_BLIP_SHOOTER) ? g->radar.beam_period_ms
                                                  : g->radar.beam_period_ms / 4u);
    g->radar.blip_count = 1u;
}

static int start_radar(wah_game *g, uint8_t dur)
{
    g->state = ST_SORTIE;
    wah_radar_start(g, dur, 1000u);
    clear_blips(g);
    no_spawns(g);
    return g->radar.status == WAH_RADAR_ACTIVE;
}

/* Тусклая цель (ауспекс, вне окна яркости): b->lit = 0 + auspex_ms > 0. */
static void make_dim(wah_game *g)
{
    add_blip(g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
    g->radar.blips[0].lit = 0u;
    g->radar.blips[0].lit_age_ms = 0u;
    g->radar.auspex_ms = 3000u;
}

int main(void)
{
    wah_game g;
    int i;

    /* --- 1. Контент: 40 реликвий, 4 тира × 10 --- */
    CHECK(WCH_RELICS_COUNT == 40u);
    for (i = 0; i < 40; i++) {
        CHECK(wch_relics[i].tier == (uint8_t)(i / 10 + 1));
        CHECK(wch_relics[i].param_count >= 1u);
    }
    /* Новые ключи RELICS_V2 на своих реликвиях */
    CHECK(wch_relics[1].params[0].key == WCH_RP_AUSPEX_COOLDOWN_PCT &&
          wch_relics[1].params[0].value == -30);   /* #2 Треснувший ауспекс (T-0127) */
    CHECK(wch_relics[3].params[0].key == WCH_RP_TIMER_REPAIR_PCT &&
          wch_relics[3].params[0].value == -15);   /* #4 Инфопланшет (T-0127) */
    CHECK(wch_relics[6].params[0].key == WCH_RP_TIMER_HEAL_PCT &&
          wch_relics[6].params[0].value == -15);   /* #7 Фляга с амасеком (T-0127) */
    CHECK(wch_relics[10].params[0].key == WCH_RP_MELEE_BLOCK_PCT &&
          wch_relics[10].params[0].value == 15);   /* #11 Печать чистоты (T-0127) */
    CHECK(wch_relics[13].params[0].key == WCH_RP_TIMER_PRAYER_PCT &&
          wch_relics[13].params[0].value == -10);  /* #14 Резцовый нож */
    CHECK(wch_relics[16].params[0].key == WCH_RP_EVAC_CHANCE_PCT &&
          wch_relics[16].params[0].value == 15);   /* #17 Медальон Апотекария (T-0127) */
    CHECK(wch_relics[18].params[1].key == WCH_RP_PATROL_DAMAGE_REDUCE_PCT &&
          wch_relics[18].params[1].value == -10);  /* #19 Компас навигатора */
    CHECK(wch_relics[20].params[0].key == WCH_RP_PARRY_WINDOW_PCT &&
          wch_relics[20].params[0].value == 15);   /* #21 Клинок Чемпиона */
    CHECK(wch_relics[23].params[0].key == WCH_RP_PRAYER_RAGE_EXTRA &&
          wch_relics[23].params[0].value == 2);    /* #24 Чаша жреца */
    CHECK(wch_relics[34].params[0].key == WCH_RP_DIM_NO_MISS &&
          wch_relics[34].params[0].value == 1);    /* #35 Маска Героя */
    CHECK(wch_relics[38].params[0].key == WCH_RP_INSTANT_FINISH_PCT &&
          wch_relics[38].params[0].value == 15);   /* #39 Хроника */

    /* --- 2. Сумма всех полученных реликвий, слотов нет --- */
    game_init(&g, 1u, 0u);
    (void)wah_relic_unlock(&g.progress, 15u); /* +3% окно крита */
    CHECK(wah_relic_param_sum(&g.progress, WCH_RP_CRIT_WINDOW_BONUS_PCT) == 8);
    (void)wah_relic_unlock(&g.progress, 26u); /* +12% окно крита (T-0127) */
    CHECK(wah_relic_param_sum(&g.progress, WCH_RP_CRIT_WINDOW_BONUS_PCT) == 20);
    for (i = 0; i < 40; i++) {
        (void)wah_relic_unlock(&g.progress, (uint8_t)i);
    }
    CHECK(wah_relic_count(&g.progress) == 40u);
    CHECK(wah_relic_param_sum(&g.progress, WCH_RP_XP_BONUS_PCT) == 28); /* 3+5+20 */
    CHECK(wah_relic_param_sum(&g.progress, WCH_RP_HEAT_GAIN_PCT) == -65); /* −15 −50 */

    /* --- 3. Кап шансов 75% --- */
    CHECK(wah_relic_chance_cap(100) == 75);
    CHECK(wah_relic_chance_cap(75) == 75);
    CHECK(wah_relic_chance_cap(37) == 37);
    CHECK(wah_relic_chance_cap(-5) == 0);
    CHECK(wah_relic_chance_sum(&g.progress, WCH_RP_MELEE_BLOCK_PCT) == 15);
    CHECK(wah_relic_chance_sum(&g.progress, WCH_RP_EVAC_CHANCE_PCT) == 15);

    /* --- 4. Тусклая цель: база 50%, с Маской Героя (DIM_NO_MISS) — 100% --- */
    {
        int hits = 0;
        int misses = 0;

        for (i = 0; i < 400; i++) {
            game_init(&g, (uint64_t)(1000 + i), 1000u);
            CHECK(start_radar(&g, 2u));
            make_dim(&g);
            CHECK(wah_radar_blip_state(&g.radar, &g.radar.blips[0]) == 1u);
            (void)wah_radar_press_b(&g);
            if (g.radar.missed == 0u) {
                hits++;
            } else {
                misses++;
            }
        }
        CHECK(hits > 140 && hits < 260); /* ~50% */
        CHECK(misses > 140 && misses < 260);

        hits = 0;
        misses = 0;
        for (i = 0; i < 200; i++) {
            game_init(&g, (uint64_t)(5000 + i), 1000u);
            (void)wah_relic_unlock(&g.progress, 34u); /* #35 Маска Героя */
            CHECK(start_radar(&g, 2u));
            make_dim(&g);
            (void)wah_radar_press_b(&g);
            if (g.radar.missed == 0u) {
                hits++;
            } else {
                misses++;
            }
        }
        CHECK(hits == 200 && misses == 0); /* идеальный прицел: 0 промахов */
    }

    /* --- 5. Таймеры: лечение −5%, ремонт −5%, Молитва −10% --- */
    game_init(&g, 2u, 1000u);
    CHECK(game_ritual_repair_sec(&g, 10) == 60u);
    CHECK(game_ritual_apothecary_sec(&g, 10) == 60u);
    CHECK(game_ritual_art_duration_sec(&g, 6u) == 21600u);
    CHECK(game_ritual_art_duration_sec(&g, 12u) == 43200u);
    (void)wah_relic_unlock(&g.progress, 3u);  /* #4 −15% ремонт (T-0127) */
    (void)wah_relic_unlock(&g.progress, 6u);  /* #7 −15% лечение (T-0127) */
    (void)wah_relic_unlock(&g.progress, 13u); /* #14 −10% Молитва */
    CHECK(game_ritual_repair_sec(&g, 10) == 51u);
    CHECK(game_ritual_repair_sec(&g, 20) == 102u);
    CHECK(game_ritual_repair_sec(&g, 600) == 3060u); /* 3600 − 15% */
    CHECK(game_ritual_apothecary_sec(&g, 10) == 51u);
    CHECK(game_ritual_apothecary_sec(&g, 90) == 459u);
    CHECK(game_ritual_art_duration_sec(&g, 6u) == 19440u);  /* 6 ч − 10% */
    CHECK(game_ritual_art_duration_sec(&g, 12u) == 38880u); /* 12 ч − 10% */

    /* --- 6. Мгновенное завершение: 15% с Хроникой, 0 без неё --- */
    {
        int inst;

        game_init(&g, 3u, 1000u);
        inst = 0;
        for (i = 0; i < 200; i++) {
            inst += game_ritual_instant_roll(&g);
        }
        CHECK(inst == 0);
        (void)wah_relic_unlock(&g.progress, 38u); /* #39 Хроника +15% */
        inst = 0;
        for (i = 0; i < 500; i++) {
            inst += game_ritual_instant_roll(&g);
        }
        CHECK(inst > 40 && inst < 110); /* ~75 из 500 */
    }

    /* --- 7. Эвакуация при 0 HP в бою: 10% (после Дредноута) --- */
    {
        int evacs = 0;
        int dreads = 0;
        int deaths = 0;
        int out;

        for (i = 0; i < 300; i++) {
            game_init(&g, (uint64_t)(3000 + i), 1000u);
            (void)wah_relic_unlock(&g.progress, 16u); /* #17 Медальон +10% */
            CHECK(start_radar(&g, 2u));
            g.marine.hp = 0u;
            out = wah_progression_handle_zero_hp(&g);
            if (out == 1 && g.radar.status == WAH_RADAR_EVAC) {
                evacs++;
                CHECK(g.marine.hp == 1u); /* выживает с 1 HP */
                CHECK(g.report.valid == 1u && g.report.evac == 1u);
                CHECK(g.report.kind == WAH_REPORT_EVAC);
            } else if (out == 1) {
                dreads++;
            } else {
                deaths++;
            }
        }
        CHECK(evacs > 0 && evacs < 40);   /* ~7.5 из 300 (25% × 10%) */
        CHECK(dreads > 150);              /* ~75% саркофаг */
        CHECK(deaths > 20);

        /* Без реликвии эвакуации нет */
        evacs = 0;
        for (i = 0; i < 200; i++) {
            game_init(&g, (uint64_t)(4000 + i), 1000u);
            CHECK(start_radar(&g, 2u));
            g.marine.hp = 0u;
            out = wah_progression_handle_zero_hp(&g);
            if (out == 1 && g.radar.status == WAH_RADAR_EVAC) {
                evacs++;
            }
        }
        CHECK(evacs == 0);
    }

    /* --- 8. Окно парирования +15% --- */
    game_init(&g, 4u, 1000u);
    CHECK(wah_combat_parry_window_ms(&g) == 400u);
    (void)wah_relic_unlock(&g.progress, 20u); /* #21 Клинок Чемпиона +15% */
    CHECK(wah_combat_parry_window_ms(&g) == 460u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    CHECK(g.radar.parry_deadline_ms == g.radar.elapsed_ms + 460u);

    /* --- 9. Блок удара генокрада: 6% — удара нет, Жажда и Ярость + --- */
    {
        int blocked = 0;
        int hit = 0;

        for (i = 0; i < 400; i++) {
            uint16_t ar0;

            game_init(&g, (uint64_t)(6000 + i), 1000u);
            (void)wah_relic_unlock(&g.progress, 10u); /* #11 Печать чистоты */
            CHECK(start_radar(&g, 2u));
            add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
            ar0 = g.marine.armor;
            g.marine.thirst = 10u;
            g.marine.rage = 10u;
            wah_combat_center_attack(&g, 0u);
            if (g.marine.armor == ar0) {
                blocked++;
                CHECK(g.marine.thirst == 12u); /* Жажда всё равно +2 */
                CHECK(g.marine.rage == 12u);
            } else {
                hit++;
            }
        }
        CHECK(blocked > 5 && blocked < 60); /* ~24 из 400 */
        CHECK(hit > 340);

        /* без реликвии блокировки нет */
        blocked = 0;
        for (i = 0; i < 200; i++) {
            uint16_t ar0;

            game_init(&g, (uint64_t)(8000 + i), 1000u);
            CHECK(start_radar(&g, 2u));
            add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
            ar0 = g.marine.armor;
            wah_combat_center_attack(&g, 0u);
            if (g.marine.armor == ar0) {
                blocked++;
            }
        }
        CHECK(blocked == 0);
    }

    /* --- 10. Урон в патрулях −10% (и длительность −5%) ---
     * В отчёт идёт ar_dmg + фиксированный износ 12 за 1 ч (PATROL_LOAD_AR[1]),
     * режется только случайная часть: (ar−12)×0.9 + 12. */
    {
        int n_less = 0;

        for (i = 0; i < 100; i++) {
            uint32_t ar_plain, ar_red, rand_part, expect;
            uint32_t dur_plain;

            game_init(&g, (uint64_t)(700 + i), 1000u);
            dur_plain = game_patrol_duration_sec(&g, 1u);
            CHECK(wah_patrol_start(&g, 1u, 1000u) == 0);
            wah_patrol_complete(&g);
            ar_plain = g.report.ar_dmg;
            CHECK(ar_plain > 12u);

            game_init(&g, (uint64_t)(700 + i), 1000u);
            (void)wah_relic_unlock(&g.progress, 18u); /* #19 Компас навигатора */
            CHECK(game_patrol_duration_sec(&g, 1u) == dur_plain * 95u / 100u);
            CHECK(wah_patrol_start(&g, 1u, 1000u) == 0);
            wah_patrol_complete(&g);
            ar_red = g.report.ar_dmg;
            rand_part = ar_plain - 12u;
            expect = (rand_part * 90u + 50u) / 100u + 12u;
            CHECK(ar_red == expect);
            CHECK(ar_red <= ar_plain);
            if (ar_red < ar_plain) {
                n_less++;
            }
        }
        CHECK(n_less > 0);
    }

    /* --- 11. Молитва: доп. −2 (6 ч) / −5 (12 ч) Ярости --- */
    game_init(&g, 12u, 1000u);
    CHECK(game_prayer_rg_relief(&g, 6u) == 5);
    CHECK(game_prayer_rg_relief(&g, 12u) == 12);
    (void)wah_relic_unlock(&g.progress, 23u); /* #24 Чаша жреца */
    CHECK(game_prayer_rg_relief(&g, 6u) == 7);
    CHECK(game_prayer_rg_relief(&g, 12u) == 17);

    /* --- 12. Шанс реликвии в патруле: аддитивно +5 п.п. (Кровь «Греха», T-0127) --- */
    {
        int found_plain = 0;
        int found_bonus = 0;

        for (i = 0; i < 200; i++) {
            game_init(&g, (uint64_t)(9000 + i), 1000u);
            CHECK(wah_patrol_start(&g, 1u, 1000u) == 0);
            wah_patrol_complete(&g);
            if (g.report.relic >= 0) {
                found_plain++;
            }
            game_init(&g, (uint64_t)(9000 + i), 1000u);
            (void)wah_relic_unlock(&g.progress, 29u); /* #30 Кровь +15% патруль */
            CHECK(wah_patrol_start(&g, 1u, 1000u) == 0);
            wah_patrol_complete(&g);
            if (g.report.relic >= 0) {
                found_bonus++;
            }
        }
        CHECK(found_plain > 0 && found_plain < 50);   /* ~10% (1 ч) */
        CHECK(found_bonus > found_plain + 4);         /* +5 п.п. → ~15% */
    }

    /* --- 13. Шанс реликвии в миссии: 15% → 18% с Когитатором (+3 п.п., T-0127) --- */
    {
        int granted_plain = 0;
        int granted_bonus = 0;

        for (i = 0; i < 200; i++) {
            wah_mission m;
            wah_mission_reward rw;

            game_init(&g, (uint64_t)(11000 + i), 0u);
            memset(&m, 0, sizeof(m));
            m.rng = (uint32_t)(i + 1);
            m.mission_no = 1u;
            m.mission_done = 1u;
            m.goal = WAH_GOAL_EXIT; /* не OBJECT_EXIT — шанс, не гарантия */
            CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
            if (rw.relic >= 0) {
                granted_plain++;
            }
            game_init(&g, (uint64_t)(11000 + i), 0u);
            (void)wah_relic_unlock(&g.progress, 22u); /* #23 Когитатор +8 */
            memset(&m, 0, sizeof(m));
            m.rng = (uint32_t)(i + 1);
            m.mission_no = 1u;
            m.mission_done = 1u;
            m.goal = WAH_GOAL_EXIT;
            CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
            if (rw.relic >= 0) {
                granted_bonus++;
            }
        }
        CHECK(granted_plain > 10 && granted_plain < 50); /* ~15% */
        CHECK(granted_bonus > granted_plain + 2);        /* ~18% */
    }

    printf("ok, T-0121 relics v2: 40 шт., DIM_NO_MISS, таймеры, эвакуация, "
           "парир. окно, блок, патруль, Молитва, шансы/кап\n");
    return 0;
}
