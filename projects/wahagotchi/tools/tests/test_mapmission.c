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
    CHECK(wah_mission_default_no("cmp01") == 3); /* T-0141: миссия 3 — ПЕЧАТЬ РЕЛИКВИИ */
    CHECK(wah_mission_default_no("orig4") == 4); /* миссия 4 — СКЛАДЫ СЕРВИТОРОВ */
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
    /* T-0141: гейты 20 миссий — L(m) = 1 + round((m-1)*34/19). */
    CHECK(wah_mission_level_gate(1) == 1u && wah_mission_level_gate(2) == 3u &&
          wah_mission_level_gate(3) == 5u && wah_mission_level_gate(4) == 6u &&
          wah_mission_level_gate(5) == 8u && wah_mission_level_gate(6) == 10u);
    CHECK(wah_mission_level_gate(7) == 12u && wah_mission_level_gate(11) == 19u &&
          wah_mission_level_gate(15) == 26u && wah_mission_level_gate(20) == 35u);
    CHECK(wah_mission_unlocked(0u, 1u, 1) == 1);
    CHECK(wah_mission_unlocked(0u, 1u, 2) == 0);
    CHECK(wah_mission_unlocked(0x01u, 2u, 2) == 0); /* уровень < 3 */
    CHECK(wah_mission_unlocked(0x01u, 3u, 2) == 1);
    CHECK(wah_mission_unlocked(0x01u, 3u, 3) == 0);
    CHECK(wah_mission_unlocked(0x03u, 4u, 3) == 0); /* уровень < 5 */
    CHECK(wah_mission_unlocked(0x03u, 5u, 3) == 1);
    CHECK(wah_mission_unlocked(0x03u, 5u, 4) == 0);
    CHECK(wah_mission_unlocked(0x0Fu, 7u, 5) == 0); /* уровень < 8 */
    CHECK(wah_mission_unlocked(0x0Fu, 8u, 5) == 1);
    CHECK(wah_mission_unlocked(0x1Fu, 9u, 6) == 0); /* уровень < 10 */
    CHECK(wah_mission_unlocked(0x1Fu, 10u, 6) == 1);
    CHECK(wah_mission_unlocked(0x0Fu, 35u, 6) == 0); /* цепочка: миссия 5 не пройдена */
    CHECK(wah_mission_unlocked(0x1Fu, 35u, 7) == 0); /* цепочка: миссия 6 не пройдена */
    CHECK(wah_mission_unlocked(0xFFu, 35u, 7) == 1);
    CHECK(wah_mission_unlocked(0xFFu, 1u, 0) == 1);
    /* T-0141: тумблер «ТЕСТ: ВСЕ МИССИИ ОТКРЫТЫ» обходит оба условия. */
    CHECK(wah_mission_unlocked_ex(0u, 1u, 20, 1) == 1);
    CHECK(wah_mission_unlocked_ex(0u, 1u, 20, 0) == 0);
    CHECK(wah_mission_unlocked_ex(0x01u, 3u, 20, 0) == 0); /* уровень < 35 */
    CHECK(wah_mission_unlocked_ex(0x01u, 35u, 20, 0) == 0); /* цепочка */
    CHECK(wah_mission_unlocked_ex(0x01u, 3u, 2, 1) == 1);
    CHECK(wah_mission_unlocked_ex(0u, 1u, 0, 0) == 1);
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
    /* Таймер из карты: wave.delay > 0 -> своё значение (после первой волны).
     * T-0102: первая волна — через 12 с и гарантированно не пустая. */
    {
        wah_mission m;
        CHECK(wah_mission_init(&m, &TIMER_MAP, 1, 7u) == 1);
        CHECK(m.timer_total_ms == 7000.0);
        CHECK(m.timer_ms == WAH_MISSION_FIRST_WAVE_MS);
        CHECK(m.first_wave == 1u);
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS - 100.0, 1, 2);
        CHECK(m.phase == WAH_WAVE_IDLE && m.waves_empty == 0 && m.waves_started == 0);
        run_ms(&m, 200.0, 1, 2);
        CHECK(m.waves_empty == 0 && m.waves_started == 1 && m.first_wave == 0u);
    }
    /* Доли пустых волн по таблице сложности (серии по 2000 бросков). */
    for (n = 1; n <= 6; n++) {
        int seed;
        int empty = 0;
        for (seed = 1; seed <= 2000; seed++) {
            wah_mission m;
            CHECK(wah_mission_init(&m, &TEST_MAP, n, (uint32_t)(seed * 2654435761u)) == 1);
            /* T-0102: первая волна не пустая; долю пустых даёт обычный бросок. */
            m.first_wave = 0u;
            m.timer_ms = 1.0;
            run_ms(&m, 2.0, 1, 2);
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
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS, 1, 2); /* T-0102: первая — 12 с */
        if (!m.wave_empty) {
            found = 1;
        }
    }
    CHECK(found); /* есть seed с волной */
    CHECK(m.phase == WAH_WAVE_SPAWN);
    CHECK(m.wave_total >= 1 && m.wave_total <= WAH_MAP_MAX_ALIENS);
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
    run_ms(&m, 14000.0, 1, 2); /* T-0114: до 10 мобов × 1.2 с */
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

    /* 4: три маркера (objects[0..2]), потом выход (T-0141: миссия 4 — маркеры). */
    CHECK(wah_mission_init(&m, &TEST_MAP, 4, 1u) == 1);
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

    /* 3: взять реликвию (objects[0]), потом выход (T-0141: миссия 3 — реликвия). */
    CHECK(wah_mission_init(&m, &TEST_MAP, 3, 1u) == 1);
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
    static const int exp_xp[6] = { 25, 50, 80, 120, 170, 250 }; /* T-0113 */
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
        CHECK(rw.xp == exp_xp[n - 1]);          /* T-0113: 25..250 */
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

/* T-0100: таймер миссии, провал, засады, формула wave_total, двери долой. */
static void test_t0100(void)
{
    static const char D_ROWS[] = "#####" "#.+.#" "#...#" "#####";
    static const wah_map_def DOOR_MAP = {
        "door", 5u, 4u, D_ROWS,
        1u, { { 1u, 1u, 1u } },
        0u, { { 0u, 0u, 0u } },
        0u, { { 0u, 0u, 0u } },
        0u, { { 0u, 0u, 0u, 0u, 0u } },
        0u, { { 0u, 0u, 0u } },
        0u
    };
    wah_mission m;
    wah_walk w;
    int i;
    int k;
    int saw_min = 0;
    int saw_max = 0;

    /* Таймер: T = 120 + 2*(W+H); 12+8=20 -> 160 с. */
    CHECK(wah_mission_init(&m, &TIMER_MAP, 1, 5u) == 1);
    CHECK(m.time_total_ms == 160000.0);
    CHECK(m.time_left_ms == 160000.0);
    CHECK(m.failed == 0u);
    run_ms(&m, 159000.0, 1, 2);
    CHECK(m.failed == 0u && m.time_left_ms > 500.0);
    run_ms(&m, 2000.0, 1, 2);
    CHECK(m.failed == 1u);
    CHECK(m.time_left_ms == 0.0);
    CHECK(wah_mission_walk_allowed(&m) == 0);
    CHECK(wah_mission_combat_active(&m) == 0);
    CHECK(wah_mission_grant_reward(&m, NULL, NULL) == 0);

    /* Двери долой: '*' -> '+' трактуется полом (walk_disable_doors). */
    CHECK(wah_walk_init(&w, &DOOR_MAP) == 1);
    CHECK(w.door_count == 1u);
    CHECK(wah_walk_passable(&w, 2, 1) == 1);
    CHECK(wah_walk_door_at(&w, 2, 1) == 0);
    wah_walk_disable_doors(&w);
    CHECK(w.no_doors == 1u && w.door_count == 0u);
    CHECK(wah_walk_door_at(&w, 2, 1) == -1);
    CHECK(wah_walk_passable(&w, 2, 1) == 1);
    CHECK(wah_walk_door_closed(&w, 2, 1) == 0);
    CHECK(wah_walk_close_door(&w) == 0);

    /* T-0114: волна минимум 5–6: wave_total = 5 + rand % (mission_no + 1).
     * Здесь mission_no = 3 -> 5..8. */
    CHECK(wah_mission_trap_count_calc(12, 8) == 5);
    CHECK(wah_mission_trap_count_calc(30, 30) == 7);
    CHECK(wah_mission_trap_count_calc(50, 50) == 9);
    for (i = 1; i <= 40; i++) {
        CHECK(wah_mission_init(&m, &TIMER_MAP, 3, (uint32_t)i) == 1);
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS, 1, 2); /* T-0102: первая — 12 с */
        if (m.phase != WAH_WAVE_SPAWN || m.wave_empty) {
            continue;
        }
        CHECK(m.wave_total >= 5u && m.wave_total <= 8u);
        if (m.wave_total == 5u) {
            saw_min = 1;
        }
        if (m.wave_total == 8u) {
            saw_max = 1;
        }
    }
    CHECK(saw_min == 1 && saw_max == 1);

    /* Ловушки: K = 4 + (W+H)/20 на TEST_MAP (12x8) -> 5. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 7u) == 1);
    wah_mission_setup_traps(&m, 1, 2);
    CHECK(m.trap_count == 5u);
    for (i = 0; i < (int)m.trap_count; i++) {
        int tx = (int)m.trap_x[i];
        int ty = (int)m.trap_y[i];
        int dx = tx - 1;
        int dy = ty - 2;
        CHECK(m.trap_armed[i] == 1u);
        CHECK(TEST_MAP.rows[ty * (int)TEST_MAP.width + tx] != '#');
        CHECK(TEST_MAP.rows[ty * (int)TEST_MAP.width + tx] != '!');
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        CHECK(dx + dy >= WAH_MISSION_TRAP_DIST);
        CHECK(!(wah_mission_exit_zone_hit(&TEST_MAP, tx, ty)));
        for (k = 0; k < (int)TEST_MAP.object_count; k++) {
            CHECK(!((int)TEST_MAP.objects[k].x == tx &&
                    (int)TEST_MAP.objects[k].y == ty));
        }
    }
    /* Одноразовая: сработала -> снята. */
    CHECK(wah_mission_trap_check(&m, (int)m.trap_x[0], (int)m.trap_y[0]) == 1);
    CHECK(m.traps_triggered == 1u);
    CHECK(wah_mission_trap_check(&m, (int)m.trap_x[0], (int)m.trap_y[0]) == 0);
    CHECK(m.traps_triggered == 1u);

    /* Засада: mission_no 1 -> 1 генокрад вплотную, ходьба закрыта. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 9u) == 1);
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 1);
    CHECK(m.ambush_active == 1u && m.ambush_left == 1u);
    CHECK(m.ambushes_sprung == 1u);
    CHECK(m.mob_count == 1u && m.mobs[0].alive == 1u);
    {
        int dx = (int)m.mobs[0].x - 5;
        int dy = (int)m.mobs[0].y - 5;
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        CHECK(dx + dy == 1); /* вплотную */
    }
    CHECK(wah_mission_walk_allowed(&m) == 0);
    CHECK(wah_mission_trap_check(&m, (int)m.trap_x[0], (int)m.trap_y[0]) == 0);
    CHECK(wah_mission_kill_mob_at(&m, (int)m.mobs[0].x, (int)m.mobs[0].y) == 1);
    CHECK(m.ambush_active == 0u && m.ambush_left == 0u);
    CHECK(wah_mission_walk_allowed(&m) == 1);

    /* mission_no 6 -> 2 генокрада вплотную (T-0139: 1/2/3/4 по номеру). */
    CHECK(wah_mission_init(&m, &TEST_MAP, 6, 9u) == 1);
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 2);
    CHECK(m.mob_count == 2u && m.ambush_left == 2u && m.ambush_active == 1u);
    CHECK((int)m.mobs[0].x != (int)m.mobs[1].x ||
          (int)m.mobs[0].y != (int)m.mobs[1].y);
    CHECK(wah_mission_combat_active(&m) == 1); /* засада — бой идёт */
    (void)wah_mission_kill_mob_at(&m, (int)m.mobs[0].x, (int)m.mobs[0].y);
    CHECK(m.ambush_active == 1u && m.ambush_left == 1u); /* один ещё жив */
    CHECK(wah_mission_walk_allowed(&m) == 0);
    (void)wah_mission_kill_mob_at(&m, (int)m.mobs[1].x, (int)m.mobs[1].y);
    CHECK(m.ambush_active == 0u);
    CHECK(wah_mission_walk_allowed(&m) == 1);

    /* Фаза HUNT — тоже бой. */
    m.phase = WAH_WAVE_HUNT;
    CHECK(wah_mission_combat_active(&m) == 1);
    m.phase = WAH_WAVE_IDLE;
    CHECK(wah_mission_combat_active(&m) == 0);
}

/* T-0105: цели-точки миссий (ОСМОТРЕТЬ/ВКЛЮЧИТЬ/ОТКЛЮЧИТЬ). */
static const char FAR_ROWS[] =
    "####################"
    "#..................#"
    "#..................#"
    "#..................#"
    "#..................#"
    "#..................#"
    "#..................#"
    "#..................#"
    "#..................#"
    "####################";

static const wah_map_def FAR_MAP = {
    "far", 20u, 10u, FAR_ROWS,
    1u, { { 1u, 1u, 1u } },
    0u, { { 0u, 0u, 0u } },
    1u, { { 18u, 8u, 0u } },
    1u, { { 16u, 1u, 2u, 2u, WAH_MAP_ZONE_EXIT } },
    0u, { { 0u, 0u, 0u } },
    0u
};

static void test_t0105(void)
{
    wah_mission m;
    int ex;
    int on;
    int off;
    int i;
    int j;

    wah_mission_goal_plan(1, &ex, &on, &off);
    CHECK(ex == 1 && on == 0 && off == 0);
    wah_mission_goal_plan(2, &ex, &on, &off);
    CHECK(ex == 1 && on == 1 && off == 0);
    wah_mission_goal_plan(3, &ex, &on, &off);
    CHECK(ex == 1 && on == 0 && off == 1);
    wah_mission_goal_plan(4, &ex, &on, &off);
    CHECK(ex == 1 && on == 1 && off == 1);
    wah_mission_goal_plan(5, &ex, &on, &off);
    CHECK(ex == 1 && on == 0 && off == 0); /* T-0141: шаблон по m % 4 */
    wah_mission_goal_plan(6, &ex, &on, &off);
    CHECK(ex == 1 && on == 1 && off == 0);
    CHECK(wah_mission_goal_kind(1) == WAH_GOAL_EXIT);
    CHECK(wah_mission_goal_kind(2) == WAH_GOAL_SEAL_EXIT);
    CHECK(wah_mission_goal_kind(3) == WAH_GOAL_OBJECT_EXIT);
    CHECK(wah_mission_goal_kind(4) == WAH_GOAL_MARKERS_EXIT);
    CHECK(wah_mission_goal_kind(6) == WAH_GOAL_OBJECT_EXIT);
    CHECK(wah_mission_goal_kind(20) == WAH_GOAL_SEAL_EXIT);

    /* Миссия 1 на большой карте: 1 точка ОСМОТРЕТЬ, выход закрыт до неё. */
    CHECK(wah_mission_init(&m, &FAR_MAP, 1, 21u) == 1);
    wah_mission_setup_goals(&m, 1, 1);
    CHECK(wah_mission_goal_points_total(&m) == 1);
    CHECK(wah_mission_goal_points_done(&m) == 0);
    CHECK(m.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE);
    CHECK(wah_mission_goal_examine_total(&m) == 1);
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_objectives_total(&m) == 1);
    CHECK(wah_mission_objectives_done(&m) == 0);
    {
        int gx = (int)m.goal_point_x[0];
        int gy = (int)m.goal_point_y[0];
        int dx = gx - 1;
        int dy = gy - 1;

        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        CHECK(dx + dy >= WAH_MISSION_GOAL_MIN_DIST);
        CHECK(wah_mission_exit_zone_hit(&FAR_MAP, gx, gy) == 0);
        CHECK(FAR_ROWS[gy * 20 + gx] == '.');
        /* objects[] — основа: единственный объект карты взят под точку. */
        CHECK(gx == 18 && gy == 8);
        CHECK(wah_mission_interact(&m, gx, gy) == 1);
        CHECK(wah_mission_goal_points_done(&m) == 1);
        CHECK(wah_mission_objectives_done(&m) == 1);
        CHECK(wah_mission_interact(&m, gx, gy) == 0); /* одноразово */
        CHECK(wah_mission_exit_open(&m) == 1);
        CHECK(wah_mission_goal_examine_done(&m) == 1);
    }
    /* clear_goals возвращает поведение без точек (старые блоки). */
    wah_mission_clear_goals(&m);
    CHECK(m.goal_point_count == 0u && m.goal_point_done_count == 0u);
    CHECK(wah_mission_exit_open(&m) == 1);

    /* Миссия 2: 2 точки (ОСМОТРЕТЬ + ВКЛЮЧИТЬ), точка 0 — объект карты. */
    CHECK(wah_mission_init(&m, &FAR_MAP, 2, 22u) == 1);
    wah_mission_setup_goals(&m, 1, 1);
    CHECK(m.goal_point_count == 2u);
    CHECK(m.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE);
    CHECK(m.goal_point_type[1] == WAH_GOAL_POINT_SWITCH_ON);
    CHECK(m.goal_point_x[0] == 18u && m.goal_point_y[0] == 8u);
    for (i = 0; i < 2; i++) {
        int gx = (int)m.goal_point_x[i];
        int gy = (int)m.goal_point_y[i];
        int dx = gx - 1;
        int dy = gy - 1;

        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        CHECK(dx + dy >= WAH_MISSION_GOAL_MIN_DIST);
        CHECK(FAR_ROWS[gy * 20 + gx] == '.');
        CHECK(wah_mission_exit_zone_hit(&FAR_MAP, gx, gy) == 0);
        for (j = 0; j < i; j++) {
            int px = gx - (int)m.goal_point_x[j];
            int py = gy - (int)m.goal_point_y[j];
            if (px < 0) {
                px = -px;
            }
            if (py < 0) {
                py = -py;
            }
            CHECK(px + py >= WAH_MISSION_GOAL_MIN_GAP);
        }
    }

    /* Миссия 7 (7 % 4 == 3) на TEST_MAP: маркеры (3 объекта) + 2 точки. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 7, 23u) == 1);
    wah_mission_setup_goals(&m, 1, 2);
    CHECK(wah_mission_goal_points_total(&m) == 2);
    CHECK(wah_mission_objectives_total(&m) == 5);
    for (i = 0; i < 2; i++) {
        /* цели-точки не садятся на цель-объекты (маркеры 0..2) */
        for (j = 0; j < 3; j++) {
            CHECK(!((int)m.goal_point_x[i] == (int)TEST_MAP.objects[j].x &&
                    (int)m.goal_point_y[i] == (int)TEST_MAP.objects[j].y));
        }
    }
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_interact(&m, 2, 2) == 1);
    CHECK(wah_mission_interact(&m, 3, 2) == 1);
    CHECK(wah_mission_interact(&m, 4, 2) == 1);
    CHECK(m.markers_taken == 3u);
    CHECK(wah_mission_objectives_done(&m) == 3);
    CHECK(wah_mission_exit_open(&m) == 0); /* точки ещё не выполнены */
    for (i = 0; i < 2; i++) {
        CHECK(wah_mission_interact(&m, (int)m.goal_point_x[i],
                                   (int)m.goal_point_y[i]) == 1);
    }
    CHECK(wah_mission_exit_open(&m) == 1);

    /* Миссия 3 (3 % 4 == 3) на FAR: 2 точки, object[0] — реликвия (не точка). */
    CHECK(wah_mission_init(&m, &FAR_MAP, 3, 24u) == 1);
    wah_mission_setup_goals(&m, 1, 1);
    CHECK(m.goal_point_count == 2u);
    for (i = 0; i < 2; i++) {
        CHECK(!((int)m.goal_point_x[i] == 18 && (int)m.goal_point_y[i] == 8));
    }
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_interact(&m, 18, 8) == 1); /* реликвия */
    CHECK(m.object_taken == 1u);
    CHECK(wah_mission_exit_open(&m) == 0); /* точки ещё нет */
    for (i = 0; i < 2; i++) {
        CHECK(wah_mission_interact(&m, (int)m.goal_point_x[i],
                                   (int)m.goal_point_y[i]) == 1);
    }
    CHECK(wah_mission_exit_open(&m) == 1);

    /* Маленькая карта: точек нет (нет места >=8 от старта) — как раньше. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 2, 25u) == 1);
    CHECK(wah_mission_exit_open(&m) == 0);
}

/* T-0113: лорные имена/результаты целей-точек, XP миссий, реликвия 15%/гарантия. */
static void test_t0113(void)
{
    const wah_goal_lore *l;
    int no;
    int k;

    /* Примеры из TZ_V8 §T-0113. */
    l = wah_mission_goal_lore(1, WAH_GOAL_POINT_EXAMINE);
    CHECK(l != NULL && strcmp(l->name, "КОГИТАТОРНАЯ КЕЛЬЯ") == 0 &&
          strcmp(l->result, "КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ") == 0 &&
          strcmp(l->hud, "КЕЛЬЯ") == 0);
    l = wah_mission_goal_lore(2, WAH_GOAL_POINT_SWITCH_ON);
    CHECK(l != NULL && strcmp(l->name, "ТЕЛЕПОРТНАЯ КАМЕРА") == 0 &&
          strcmp(l->result, "АППАРАТ АКТИВЕН") == 0);
    l = wah_mission_goal_lore(3, WAH_GOAL_POINT_EXAMINE);
    CHECK(l != NULL && strcmp(l->name, "РЕЛИКВАРИЙ") == 0 &&
          strcmp(l->result, "ПЕЧАТЬ ЦЕЛА — РЕЛИКВИЯ РЯДОМ") == 0);
    l = wah_mission_goal_lore(4, WAH_GOAL_POINT_SWITCH_OFF);
    CHECK(l != NULL && strcmp(l->name, "ГЕНЕРАТОР") == 0 &&
          strcmp(l->result, "ТОК В НОРМЕ") == 0);

    /* T-0141: все 20 миссий × 3 типа — запись есть, строки не пусты и влезают. */
    for (no = 1; no <= 20; no++) {
        for (k = 1; k <= 3; k++) {
            l = wah_mission_goal_lore(no, k);
            CHECK(l != NULL && l->name != NULL && l->result != NULL &&
                  l->hud != NULL);
            CHECK(strlen(l->name) > 0u && strlen(l->result) > 0u &&
                  strlen(l->hud) > 0u);
            /* UTF-8: кириллица 2 байта/знак -> лимиты в байтах (<=40 / <=10 знаков) */
            CHECK(strlen(l->result) <= 80u); /* одна строка sub на плашке */
            CHECK(strlen(l->hud) <= 20u);    /* HUD 240 px */
        }
    }
    CHECK(wah_mission_goal_lore(0, WAH_GOAL_POINT_EXAMINE) == NULL);
    CHECK(wah_mission_goal_lore(21, WAH_GOAL_POINT_EXAMINE) == NULL);
    CHECK(wah_mission_goal_lore(1, WAH_GOAL_POINT_NONE) == NULL);

    /* T-0146 (TZ_V10 §1D): реликвии тира 4 за миссии 11..20 + pity.
     * Миссии 1..10 — без реликвии (relic == -1, броска нет). */
    for (k = 0; k < 100; k++) {
        wah_game g;
        wah_mission m;
        wah_mission_reward rw;
        int no = k % 10 + 1;

        game_init(&g, 5000u + (uint64_t)k, 0u);
        CHECK(wah_mission_init(&m, &TEST_MAP, no, (uint32_t)(k + 1)) == 1);
        m.mission_done = 1u;
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
        CHECK(m.reward_relic_guaranteed == 0u);
        CHECK(m.reward_relic_roll == 0u);
        CHECK(rw.relic == -1);
        CHECK(g.progress.missionRelicTries[no - 1] == 0u);
    }
    /* Миссии 11..20: бросок есть, реликвия — строго своя по номеру миссии. */
    for (k = 0; k < 100; k++) {
        wah_game g;
        wah_mission m;
        wah_mission_reward rw;
        int no = k % 10 + 11;
        int idx = wah_mission_relic_index((uint8_t)no);

        game_init(&g, 6000u + (uint64_t)k, 0u);
        CHECK(wah_mission_init(&m, &TEST_MAP, no, (uint32_t)(k + 7)) == 1);
        m.mission_done = 1u;
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
        CHECK(m.reward_relic_roll >= 1u && m.reward_relic_roll <= 100u);
        CHECK(rw.relic == -1 || rw.relic == idx);
        if (rw.relic == idx) {
            CHECK(g.progress.missionRelicTries[no - 1] == 0u);
            CHECK(wah_relic_has(&g.progress, (uint8_t)idx) == 1);
        } else {
            CHECK(g.progress.missionRelicTries[no - 1] == 1u);
            CHECK(wah_relic_count_tier(&g.progress, 4u) == 0u);
        }
    }
}

/* T-0114: минимум 5–6 генокрадов в волне: wave_total = 5 + rand % (mission_no + 1). */
static void test_t0114(void)
{
    wah_mission m;
    int seed;
    int i;
    int min1 = 99, max1 = 0;
    int min6 = 99, max6 = 0;
    int empty6 = 0;
    int nonempty6 = 0;

    /* Миссия 1: 5–6; миссия 6: 5–11. Первая волна гарантированно не пустая. */
    for (seed = 1; seed <= 400; seed++) {
        CHECK(wah_mission_init(&m, &TEST_MAP, 1, (uint32_t)(seed * 2654435761u)) == 1);
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS, 1, 2);
        CHECK(m.wave_empty == 0u && m.phase == WAH_WAVE_SPAWN);
        CHECK(m.wave_total >= 5u && m.wave_total <= 6u);
        if ((int)m.wave_total < min1) {
            min1 = (int)m.wave_total;
        }
        if ((int)m.wave_total > max1) {
            max1 = (int)m.wave_total;
        }
        CHECK(wah_mission_init(&m, &TEST_MAP, 6, (uint32_t)(seed * 40503u + 7u)) == 1);
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS, 1, 2);
        CHECK(m.wave_empty == 0u && m.phase == WAH_WAVE_SPAWN);
        CHECK(m.wave_total >= 5u && m.wave_total <= 11u);
        CHECK(m.wave_total <= WAH_MAP_MAX_ALIENS);
        if ((int)m.wave_total < min6) {
            min6 = (int)m.wave_total;
        }
        if ((int)m.wave_total > max6) {
            max6 = (int)m.wave_total;
        }
    }
    CHECK(min1 == 5 && max1 == 6);
    CHECK(min6 == 5 && max6 == 11);

    /* Пустые волны по d100 остались (не трогали): пустая — пусто, непустая — 5..10
     * (миссия 5: доля пустых 5%, у 6-й она 0). */
    for (seed = 1; seed <= 400; seed++) {
        CHECK(wah_mission_init(&m, &TEST_MAP, 5, (uint32_t)(seed * 7919u)) == 1);
        m.first_wave = 0u;
        m.timer_ms = 1.0;
        run_ms(&m, 2.0, 1, 2);
        if (m.wave_empty) {
            empty6++;
        } else {
            nonempty6++;
            CHECK(m.wave_total >= 5u && m.wave_total <= 10u);
        }
    }
    CHECK(empty6 > 0 && nonempty6 > 0);

    /* Мобы спавнятся по 1.2 с и дохнут: волна доходит до HUNT и чистится в CLEAR. */
    for (seed = 1; seed <= 50; seed++) {
        int trial;
        CHECK(wah_mission_init(&m, &TEST_MAP, 6, (uint32_t)(seed * 1009u + 3u)) == 1);
        run_ms(&m, WAH_MISSION_FIRST_WAVE_MS, 1, 2);
        if (m.wave_empty) {
            continue;
        }
        trial = (int)m.wave_total;
        /* (trial-1) интервалов по 1.2 с + запас. */
        run_ms(&m, (double)(trial - 1) * WAH_WAVE_SPAWN_INTERVAL_MS + 500.0, 1, 2);
        CHECK(m.wave_spawned == m.wave_total && m.mob_count == m.wave_total);
        CHECK(m.wave_alive == m.wave_total);
        CHECK(m.phase == WAH_WAVE_HUNT);
        for (i = 0; i < (int)m.mob_count; i++) {
            CHECK(m.mobs[i].alive == 1u);
            CHECK(wah_mission_kill_mob_at(&m, m.mobs[i].x, m.mobs[i].y) == 1);
        }
        CHECK(m.wave_alive == 0u);
        CHECK(m.phase == WAH_WAVE_CLEAR);
    }
}


/* T-0115: пока идёт засада — таймер миссии и таймеры волны стоят. */
static void test_t0115(void)
{
    wah_mission m;
    double t0;
    double w0;

    /* IDLE: timer_ms до следующей волны стоит. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 9u) == 1);
    m.phase = WAH_WAVE_IDLE;
    m.timer_ms = 5000.0;
    m.ambush_active = 1u;
    m.ambush_left = 1u;
    m.mobs[0].alive = 1u;
    m.mobs[0].x = 2u;
    m.mobs[0].y = 2u;
    m.mob_count = 1u;
    t0 = m.time_left_ms;
    w0 = m.timer_ms;
    wah_mission_update(&m, 1000.0, 5, 5);
    CHECK(m.time_left_ms == t0);
    CHECK(m.timer_ms == w0);
    CHECK(m.phase == WAH_WAVE_IDLE);

    /* SPAWN: спавн и таймер спавна стоят. */
    m.phase = WAH_WAVE_SPAWN;
    m.wave_total = 5u;
    m.wave_spawned = 0u;
    m.spawn_ms = 0.0;
    wah_mission_update(&m, 5000.0, 5, 5);
    CHECK(m.wave_spawned == 0u);
    CHECK(m.spawn_ms == 0.0);
    CHECK(m.time_left_ms == t0);

    /* HUNT: таймаут волны hunt_ms стоит. */
    m.phase = WAH_WAVE_HUNT;
    m.wave_alive = 1u;
    m.wave_spawned = 5u;
    m.hunt_ms = 100.0;
    wah_mission_update(&m, 3000.0, 5, 5);
    CHECK(m.hunt_ms == 100.0);
    CHECK(m.phase == WAH_WAVE_HUNT);
    CHECK(m.time_left_ms == t0);

    /* Засада кончилась — таймеры снова тикают. */
    m.ambush_active = 0u;
    m.ambush_left = 0u;
    m.phase = WAH_WAVE_IDLE;
    m.timer_ms = 5000.0;
    t0 = m.time_left_ms;
    wah_mission_update(&m, 1000.0, 5, 5);
    CHECK(m.time_left_ms == t0 - 1000.0);
    CHECK(m.timer_ms == 4000.0);

    /* Провал по таймеру во время засады не наступает. */
    m.ambush_active = 1u;
    m.ambush_left = 1u;
    m.time_left_ms = 500.0;
    m.failed = 0u;
    wah_mission_update(&m, 1000.0, 5, 5);
    CHECK(m.failed == 0u);
    CHECK(m.time_left_ms == 500.0);
}

/* T-0139: seed миссии от часов, миграция ловушек, размер засады. */
static void test_t0139(void)
{
    wah_mission m;
    int i;
    int n;
    int changed;

    /* seed: разные часы → разные, одинаковые входы → один и тот же. */
    CHECK(wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) !=
          wah_mission_seed_mix(1001u, 1u, 5u, 3u, 77u));
    CHECK(wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) ==
          wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u));
    CHECK(wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) !=
          wah_mission_seed_mix(1000u, 2u, 5u, 3u, 77u));
    CHECK(wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) !=
          wah_mission_seed_mix(1000u, 1u, 5u, 3u, 78u));
    CHECK(wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) != 0u);

    /* Два seed → разные наборы ловушек; один seed → одинаковые. */
    {
        uint8_t ax[WAH_MISSION_MAX_TRAPS];
        uint8_t ay[WAH_MISSION_MAX_TRAPS];
        int na;

        CHECK(wah_mission_init(&m, &TEST_MAP, 1, 111u) == 1);
        wah_mission_setup_traps(&m, 1, 1);
        na = (int)m.trap_count;
        CHECK(na >= 4);
        for (i = 0; i < na; i++) {
            ax[i] = m.trap_x[i];
            ay[i] = m.trap_y[i];
        }
        CHECK(wah_mission_init(&m, &TEST_MAP, 1, 111u) == 1);
        wah_mission_setup_traps(&m, 1, 1);
        changed = 0;
        for (i = 0; i < na; i++) {
            if (m.trap_x[i] != ax[i] || m.trap_y[i] != ay[i]) {
                changed++;
            }
        }
        CHECK(changed == 0);
        CHECK(wah_mission_init(&m, &TEST_MAP, 1, 222u) == 1);
        wah_mission_setup_traps(&m, 1, 1);
        changed = 0;
        for (i = 0; i < na; i++) {
            if (m.trap_x[i] != ax[i] || m.trap_y[i] != ay[i]) {
                changed++;
            }
        }
        CHECK(changed > 0);
    }

    /* Размер засады по номеру: 1 (1–5), 2 (6–10), 3 (11–15), 4 (16–20). */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 9u) == 1);
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 1);
    CHECK(wah_mission_init(&m, &TEST_MAP, 5, 9u) == 1);
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 1);
    CHECK(wah_mission_init(&m, &TEST_MAP, 6, 9u) == 1);
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 2);
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 9u) == 1);
    m.mission_no = 11u; /* init пока клампит на 6; T-0141 расширит кампанию */
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 3);
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 9u) == 1);
    m.mission_no = 16u;
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 4);

    /* Миграция напрямую: k2 = 1 + mission_no/6, манхэттен >= 6 от игрока. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 321u) == 1);
    wah_mission_setup_traps(&m, 1, 1);
    n = (int)m.trap_count;
    {
        uint8_t ox[WAH_MISSION_MAX_TRAPS];
        uint8_t oy[WAH_MISSION_MAX_TRAPS];

        for (i = 0; i < n; i++) {
            ox[i] = m.trap_x[i];
            oy[i] = m.trap_y[i];
        }
        CHECK(wah_mission_migrate_traps(&m, 1, 1) == 1);
        changed = 0;
        for (i = 0; i < n; i++) {
            if (m.trap_x[i] != ox[i] || m.trap_y[i] != oy[i]) {
                int dx = (int)m.trap_x[i] - 1;
                int dy = (int)m.trap_y[i] - 1;

                if (dx < 0) {
                    dx = -dx;
                }
                if (dy < 0) {
                    dy = -dy;
                }
                CHECK(dx + dy >= WAH_MISSION_TRAP_MIGRATE_DIST);
                CHECK(!(m.trap_x[i] == m.trap_start_x &&
                        m.trap_y[i] == m.trap_start_y));
                CHECK(wah_mission_goal_point_at(&m, (int)m.trap_x[i],
                                                (int)m.trap_y[i]) < 0);
                changed++;
            }
        }
        CHECK(changed == 1);
    }

    /* После зачистки волны (BREATHE→IDLE) 1–2 ловушки меняют координаты. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 6, 321u) == 1);
    wah_mission_setup_traps(&m, 1, 1);
    n = (int)m.trap_count;
    {
        uint8_t ox[WAH_MISSION_MAX_TRAPS];
        uint8_t oy[WAH_MISSION_MAX_TRAPS];

        for (i = 0; i < n; i++) {
            ox[i] = m.trap_x[i];
            oy[i] = m.trap_y[i];
        }
        m.timer_ms = 1e9;
        m.phase = WAH_WAVE_CLEAR;
        m.wave_alive = 0u;
        m.wave_spawned = m.wave_total;
        wah_mission_update(&m, 16.0, 1, 1);
        CHECK(m.phase == WAH_WAVE_BREATHE);
        wah_mission_update(&m, WAH_WAVE_BREATHE_MS + 50.0, 1, 1);
        CHECK(m.phase == WAH_WAVE_IDLE);
        CHECK(m.waves_cleared == 1u);
        changed = 0;
        for (i = 0; i < n; i++) {
            if (m.trap_x[i] != ox[i] || m.trap_y[i] != oy[i]) {
                changed++;
            }
        }
        CHECK(changed >= 1 && changed <= 2);
    }

    /* После отбитой засады (kill_mob -> pending -> update) тоже миграция. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 1, 555u) == 1);
    wah_mission_setup_traps(&m, 1, 1);
    n = (int)m.trap_count;
    CHECK(wah_mission_ambush_spawn(&m, 5, 5) == 1);
    CHECK(m.ambush_migrate_pending == 0u);
    CHECK(wah_mission_kill_mob_at(&m, (int)m.mobs[0].x, (int)m.mobs[0].y) == 1);
    CHECK(m.ambush_migrate_pending == 1u);
    {
        uint8_t ox[WAH_MISSION_MAX_TRAPS];
        uint8_t oy[WAH_MISSION_MAX_TRAPS];

        for (i = 0; i < n; i++) {
            ox[i] = m.trap_x[i];
            oy[i] = m.trap_y[i];
        }
        m.timer_ms = 1e9;
        m.phase = WAH_WAVE_IDLE;
        wah_mission_update(&m, 16.0, 5, 5);
        CHECK(m.ambush_migrate_pending == 0u);
        changed = 0;
        for (i = 0; i < n; i++) {
            if (m.trap_x[i] != ox[i] || m.trap_y[i] != oy[i]) {
                changed++;
            }
        }
        CHECK(changed == 1);
    }
}

/* T-0141 (TZ_V10 §1E): режим «УСКОРЕНИЕ ×5» открывает все 20 миссий сразу,
 * в ×1 гейт работает по уровню + цепочке. */
static void test_t0141_x5(void)
{
    wah_game g;
    int m;

    game_init(&g, 77u, 0u);
    g.marine.level = 1u;
    g.progress.missionsDone = 0u;
    CHECK(wah_mission_unlocked_game(&g, 1) == 1);
    CHECK(wah_mission_unlocked_game(&g, 2) == 0);
    CHECK(wah_mission_unlocked_game(&g, 20) == 0);
    game_set_time_scale(&g, 5u, 0u);
    for (m = 1; m <= WAH_MISSION_COUNT; m++) {
        CHECK(wah_mission_unlocked_game(&g, m) == 1);
    }
    game_set_time_scale(&g, 1u, 0u);
    g.marine.level = 35u;
    g.progress.missionsDone = 0xFFFFFu; /* все 20 бит */
    CHECK(wah_mission_unlocked_game(&g, 20) == 1);
    g.progress.missionsDone = 0u;
    CHECK(wah_mission_unlocked_game(&g, 20) == 0);
    CHECK(wah_mission_unlocked_game(NULL, 20) == 0);
}

int main(void)
{
    test_table();
    test_reward_t097();
    test_wave_phases();
    test_t0100();
    test_goals();
    test_progress_save();
    test_t0105();
    test_t0113();
    test_t0114();
    test_t0115();
    test_t0139();
    test_t0141_x5();
    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
