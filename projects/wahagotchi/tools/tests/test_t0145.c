/* T-0145 (TZ_V10 §1 Слой A): перки рангов — таблица rank_perk[7] и работа
 * каждого перка в бою на карте. */
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "loadout.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "mapwalk.h"
#include "model.h"
#include "rankperk.h"

static int fails = 0;
static int checks = 0;

#define CHECK(cond)                                                           \
    do {                                                                      \
        checks++;                                                             \
        if (!(cond)) {                                                        \
            fails++;                                                          \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
        }                                                                     \
    } while (0)

static const char ROWS[] =
    "##############"
    "#....+.......#"
    "#....#.......#"
    "#....#.......#"
    "#............#"
    "#............#"
    "##############";

static const wah_map_def MAP = {
    "perks", 14u, 7u, ROWS,
    1u, { { 1u, 1u, 1u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u
};

static void put_mob(wah_mission *m, int idx, int x, int y)
{
    m->mobs[idx].alive = 1u;
    m->mobs[idx].x = (uint8_t)x;
    m->mobs[idx].y = (uint8_t)y;
    if ((int)m->mob_count < idx + 1) {
        m->mob_count = (uint8_t)(idx + 1);
    }
    m->wave_total = m->mob_count;
    m->wave_spawned = m->mob_count;
    m->wave_alive = m->mob_count;
    m->phase = WAH_WAVE_HUNT;
    m->timer_ms = 100000.0;
}

static void fix_mob(wah_battle *b, wah_mission *m, int idx, int hp)
{
    b->mob_seen = m->mob_count;
    if (idx >= 0 && idx < (int)WAH_MAP_MAX_ALIENS) {
        b->hp[idx] = (uint16_t)hp;
    }
}

/* Свежий бой ранга rank (0..6) или 0xFF-перк через lo_rank. */
static void setup(int lo_rank, wah_battle *b, wah_mission *m, wah_walk *w,
                  wah_game *g)
{
    wah_loadout lo;
    wah_relic_effect re;

    memset(&re, 0, sizeof(re));
    CHECK(wah_walk_init(w, &MAP) == 1);
    game_init(g, 42u, 0u);
    wah_loadout_default(&lo, (lo_rank < 7) ? lo_rank : (int)WAH_RANK_SCOUT);
    if (lo_rank >= 7) {
        lo.rank = (uint8_t)lo_rank;
    }
    wah_battle_init(b, &MAP, 1u);
    wah_battle_apply_loadout(b, &lo, &re);
    CHECK(wah_mission_init(m, &MAP, 1, 1u) == 1);
}

static void test_table(void)
{
    int r;

    CHECK(WAH_PERK_RANKS == 7);
    for (r = 0; r < WAH_PERK_RANKS; r++) {
        CHECK(wah_rank_perk[r].type != (uint8_t)WAH_PERK_NONE);
    }
    /* Скаут 1–5: окно ИДЕАЛА +25%. */
    CHECK(wah_perk_has(WAH_RANK_SCOUT, WAH_PERK_AIM_WINDOW_PCT) == 1);
    CHECK(wah_perk_param(WAH_RANK_SCOUT, WAH_PERK_AIM_WINDOW_PCT) == 25);
    /* Опустошитель 6–10: очередь 2. */
    CHECK(wah_perk_param(WAH_RANK_DEVASTATOR, WAH_PERK_BURST) == 2);
    /* Штурмовик 11–15: мили-удар по 2 соседним целям. */
    CHECK(wah_perk_param(WAH_RANK_STORMTROOPER, WAH_PERK_MELEE_CLEAVE) == 2);
    /* Тактик 16–20: окно ИДЕАЛА +30%. */
    CHECK(wah_perk_param(WAH_RANK_TACTICAL, WAH_PERK_AIM_WINDOW_PCT) == 30);
    /* Сержант 21–25: каждый 3-й идеальный подряд ×2; ответ на парирование +25%. */
    CHECK(wah_perk_param(WAH_RANK_SERGEANT, WAH_PERK_IDEAL_STREAK_CRIT) == 3);
    CHECK(wah_perk_param(WAH_RANK_SERGEANT, WAH_PERK_PARRY_REPLY_PCT) == 25);
    /* Терминатор 26–30: −20% входящего урона. */
    CHECK(wah_perk_param(WAH_RANK_TERMINATOR, WAH_PERK_ARMOR_TAKEN_PCT) == -20);
    /* Сангвинарная гвардия 31–35: комбо, шаг 25%. */
    CHECK(wah_perk_param(WAH_RANK_SANGUINARY_GUARD, WAH_PERK_MELEE_COMBO) == 25);
    /* Вне 0..6 перков нет. */
    CHECK(wah_perk_param(7, WAH_PERK_MELEE_COMBO) == 0);
    CHECK(wah_perk_param(8, WAH_PERK_AIM_WINDOW_PCT) == 0);
    CHECK(wah_perk_param(-1, WAH_PERK_BURST) == 0);
    CHECK(wah_perk_has(7, WAH_PERK_MELEE_COMBO) == 0);
}

static void test_aim_window(void)
{
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    double d;

    setup(WAH_RANK_SCOUT, &b, &m, &w, &g);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 8.74 && d < 8.76); /* 7 × 1.25 */
    setup(WAH_RANK_TACTICAL, &b, &m, &w, &g);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 9.09 && d < 9.11); /* 7 × 1.30 */
    setup(WAH_RANK_DEVASTATOR, &b, &m, &w, &g);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 6.99 && d < 7.01);
    setup(WAH_RANK_SERGEANT, &b, &m, &w, &g);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 6.99 && d < 7.01);
    setup(WAH_RANK_TERMINATOR, &b, &m, &w, &g);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 6.99 && d < 7.01);
    /* Рота Смерти (7) — перков таблицы нет. */
    setup(WAH_RANK_DEATH_COMPANY, &b, &m, &w, &g);
    CHECK(b.perk_rank == (uint8_t)WAH_PERK_RANK_NONE);
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 6.99 && d < 7.01);
    /* Без сбора (use_loadout = 0) — старые числа 7 %. */
    b.use_loadout = 0u;
    d = wah_battle_aim_ideal_pct(&b);
    CHECK(d > 6.99 && d < 7.01);
}

static void test_devastator_burst(void)
{
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;

    setup(WAH_RANK_DEVASTATOR, &b, &m, &w, &g);
    put_mob(&m, 0, 4, 1);
    fix_mob(&b, &m, 0, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    /* даже если ствол даёт очередь 1 — перк Опустошителя даёт 2. */
    b.w_burst = 1;
    b.heat = 0.0;
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.burst_left == 1);
    /* Скаут — очереди нет. */
    setup(WAH_RANK_SCOUT, &b, &m, &w, &g);
    put_mob(&m, 0, 4, 1);
    fix_mob(&b, &m, 0, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.w_burst = 1;
    b.heat = 0.0;
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.burst_left == 0);
}

static void test_stormtrooper_cleave(void)
{
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    uint16_t h0;
    uint16_t h1;
    int base;

    /* Штурмовик: два генокрада по соседним тайлам — удар бьёт по обоим. */
    setup(WAH_RANK_STORMTROOPER, &b, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    put_mob(&m, 1, 1, 2);
    fix_mob(&b, &m, 0, 1000);
    fix_mob(&b, &m, 1, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    b.melee_cd_ms = 0.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    base = b.w_melee_damage;
    h0 = b.hp[0];
    h1 = b.hp[1];
    CHECK((int)(1000u - h0) == base);
    CHECK((int)(1000u - h1) == base);

    /* Скаут: бьёт только основную цель. */
    setup(WAH_RANK_SCOUT, &b, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    put_mob(&m, 1, 1, 2);
    fix_mob(&b, &m, 0, 1000);
    fix_mob(&b, &m, 1, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    b.melee_cd_ms = 0.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.hp[0] < 1000u);
    CHECK(b.hp[1] == 1000u);
}

static void test_sergeant(void)
{
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int base;
    int i;
    int dmg;

    setup(WAH_RANK_SERGEANT, &b, &m, &w, &g);
    base = b.w_damage;
    CHECK(base > 0);
    put_mob(&m, 0, 4, 1);
    fix_mob(&b, &m, 0, 10000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    /* 1-й идеальный — ×1.5; 2-й — ×1.5; 3-й — ×2; 4-й — снова ×1.5. */
    for (i = 1; i <= 4; i++) {
        uint16_t before = b.hp[0];

        b.heat = 0.0;
        CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
        dmg = (int)(before - b.hp[0]);
        if (i == 3) {
            CHECK(dmg == base * 2);
        } else {
            CHECK(dmg == base * 3 / 2);
        }
        CHECK(b.ideal_streak == (uint8_t)i);
    }
    /* Не идеальный выстрел сбрасывает серию. */
    b.heat = 0.0;
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.ideal_streak == 0u);
    /* После сброса счёт снова с 1: два идеальных ×1.5, третий ×2. */
    b.heat = 0.0;
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
    CHECK(b.ideal_streak == 1u);
    b.heat = 0.0;
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
    CHECK(b.ideal_streak == 2u);
    {
        uint16_t before = b.hp[0];

        b.heat = 0.0;
        CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
        CHECK((int)(before - b.hp[0]) == base * 2);
    }

    /* Ответ после парирования +25% урона (у Сержанта). */
    setup(WAH_RANK_SERGEANT, &b, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    fix_mob(&b, &m, 0, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    b.melee_cd_ms = 0.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    base = b.w_melee_damage;
    CHECK((int)(1000u - b.hp[0]) == (base * 125 + 99) / 100);
}

static void test_terminator_armor(void)
{
    wah_battle b;
    wah_battle b2;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int i;

    setup(WAH_RANK_TERMINATOR, &b, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    fix_mob(&b, &m, 0, 5000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    for (i = 0; i < 12; i++) {
        /* промах парирования: окно истекло — удар 8..12, ×0.8 по броне. */
        b.parry_active = 1u;
        b.parry_target = 0;
        b.parry_ms = 10.0;
        b.atk_ms[0] = 0.0;
        (void)wah_battle_update(&b, &m, &w, &g, 20.0, 1, 1);
        m.mobs[0].x = 2u;
        m.mobs[0].y = 1u;
        b.hp[0] = 5000u;
    }
    CHECK(b.mob_hits == 12u);
    /* Каждый удар 8..12 → 6..9 (80% вниз). */
    CHECK(b.dmg_taken >= (uint32_t)(6 * 12));
    CHECK(b.dmg_taken <= (uint32_t)(9 * 12));

    /* Тот же seed у Скаута — урона строго больше. */
    setup(WAH_RANK_SCOUT, &b2, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    fix_mob(&b2, &m, 0, 5000);
    (void)wah_battle_update(&b2, &m, &w, &g, 10.0, 1, 1);
    for (i = 0; i < 12; i++) {
        b2.parry_active = 1u;
        b2.parry_target = 0;
        b2.parry_ms = 10.0;
        b2.atk_ms[0] = 0.0;
        (void)wah_battle_update(&b2, &m, &w, &g, 20.0, 1, 1);
        m.mobs[0].x = 2u;
        m.mobs[0].y = 1u;
        b2.hp[0] = 5000u;
    }
    CHECK(b2.mob_hits == 12u);
    CHECK(b.dmg_taken < b2.dmg_taken);
}

static void test_sg_combo(void)
{
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int base;
    int i;
    int combo_exp[6] = { 100, 125, 150, 175, 200, 200 };

    setup(WAH_RANK_SANGUINARY_GUARD, &b, &m, &w, &g);
    base = b.w_melee_damage;
    CHECK(base > 0);
    put_mob(&m, 0, 2, 1);
    fix_mob(&b, &m, 0, 10000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_melee_combo_pct(&b) == 100);
    for (i = 0; i < 6; i++) {
        uint16_t before = b.hp[0];
        int exp;

        CHECK(wah_battle_melee_combo_pct(&b) == combo_exp[i]);
        b.parry_active = 1u;
        b.parry_target = 0;
        b.parry_ms = 400.0;
        b.melee_cd_ms = 0.0;
        CHECK(wah_battle_press_b(&b, &m, &g) == 1);
        exp = combo_exp[i];
        if (exp == 100) {
            CHECK((int)(before - b.hp[0]) == base);
        } else {
            CHECK((int)(before - b.hp[0]) == (base * exp + 99) / 100);
        }
        b.hp[0] = 10000u;
    }
    CHECK(wah_battle_melee_combo_pct(&b) == 200); /* максимум 2.0 */
    /* Промах парирования (окно истекло) сбрасывает комбо. */
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 10.0;
    b.atk_ms[0] = 0.0;
    (void)wah_battle_update(&b, &m, &w, &g, 20.0, 1, 1);
    CHECK(b.parry_combo == 0u);
    CHECK(wah_battle_melee_combo_pct(&b) == 100);

    /* У Скаута комбо нет. */
    setup(WAH_RANK_SCOUT, &b, &m, &w, &g);
    put_mob(&m, 0, 2, 1);
    fix_mob(&b, &m, 0, 1000);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    for (i = 0; i < 3; i++) {
        b.parry_active = 1u;
        b.parry_target = 0;
        b.parry_ms = 400.0;
        b.melee_cd_ms = 0.0;
        CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    }
    CHECK(b.parry_combo == 0u);
    CHECK(wah_battle_melee_combo_pct(&b) == 100);
}

int main(void)
{
    test_table();
    test_aim_window();
    test_devastator_burst();
    test_stormtrooper_cleave();
    test_sergeant();
    test_terminator_armor();
    test_sg_combo();
    printf("PASS: checks=%d fails=%d\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
