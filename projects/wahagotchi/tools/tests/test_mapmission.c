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

    /* T-0088: таблица кампании maps/CAMPAIGN.md. */
    CHECK(wah_mission_default_no("tut3") == 1);
    CHECK(wah_mission_default_no("cm1") == 2);
    CHECK(wah_mission_default_no("orig4") == 3);
    CHECK(wah_mission_default_no("cmp01") == 4);
    CHECK(wah_mission_default_no("cmp03") == 5);
    CHECK(wah_mission_default_no("cm5") == 6);
    CHECK(wah_mission_default_no("tut1") == 1);
    CHECK(wah_mission_default_no(NULL) == 1);
    CHECK(wah_mission_empty_pct(1) == 50);
    CHECK(wah_mission_empty_pct(2) == 35);
    CHECK(wah_mission_empty_pct(3) == 25);
    CHECK(wah_mission_empty_pct(4) == 15);
    CHECK(wah_mission_empty_pct(5) == 5);
    CHECK(wah_mission_empty_pct(6) == 0);
    CHECK(wah_mission_empty_pct(9) == 0);
    /* T-0088/T-0097: замки миссий — бит N-2 в missionsDone + гейт по уровню. */
    CHECK(wah_mission_level_gate(1) == 1u && wah_mission_level_gate(2) == 6u &&
          wah_mission_level_gate(3) == 11u && wah_mission_level_gate(4) == 16u &&
          wah_mission_level_gate(5) == 21u && wah_mission_level_gate(6) == 26u);
    CHECK(wah_mission_unlocked(0u, 1u, 1) == 1);
    CHECK(wah_mission_unlocked(0u, 1u, 2) == 0);
    CHECK(wah_mission_unlocked(0x01u, 5u, 2) == 0); /* уровень < 6 */
    CHECK(wah_mission_unlocked(0x01u, 6u, 2) == 1);
    CHECK(wah_mission_unlocked(0x01u, 6u, 3) == 0);
    CHECK(wah_mission_unlocked(0x03u, 10u, 3) == 0); /* уровень < 11 */
    CHECK(wah_mission_unlocked(0x03u, 11u, 3) == 1);
    CHECK(wah_mission_unlocked(0x03u, 11u, 4) == 0);
    CHECK(wah_mission_unlocked(0x0Fu, 20u, 5) == 0); /* уровень < 21 */
    CHECK(wah_mission_unlocked(0x0Fu, 21u, 5) == 1);
    CHECK(wah_mission_unlocked(0x1Fu, 25u, 6) == 0); /* уровень < 26 */
    CHECK(wah_mission_unlocked(0x1Fu, 26u, 6) == 1);
    CHECK(wah_mission_unlocked(0x0Fu, 35u, 6) == 0);
    CHECK(wah_mission_unlocked(0xFFu, 35u, 7) == 0);
    CHECK(wah_mission_unlocked(0xFFu, 1u, 0) == 1);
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
    for (n = 1; n <= 6; n++) {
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

    /* T-0088: миссия 5 — улей (SEAL_EXIT), миссия 6 — реликвия (OBJECT_EXIT). */
    CHECK(wah_mission_init(&m, &TEST_MAP, 5, 1u) == 1);
    CHECK(m.mission_no == 5u && m.goal == WAH_GOAL_SEAL_EXIT);
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_interact(&m, 5, 1) == 1 && m.sealed == 1);
    CHECK(wah_mission_exit_open(&m) == 1);
    CHECK(wah_mission_init(&m, &TEST_MAP, 6, 1u) == 1);
    CHECK(m.mission_no == 6u && m.goal == WAH_GOAL_OBJECT_EXIT);
    CHECK(wah_mission_interact(&m, 2, 2) == 1 && m.object_taken == 1);

    /* T-0088: карта без '!'-тайла (cm1) — улей в кампанийной ROOM-зоне. */
    {
        static const char NOROWS[] =
            "##########"
            "#........#"
            "#........#"
            "##########";
        static const wah_map_def NO_SEAL = {
            "noseal", 10u, 4u, NOROWS,
            1u, { { 1u, 2u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            2u, { { 3u, 1u, 2u, 2u, WAH_MAP_ZONE_ROOM },
                  { 7u, 1u, 4u, 1u, WAH_MAP_ZONE_EXIT } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        CHECK(wah_mission_init(&m, &NO_SEAL, 2, 1u) == 1);
        CHECK(m.goal == WAH_GOAL_SEAL_EXIT && m.seal_uses_rooms == 1u);
        CHECK(wah_mission_interact(&m, 1, 1) == 0); /* вне комнаты */
        CHECK(wah_mission_interact(&m, 3, 1) == 1); /* ROOM-зона */
        CHECK(m.sealed == 1 && wah_mission_exit_open(&m) == 1);
        CHECK(wah_mission_interact(&m, 4, 2) == 0);
        /* На карте с '!' (TEST_MAP) ROOM-фолбэк не включается. */
        CHECK(wah_mission_init(&m, &TEST_MAP, 2, 1u) == 1);
        CHECK(m.seal_uses_rooms == 0u);
    }
}

static void test_reward_t097(void)
{
    static const int exp_xp[6] = { 250, 400, 550, 700, 850, 1000 };
    int n;
    for (n = 1; n <= 6; n++) {
        wah_game g;
        wah_mission m;
        wah_mission_reward rw;
        game_init(&g, 100u + (uint64_t)n, 0u);
        memset(&m, 0, sizeof(m));
        m.mission_no = (uint8_t)n;
        m.mission_done = 1u;
        rw.req = -1;
        rw.xp = -1;
        rw.relic = -2;
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
        CHECK(rw.xp == exp_xp[n - 1]);          /* T-0097: 250..1000 */
        CHECK(rw.req == 20 + 12 * (n - 1));     /* 20..80 */
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 0); /* второй раз — 0 */
    }
}

static void test_progress_save(void)
{
    wah_game g;
    wah_game g2;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t n;

    game_init(&g, 42u, 0u);
    g.progress.missionsDone = 0x3Fu;
    n = save_serialize(&g, buf, sizeof(buf));
    CHECK(n > 0u);
    CHECK(save_deserialize(&g2, buf, n) == 0);
    CHECK(g2.progress.missionsDone == 0x3Fu);
}

int main(void)
{
    test_table();
    test_reward_t097();
    test_wave_phases();
    test_goals();
    test_progress_save();
    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
