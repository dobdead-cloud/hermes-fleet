/* T-0084: тест боя на карте (core/mapbattle.c). */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "game.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "mapwalk.h"
#include "model.h"

static int fails = 0;
static int checks = 0;

#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fails++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
    } \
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
    "battle", 14u, 7u, ROWS,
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

static void run_b(wah_battle *b, wah_mission *m, wah_walk *w, wah_game *g,
                  int ms, int step, int px, int py)
{
    int t;

    for (t = 0; t < ms; t += step) {
        wah_battle_update(b, m, w, g, (double)step, px, py);
    }
}

/* Прогон с прибитым к месту мобом (чтобы мерить heat без сближения). */
static void run_pinned(wah_battle *b, wah_mission *m, wah_walk *w, wah_game *g,
                       int ms, int step, int px, int py, int mx, int my)
{
    int t;

    for (t = 0; t < ms; t += step) {
        if (m->mob_count > 0u && m->mobs[0].alive) {
            m->mobs[0].x = (uint8_t)mx;
            m->mobs[0].y = (uint8_t)my;
        }
        b->step_ms[0] = 0.0; /* не даём мобу шагнуть в этом тике */
        wah_battle_update(b, m, w, g, (double)step, px, py);
        if (m->mob_count > 0u && m->mobs[0].alive) {
            m->mobs[0].x = (uint8_t)mx;
            m->mobs[0].y = (uint8_t)my;
        }
    }
}

static void test_los(void)
{
    wah_walk w;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(w.door_count == 1u);
    CHECK(w.door_x[0] == 5u && w.door_y[0] == 1u);
    CHECK(wah_walk_door_closed(&w, 5, 1) == 0); /* по умолчанию открыта */
    CHECK(wah_battle_los(&MAP, &w, 1, 1, 10, 1) == 1);
    CHECK(wah_battle_los(&MAP, &w, 4, 2, 6, 2) == 0); /* стена (5,2) */
    w.door_closed[0] = 1u;
    CHECK(wah_battle_los(&MAP, &w, 1, 1, 10, 1) == 0); /* закрытая дверь */
    CHECK(wah_battle_los(&MAP, &w, 1, 1, 1, 1) == 1);
    CHECK(wah_battle_los(&MAP, &w, 1, 4, 12, 4) == 1); /* нижний коридор */
    CHECK(wah_battle_los(&MAP, &w, 1, 1, 12, 12) == 0); /* за картой */
}

static void test_bfs(void)
{
    wah_walk w;
    wah_battle b;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_build_dist(&b, &w, 1, 1);
    CHECK(b.dist[1 * 14 + 1] == 0);
    CHECK(b.dist[1 * 14 + 10] == 9); /* дверь открыта: 9 шагов */
    CHECK(b.dist[4 * 14 + 1] == 3);
    CHECK(b.dist[5 * 14 + 12] == 15);

    w.door_closed[0] = 1u;
    b.dist_ok = 0u;
    wah_battle_build_dist(&b, &w, 1, 1);
    CHECK(b.dist[1 * 14 + 5] == 7);  /* (4,1)=3 + дверь 4 */
    CHECK(b.dist[1 * 14 + 10] == 12); /* 7 + 5 */
    CHECK(b.dist[4 * 14 + 1] == 3);  /* обход по низу: 3 */

    /* Пересчёт при смене двери делает сам update (подпись). */
    wah_battle_init(&b, &MAP, 1u);
    {
        wah_mission m;

        (void)wah_mission_init(&m, &MAP, 1, 1u);
        w.door_closed[0] = 1u;
        wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
        CHECK(b.dist[1 * 14 + 10] == 12);
        w.door_closed[0] = 0u;
        wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
        CHECK(b.dist[1 * 14 + 10] == 9);
    }
}

static void test_autofire(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;

    game_init(&g, 42u, 0u);
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1); /* T-0115: dx=3 — в LOS, в радиусе 3 */
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 10, 10, 1, 1, 4, 1);
    b.hp[0] = 500u;

    /* T-0100: выстрел раз в 1.1 с по ближайшему в LOS. */
    run_pinned(&b, &m, &w, &g, 1000, 10, 1, 1, 4, 1); /* t=1010 */
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 100, 10, 1, 1, 4, 1); /* t=1110 — 1.1 с */
    CHECK(b.shots == 1);
    CHECK(b.heat > 7.0 && b.heat < 9.0); /* +8 за выстрел, охлаждение 8/с */
    CHECK(b.hp[0] == (uint16_t)(500 - wah_combat_weapon(wah_marine_base_rank(&g.marine))->damage));
    CHECK(b.crits == 0); /* моб в видимости давно (> 0.3 с) */
    run_pinned(&b, &m, &w, &g, 1000, 10, 1, 1, 4, 1); /* t=2110 */
    CHECK(b.shots == 1);
    run_pinned(&b, &m, &w, &g, 100, 10, 1, 1, 4, 1); /* t=2210 — второй через 1.1 с */
    CHECK(b.shots == 2);

    /* T-0115: вне радиуса ствола (3 тайла) — молчит. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 6, 4); /* dx=5 от (1,4) — вне радиуса 3 */
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 1500, 100, 1, 4, 6, 4);
    b.hp[0] = 500u;
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 1200, 100, 1, 4, 4, 4); /* dx=3 — выстрел */
    CHECK(b.shots >= 1);
}

static void test_overheat(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;
    uint32_t shots0;

    game_init(&g, 42u, 0u);
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 4); /* T-0115: dx=3 */
    wah_battle_init(&b, &MAP, 1u);
    run_b(&b, &m, &w, &g, 10, 10, 1, 4);
    b.hp[0] = 1000u;

    /* heat до 100 -> ПЕРЕГРЕВ 6 с (T-0100: выстрел раз в 1.1 с, heat +8). */
    run_pinned(&b, &m, &w, &g, 1000, 10, 1, 4, 4, 4); /* beam 1010 */
    b.heat = 99.0;
    run_pinned(&b, &m, &w, &g, 100, 10, 1, 4, 4, 4); /* выстрел на 1.1 с */
    CHECK(b.overheats == 1u);
    CHECK(b.heat == 100.0);
    CHECK(b.overheat_ms > 0.0 && b.overheat_ms <= WAH_BATTLE_OVERHEAT_MS);
    CHECK(wah_battle_heat_pct(&b) == 100);

    /* Пока ПЕРЕГРЕВ — выстрелов нет. */
    shots0 = b.shots;
    run_pinned(&b, &m, &w, &g, 5800, 100, 1, 4, 4, 4);
    CHECK(b.shots == shots0);
    CHECK(b.overheat_ms > 0.0);
    run_pinned(&b, &m, &w, &g, 300, 100, 1, 4, 4, 4);
    CHECK(b.overheat_ms == 0.0);
    CHECK(b.heat == 0.0);
    /* после ПЕРЕГРЕВА автоогонь снова работает */
    run_pinned(&b, &m, &w, &g, 1300, 100, 1, 4, 4, 4);
    CHECK(b.shots > shots0);
}

static void test_cooling(void)
{
    wah_walk w;
    wah_mission m;
    wah_battle b;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    wah_battle_init(&b, &MAP, 1u);
    run_b(&b, &m, &w, NULL, 10, 10, 1, 4);

    /* Пассивное охлаждение 8/с. */
    b.heat = 50.0;
    run_b(&b, &m, &w, NULL, 1000, 100, 1, 4);
    CHECK(b.heat > 41.5 && b.heat < 42.5);

    /* Рычаг 1: «ОХЛАДИТЬ» — 20/с, автоогонь выключен. */
    CHECK(wah_battle_toggle_cooling(&b) == 1);
    CHECK(b.cooling == 1u);
    b.heat = 50.0;
    run_b(&b, &m, &w, NULL, 1000, 100, 1, 4);
    CHECK(b.heat > 29.5 && b.heat < 30.5);
    CHECK(wah_battle_toggle_cooling(&b) == 0);
    CHECK(b.cooling == 0u);

    /* В «ОХЛАДИТЬ» автоогонь молчит даже при цели в LOS. */
    {
        wah_game g;
        wah_mission m2;
        int i;

        game_init(&g, 42u, 0u);
        CHECK(wah_mission_init(&m2, &MAP, 1, 1u) == 1);
        put_mob(&m2, 0, 4, 1);
        wah_battle_init(&b, &MAP, 1u);
        run_b(&b, &m2, &w, &g, 10, 10, 1, 1);
        b.hp[0] = 500u;
        (void)wah_battle_toggle_cooling(&b);
        for (i = 0; i < 30; i++) {
            run_pinned(&b, &m2, &w, &g, 100, 100, 1, 1, 4, 1);
        }
        CHECK(b.shots == 0);
        (void)wah_battle_toggle_cooling(&b);
        run_pinned(&b, &m2, &w, &g, 1300, 100, 1, 1, 4, 1);
        CHECK(b.shots >= 1);
    }
}

static void test_movement(void)
{
    wah_walk w;
    wah_mission m;
    wah_battle b;
    int seed;
    int saw_a = 0;
    int saw_b = 0;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 10, 1);
    wah_battle_init(&b, &MAP, 1u);
    (void)wah_battle_toggle_cooling(&b);
    run_b(&b, &m, &w, NULL, 400, 100, 1, 1);
    CHECK(m.mobs[0].x == 10 && m.mobs[0].y == 1); /* 0.45 с ещё не прошло */
    run_b(&b, &m, &w, NULL, 100, 100, 1, 1);
    CHECK(m.mobs[0].x == 9 && m.mobs[0].y == 1); /* шаг 1 тайл / 0.45 с */
    run_b(&b, &m, &w, NULL, 400, 100, 1, 1);
    CHECK(m.mobs[0].x == 8 && m.mobs[0].y == 1);

    /* Занятый тайл — ждать 0.2 с. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 10, 1);
    put_mob(&m, 1, 9, 1);
    wah_battle_init(&b, &MAP, 1u);
    (void)wah_battle_toggle_cooling(&b);
    run_b(&b, &m, &w, NULL, 500, 100, 1, 1);
    CHECK(m.mobs[0].x == 10); /* ждёт: тайл (9,1) был занят */
    CHECK(m.mobs[1].x == 8);  /* передний ушёл */
    CHECK(b.waits >= 1u);
    run_b(&b, &m, &w, NULL, 200, 100, 1, 1);
    CHECK(m.mobs[0].x == 9);  /* 0.2 с прошло — пошёл */

    /* Равенство расстояний — кубик: заходят с разных сторон. */
    for (seed = 1; seed <= 30; seed++) {
        CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
        put_mob(&m, 0, 4, 5); /* от игрока (2,4): dist=3, соседи (3,5) и (4,4) по dist=2 */
        wah_battle_init(&b, &MAP, (uint32_t)seed);
        (void)wah_battle_toggle_cooling(&b);
        run_b(&b, &m, &w, NULL, 500, 100, 2, 4);
        CHECK((m.mobs[0].x == 3 && m.mobs[0].y == 5) ||
              (m.mobs[0].x == 4 && m.mobs[0].y == 4));
        if (m.mobs[0].x == 3 && m.mobs[0].y == 5) {
            saw_a = 1;
        } else {
            saw_b = 1;
        }
    }
    CHECK(saw_a && saw_b); /* оба варианта встречаются — кубик работает */
}

static void test_door_break(void)
{
    wah_walk w;
    wah_mission m;
    wah_battle b;
    int t;
    int opened_at = -1;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    w.door_closed[0] = 1u;
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 10, 1);
    wah_battle_init(&b, &MAP, 1u);
    (void)wah_battle_toggle_cooling(&b);
    for (t = 0; t < 9000; t += 50) {
        wah_battle_update(&b, &m, &w, NULL, 50.0, 1, 1);
        if (w.door_closed[0] == 0u) {
            opened_at = t;
            break;
        }
    }
    CHECK(opened_at > 0);
    CHECK(b.doors_broken == 1u);
    CHECK(b.door_need[0] >= WAH_BATTLE_DOOR_HITS_MIN &&
          b.door_need[0] <= WAH_BATTLE_DOOR_HITS_MAX);
    /* дошёл до двери (4 шага = 1.8 с) + 3..5 ударов по 0.8 с */
    CHECK(opened_at >= 1800 + (int)(WAH_BATTLE_DOOR_HITS_MIN * WAH_BATTLE_DOOR_HIT_MS) - 100);
    CHECK(opened_at <= 1800 + (int)(WAH_BATTLE_DOOR_HITS_MAX * WAH_BATTLE_DOOR_HIT_MS) + 200);
}

static int run_until_parry(wah_battle *b, wah_mission *m, wah_walk *w, wah_game *g,
                           int px, int py, int max_ms)
{
    int t;

    for (t = 0; t < max_ms; t += 100) {
        wah_battle_update(b, m, w, g, 100.0, px, py);
        if (b->parry_active) {
            return 1;
        }
    }
    return 0;
}

static void test_melee(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;
    int wdmg;
    int before;
    int lost;

    game_init(&g, 42u, 0u);
    wdmg = (int)wah_combat_weapon(wah_marine_base_rank(&g.marine))->damage;
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 2, 1); /* соседний тайл */
    wah_battle_init(&b, &MAP, 1u);

    run_b(&b, &m, &w, &g, 900, 100, 1, 1);
    CHECK(b.parry_active == 0u); /* T-0113: укус раз в 1.4 с */
    CHECK(run_until_parry(&b, &m, &w, &g, 1, 1, 900) == 1); /* T-0113: до 1.4 с */
    CHECK(b.parry_target == 0);
    /* Автоогонь молчит, пока рядом враг. */
    CHECK(b.shots == 0);

    /* T-0113: окно 0.8 с истекло — удар 8..12 в AR/HP. */
    before = (int)g.marine.armor + (int)g.marine.hp;
    run_b(&b, &m, &w, &g, 300, 100, 1, 1);
    CHECK(b.parry_active == 1u);
    CHECK(b.mob_hits == 0u);
    run_b(&b, &m, &w, &g, 300, 100, 1, 1); /* 0.6 с < 0.8 с — ещё окно */
    CHECK(b.parry_active == 1u && b.mob_hits == 0u);
    run_b(&b, &m, &w, &g, 300, 100, 1, 1); /* 0.9 с > 0.8 с — удар прошёл */
    CHECK(b.parry_active == 0u);
    CHECK(b.mob_hits == 1u);
    CHECK(b.dmg_taken >= WAH_BATTLE_MELEE_DMG_MIN &&
          b.dmg_taken <= WAH_BATTLE_MELEE_DMG_MAX);
    lost = before - ((int)g.marine.armor + (int)g.marine.hp);
    CHECK(lost > 0 && lost <= (int)WAH_BATTLE_MELEE_DMG_MAX);

    /* Следующий замах через 1.4 с; [B] в окно — ответный удар. */
    CHECK(run_until_parry(&b, &m, &w, &g, 1, 1, 1500) == 1);
    CHECK(b.parry_target == 0);
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.parry_active == 0u);
    CHECK(b.parries == 1u);
    CHECK(b.melee_hits == 1u);
    CHECK(b.hp[0] == (uint16_t)((int)WAH_BATTLE_MOB_HP - wdmg));
    CHECK(m.mobs[0].alive == 1u);
    CHECK(b.mob_hits == 1u); /* удар генокрада отменён */
    /* Вне окна [B] — не удар. */
    CHECK(wah_battle_press_b(&b, &m, &g) == 0);

    /* Второй замах и добой: волна закрыта -> CLEAR -> выдох -> IDLE. */
    CHECK(run_until_parry(&b, &m, &w, &g, 1, 1, 1500) == 1);
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.parries == 2u);
    CHECK(b.kills == 1u);
    CHECK(m.mobs[0].alive == 0u);
    CHECK(m.wave_alive == 0u);
    CHECK(m.phase == WAH_WAVE_CLEAR);
    CHECK(b.hp[0] == 0u);

    /* Миссия: CLEAR -> выдох 2.5 с -> IDLE, таймер заново. */
    wah_mission_update(&m, 100.0, 1, 1);
    CHECK(m.phase == WAH_WAVE_BREATHE);
    wah_mission_update(&m, 2600.0, 1, 1);
    CHECK(m.phase == WAH_WAVE_IDLE);
    CHECK(m.timer_ms > m.timer_total_ms - 500.0);
}

static void test_crit(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;
    int wdmg;

    game_init(&g, 42u, 0u);
    wdmg = (int)wah_combat_weapon(wah_marine_base_rank(&g.marine))->damage;
    CHECK(wah_walk_init(&w, &MAP) == 1);
    w.door_closed[0] = 1u; /* закрытая дверь режет LOS */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 6, 1); /* T-0115: d=3 от (3,1), за дверью (5,1) */
    wah_battle_init(&b, &MAP, 1u);
    run_b(&b, &m, &w, &g, 10, 10, 3, 1);
    b.hp[0] = 100u;

    run_b(&b, &m, &w, &g, 1200, 100, 3, 1); /* ствол заряжен, цели не видно */
    CHECK(b.shots == 0);
    CHECK(b.beam_ms == WAH_BATTLE_BEAM_PERIOD_MS);

    w.door_closed[0] = 0u; /* дверь открыта: моб вошёл в видимость */
    wah_battle_update(&b, &m, &w, &g, 100.0, 3, 1);
    CHECK(b.shots == 1);
    CHECK(b.crits == 1u); /* окно крита 0.3 с */
    CHECK(b.hp[0] == (uint16_t)(100 - 2 * wdmg));
}

static void test_adjacent(void)
{
    wah_mission m;

    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    CHECK(wah_battle_adjacent(&m, 1, 1) == 0);
    put_mob(&m, 0, 3, 1);
    CHECK(wah_battle_adjacent(&m, 1, 1) == 0);
    CHECK(wah_battle_adjacent(&m, 2, 1) == 1);
    CHECK(wah_battle_adjacent(&m, 3, 0) == 1);
    CHECK(wah_battle_adjacent(&m, 4, 1) == 1);
}

/* T-0102: прогресс до окна [B] (0..1): ждёт — растёт, в окне — остаток окна. */
static void test_melee_wait_frac(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;

    game_init(&g, 43u, 0u);
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 3, 1);
    wah_battle_init(&b, &MAP, 1u);
    CHECK(wah_battle_melee_wait_frac(&b, &m, 2, 1) == 0.0);
    b.atk_ms[0] = WAH_BATTLE_MELEE_INTERVAL_MS / 2.0;
    CHECK(wah_battle_melee_wait_frac(&b, &m, 2, 1) > 0.49 &&
          wah_battle_melee_wait_frac(&b, &m, 2, 1) < 0.51);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = WAH_BATTLE_PARRY_MS / 2.0;
    CHECK(wah_battle_melee_wait_frac(&b, &m, 2, 1) > 0.49 &&
          wah_battle_melee_wait_frac(&b, &m, 2, 1) < 0.51);
    /* Рядом никого — полоска пуста даже при активном окне. */
    CHECK(wah_battle_melee_wait_frac(&b, &m, 8, 1) == 0.0);
}

/* T-0100: выстрел только по цели с чистым лучом (стена прерывает). */
static void test_wall_blocks_shot(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;

    game_init(&g, 42u, 0u);
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 6, 2); /* d=2 от (4,2), но между (5,2) стена */
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 1600, 100, 4, 2, 6, 2);
    b.hp[0] = 500u;
    CHECK(b.vis[0] == 0u);
    CHECK(b.shots == 0u); /* сквозь стену не стреляет */
    /* Стреляем в ту же сторону, но по цели в коридоре (4,1)->(6,1) — бьёт. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 5, 1);
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 1200, 100, 2, 1, 5, 1);
    CHECK(b.shots >= 1u);
}


/* T-0115: лаг реакции по направлению (0/600/1200 мс) и дальность 3. */
static void test_t0115_lag(void)
{
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;

    game_init(&g, 42u, 0u);
    CHECK(wah_walk_init(&w, &MAP) == 1);
    CHECK(WAH_BATTLE_RANGE_TILES == 3);
    CHECK(w.dir == WAH_MAP_DIR_E);

    /* Спереди (цель на востоке, dx=3): лаг 0 — выстрел сразу. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 4);
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 10, 10, 1, 4, 4, 4);
    b.hp[0] = 500u;
    b.beam_ms = WAH_BATTLE_BEAM_PERIOD_MS;
    run_pinned(&b, &m, &w, &g, 10, 10, 1, 4, 4, 4);
    CHECK(b.contacted[0] == 1u);
    CHECK(b.react_ms[0] == 0.0);
    CHECK(b.shots == 1);
    /* Далее обычный интервал 1100 мс. */
    run_pinned(&b, &m, &w, &g, 1000, 10, 1, 4, 4, 4);
    CHECK(b.shots == 1);
    run_pinned(&b, &m, &w, &g, 150, 10, 1, 4, 4, 4);
    CHECK(b.shots == 2);

    /* Сбоку (цель строго на север от (1,4), facing E): лаг 600 мс. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 1, 1);
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 10, 10, 1, 4, 1, 1);
    b.hp[0] = 500u;
    b.beam_ms = WAH_BATTLE_BEAM_PERIOD_MS;
    run_pinned(&b, &m, &w, &g, 10, 10, 1, 4, 1, 1);
    CHECK(b.contacted[0] == 1u);
    CHECK(b.react_ms[0] >= 590.0 && b.react_ms[0] <= 600.0);
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 500, 10, 1, 4, 1, 1);
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 150, 10, 1, 4, 1, 1);
    CHECK(b.shots == 1);

    /* Сзади (цель на западе от (4,4), facing E): лаг 1200 мс. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 1, 4);
    wah_battle_init(&b, &MAP, 1u);
    run_pinned(&b, &m, &w, &g, 10, 10, 4, 4, 1, 4);
    b.hp[0] = 500u;
    b.beam_ms = WAH_BATTLE_BEAM_PERIOD_MS;
    run_pinned(&b, &m, &w, &g, 10, 10, 4, 4, 1, 4);
    CHECK(b.contacted[0] == 1u);
    CHECK(b.react_ms[0] >= 1190.0 && b.react_ms[0] <= 1200.0);
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 1050, 10, 4, 4, 1, 4);
    CHECK(b.shots == 0);
    run_pinned(&b, &m, &w, &g, 200, 10, 4, 4, 1, 4);
    CHECK(b.shots == 1);
}

int main(void)
{
    test_los();
    test_bfs();
    test_autofire();
    test_overheat();
    test_cooling();
    test_movement();
    test_door_break();
    test_melee();
    test_crit();
    test_adjacent();
    test_wall_blocks_shot();
    test_melee_wait_frac();
    test_t0115_lag();
    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
