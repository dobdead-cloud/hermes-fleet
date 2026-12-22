/* T-0083: тест волн и целей миссии (core/mapmission.c). */
#include <stdio.h>
#include <string.h>

#include "core.h"
#include "game.h"
#include "mapmission.h"
#include "save.h"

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
    "############"
    "#....!.....#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "############";

static const wah_map_def TEST_MAP = {
    "test", 12u, 8u, ROWS,
    1u, { { 1u, 2u, 1u } },
    0u, { { 0u, 0u, 0u } },
    4u, { { 2u, 2u, 0u }, { 3u, 2u, 0u }, { 4u, 2u, 0u }, { 5u, 2u, 0u } },
    1u, { { 9u, 1u, 2u, 2u, WAH_MAP_ZONE_EXIT } },
    8u, { { 8u, 5u, 2u }, { 9u, 5u, 2u }, { 10u, 5u, 2u }, { 8u, 6u, 2u },
          { 9u, 6u, 2u }, { 10u, 6u, 2u }, { 6u, 5u, 2u }, { 6u, 6u, 2u } },
    0u
};

static const wah_map_def TIMER_MAP = {
    "timer", 12u, 8u, ROWS,
    1u, { { 1u, 2u, 1u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    1u, { { 9u, 1u, 2u, 2u, WAH_MAP_ZONE_EXIT } },
    2u, { { 10u, 5u, 2u }, { 10u, 6u, 2u } },
    7u
};

static void run_ms(wah_mission *m, double ms, int px, int py)
{
    double t = 0.0;
    while (t < ms) {
        double step = (ms - t > 100.0) ? 100.0 : (ms - t);
        wah_mission_update(m, step, px, py);
        t += step;
    }
}

static void test_table(void)
{
    int n;

    CHECK(wah_mission_default_no("tut1") == 1);
    CHECK(wah_mission_default_no("cm1") == 3);
    CHECK(wah_mission_default_no("cmp01") == 4);
    CHECK(wah_mission_empty_pct(1) == 50);
    CHECK(wah_mission_empty_pct(2) == 35);
    CHECK(wah_mission_empty_pct(3) == 25);
    CHECK(wah_mission_empty_pct(4) == 15);
    CHECK(wah_mission_empty_pct(5) == 5);
    CHECK(wah_mission_empty_pct(9) == 5);
    /* Детерминированный d100: одинаковый seed -> одинаковый бросок. */
    {
        wah_mission a;
        wah_mission b;
        CHECK(wah_mission_init(&a, &TEST_MAP, 1, 12345u) == 1);
        CHECK(wah_mission_init(&b, &TEST_MAP, 1, 12345u) == 1);
        CHECK(a.timer_total_ms == WAH_WAVE_TIMER_DEFAULT_MS);
        run_ms(&a, WAH_WAVE_TIMER_DEFAULT_MS, 1, 2);
        run_ms(&b, WAH_WAVE_TIMER_DEFAULT_MS, 1, 2);
        CHECK(a.wave_roll == b.wave_roll);
        CHECK(a.wave_empty == b.wave_empty);
        CHECK(a.phase == b.phase);
        CHECK(a.wave_roll >= 1 && a.wave_roll <= 100);
    }
    /* Таймер из карты: wave.delay > 0 -> своё значение. */
    {
        wah_mission m;
        CHECK(wah_mission_init(&m, &TIMER_MAP, 1, 7u) == 1);
        CHECK(m.timer_total_ms == 7000.0);
        CHECK(m.timer_ms == 7000.0);
        run_ms(&m, 6900.0, 1, 2);
        CHECK(m.phase == WAH_WAVE_IDLE && m.waves_empty == 0 && m.waves_started == 0);
        run_ms(&m, 200.0, 1, 2);
        CHECK(m.waves_empty + m.waves_started == 1);
    }
    /* Доли пустых волн по таблице сложности (серии по 2000 бросков). */
    for (n = 1; n <= 5; n++) {
        int seed;
        int empty = 0;
        for (seed = 1; seed <= 2000; seed++) {
            wah_mission m;
            CHECK(wah_mission_init(&m, &TEST_MAP, n, (uint32_t)(seed * 2654435761u)) == 1);
            run_ms(&m, WAH_WAVE_TIMER_DEFAULT_MS, 1, 2);
            if (m.wave_empty) {
                empty++;
            }
        }
        {
            int pct = wah_mission_empty_pct(n);
            int diff = empty - (2000 * pct) / 100;
            if (diff < 0) {
                diff = -diff;
            }
            CHECK(diff < 160); /* +/-8 п.п. на 2000 бросков */
        }
    }
}

static void test_wave_phases(void)
{
    wah_mission m;
    int seed;
    int found = 0;
    uint16_t started0;
    int i;
    int alive_seen = 0;

    for (seed = 1; seed < 500 && !found; seed++) {
        CHECK(wah_mission_init(&m, &TEST_MAP, 5, (uint32_t)seed) == 1);
        run_ms(&m, WAH_WAVE_TIMER_DEFAULT_MS, 1, 2);
        if (!m.wave_empty) {
            found = 1;
        }
    }
    CHECK(found); /* есть seed с волной */
    CHECK(m.phase == WAH_WAVE_SPAWN);
    CHECK(m.wave_total >= 1 && m.wave_total <= 5);
    CHECK(wah_mission_walk_allowed(&m) == 0); /* во время волны ходить нельзя */
    started0 = m.waves_started;
    run_ms(&m, 10.0, 1, 2); /* первый генокрад — сразу */
    CHECK(m.wave_spawned == 1 && m.mob_count == 1);
    CHECK(m.mobs[0].alive == 1);
    CHECK(m.mobs[0].x >= 6 && m.mobs[0].x <= 10 && m.mobs[0].y >= 5 && m.mobs[0].y <= 6);
    if (m.wave_total > 1) {
        run_ms(&m, 600.0, 1, 2);
        CHECK(m.wave_spawned == 1); /* 1.2 с ещё не прошло */
        run_ms(&m, 700.0, 1, 2);
        CHECK(m.wave_spawned == 2); /* второй через 1.2 с */
    }
    run_ms(&m, 7000.0, 1, 2);
    CHECK(m.wave_spawned == m.wave_total);
    CHECK(m.phase == WAH_WAVE_HUNT || m.wave_alive == 0);
    CHECK(m.waves_started == started0);
    /* Зачистка: убиваем всех по одному -> CLEAR -> выдох 2.5 с -> таймер заново. */
    for (i = 0; i < (int)m.mob_count; i++) {
        if (m.mobs[i].alive) {
            alive_seen++;
            CHECK(wah_mission_kill_mob_at(&m, m.mobs[i].x, m.mobs[i].y) == 1);
            if (alive_seen < (int)m.wave_total) {
                CHECK(m.phase == WAH_WAVE_HUNT);
            }
        }
    }
    CHECK(alive_seen == (int)m.wave_total);
    CHECK(m.wave_alive == 0);
    CHECK(m.phase == WAH_WAVE_CLEAR);
    CHECK(wah_mission_walk_allowed(&m) == 0);
    run_ms(&m, 100.0, 1, 2);
    CHECK(m.phase == WAH_WAVE_BREATHE);
    CHECK(wah_mission_walk_allowed(&m) == 0);
    run_ms(&m, 2300.0, 1, 2);
    CHECK(m.phase == WAH_WAVE_BREATHE);
    run_ms(&m, 300.0, 1, 2);
    CHECK(m.phase == WAH_WAVE_IDLE);
    CHECK(m.timer_ms > m.timer_total_ms - 500.0); /* таймер заведён заново */
    CHECK(m.waves_cleared == 1);
    CHECK(wah_mission_walk_allowed(&m) == 1);
}

static void test_goals(void)
{
    wah_mission m;

    /* 1: найти выход. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 1u) == 1);
    CHECK(m.goal == WAH_GOAL_EXIT && wah_mission_exit_open(&m) == 1);
    run_ms(&m, 100.0, 9, 1);
    CHECK(m.mission_done == 1);
    CHECK(wah_mission_walk_allowed(&m) == 0);

    /* 2: запечатать улей в '!'-тайле, потом выход. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 2, 1u) == 1);
    CHECK(wah_mission_exit_open(&m) == 0);
    run_ms(&m, 100.0, 9, 1);
    CHECK(m.mission_done == 0); /* без печати выход закрыт */
    CHECK(wah_mission_interact(&m, 1, 1) == 0); /* не '!'-тайл */
    CHECK(m.sealed == 0);
    CHECK(wah_mission_interact(&m, 5, 1) == 1); /* '!' */
    CHECK(m.sealed == 1 && wah_mission_exit_open(&m) == 1);
    CHECK(wah_mission_interact(&m, 5, 1) == 0); /* повторно не нужно */
    run_ms(&m, 100.0, 9, 1);
    CHECK(m.mission_done == 1);

    /* 3: три маркера (objects[0..2]), потом выход. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 3, 1u) == 1);
    CHECK(m.markers_need == 3 && m.markers_taken == 0);
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_interact(&m, 2, 2) == 1);
    CHECK(wah_mission_object_taken(&m, 0) == 1);
    CHECK(wah_mission_interact(&m, 2, 2) == 0); /* уже взят */
    CHECK(wah_mission_interact(&m, 3, 2) == 1);
    CHECK(m.markers_taken == 2 && wah_mission_exit_open(&m) == 0);
    run_ms(&m, 100.0, 9, 1);
    CHECK(m.mission_done == 0);
    CHECK(wah_mission_interact(&m, 4, 2) == 1);
    CHECK(m.markers_taken == 3 && wah_mission_exit_open(&m) == 1);
    CHECK(wah_mission_interact(&m, 5, 2) == 0); /* 4-й объект не цель */
    run_ms(&m, 100.0, 9, 1);
    CHECK(m.mission_done == 1);

    /* 4: взять реликвию (objects[0]), потом выход. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 4, 1u) == 1);
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_interact(&m, 3, 2) == 0); /* не та цель */
    CHECK(wah_mission_interact(&m, 2, 2) == 1);
    CHECK(m.object_taken == 1 && wah_mission_exit_open(&m) == 1);
    run_ms(&m, 100.0, 9, 2);
    CHECK(m.mission_done == 1);
}

static void test_progress_save(void)
{
    wah_game g;
    wah_game g2;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t n;

    game_init(&g, 42u, 0u);
    g.progress.missionsDone = 0x07u;
    n = save_serialize(&g, buf, sizeof(buf));
    CHECK(n > 0u);
    CHECK(save_deserialize(&g2, buf, n) == 0);
    CHECK(g2.progress.missionsDone == 0x07u);
}

int main(void)
{
    test_table();
    test_wave_phases();
    test_goals();
    test_progress_save();
    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
