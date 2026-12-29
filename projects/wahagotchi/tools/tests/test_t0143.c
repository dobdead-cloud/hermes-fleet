/* T-0143 (TZ_V9 §5 ред. 28.12 + TZ_V10 §3): бой с Патриархом — комбо
 * (рост/максимум/сброс), фазы (ритм/двойной замах), окно парирования 0.8 с,
 * добивание, победа/поражение, тексты победы. */
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "mapmission.h"
#include "patriarch.h"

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

/* Прогнать время до состояния need (шаг 10 мс). 1 — дошли. */
static int run_until(wah_patriarch *p, int need, double max_ms, int *dmg_out)
{
    double spent = 0.0;

    while (p->state != (uint8_t)need && spent < max_ms) {
        int d = wah_patriarch_update(p, 10.0);
        if (dmg_out != NULL) {
            *dmg_out += d;
        }
        if (d != 0 && dmg_out == NULL) {
            return 0;
        }
        spent += 10.0;
    }
    return p->state == (uint8_t)need;
}

/* Чистый бой без ошибок: в окне парирования — [паррировать], в окне удара —
 * [удар]. Возвращает число ударов; -1 — сбой (не парировалось/не ударилось).
 * dmgs[] — нанесённый урон по порядку. */
static int play_clean(wah_patriarch *p, int max_hits, int *dmgs, int *ndmg)
{
    int hits = 0;
    int guard = 0;

    while (p->state != WAH_PAT_DEAD && hits < max_hits && guard++ < 200000) {
        if (p->state == WAH_PAT_PARRY) {
            if (wah_patriarch_press_b(p) != 2) {
                return -1;
            }
        } else if (p->state == WAH_PAT_REPLY) {
            uint32_t before = p->hits;

            if (wah_patriarch_press_b(p) != 1 || p->hits != before + 1u) {
                return -2;
            }
            if (dmgs != NULL && ndmg != NULL) {
                dmgs[*ndmg] = p->last_hit_dmg;
                (*ndmg)++;
            }
            hits++;
        } else if (wah_patriarch_update(p, 10.0) != 0) {
            return -3; /* в чистом бою урон игроку не должен прилетать */
        }
    }
    return hits;
}

static void test_init_start(void)
{
    wah_patriarch p;

    wah_patriarch_init(&p, 0);
    CHECK(p.hp == 120);
    CHECK(p.hp_max == 120);
    CHECK(p.phase == 1u);
    CHECK(p.state == WAH_PAT_WAIT);
    CHECK(p.combo == 0u);
    CHECK(wah_patriarch_combo_pct(&p) == 100);
    CHECK(wah_patriarch_hit_dmg(&p) == 12);

    /* До старта бой не идёт: время и [B] ничего не делают. */
    CHECK(wah_patriarch_update(&p, 5000.0) == 0);
    CHECK(p.state == WAH_PAT_WAIT);
    CHECK(wah_patriarch_press_b(&p) == 0);

    wah_patriarch_start(&p);
    CHECK(p.state == WAH_PAT_RHYTHM);
    CHECK(wah_patriarch_rhythm_ms(&p) == 2500.0);
    CHECK(p.phase == 1u);

    /* Повторный старт бой не перезапускает. */
    p.t_ms = 1000.0;
    wah_patriarch_start(&p);
    CHECK(p.state == WAH_PAT_RHYTHM);
    CHECK(p.t_ms == 1000.0);
}

static void test_base_cycle(void)
{
    wah_patriarch p;

    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);

    /* Ритм 2.5 с -> замах 0.6 с -> окно парирования 0.8 с. */
    CHECK(wah_patriarch_update(&p, 2499.0) == 0);
    CHECK(p.state == WAH_PAT_RHYTHM);
    CHECK(wah_patriarch_update(&p, 1.0) == 0);
    CHECK(p.state == WAH_PAT_WINDUP);

    /* В замахе [B] не считается. */
    CHECK(wah_patriarch_press_b(&p) == 0);
    CHECK(p.state == WAH_PAT_WINDUP);
    CHECK(wah_patriarch_update(&p, 599.0) == 0);
    CHECK(p.state == WAH_PAT_WINDUP);
    CHECK(wah_patriarch_update(&p, 1.0) == 0);
    CHECK(p.state == WAH_PAT_PARRY);
    CHECK(WAH_PATRIARCH_PARRY_MS == 800.0);

    /* [B] в окне парирования -> парировано, окно удара 1.2 с. */
    CHECK(wah_patriarch_press_b(&p) == 2);
    CHECK(p.state == WAH_PAT_REPLY);
    CHECK(p.parries == 1u);
    CHECK(p.hp == 120);

    /* [B] в окне удара -> удар 12 x 1.0 = 12. */
    CHECK(wah_patriarch_press_b(&p) == 1);
    CHECK(p.last_hit_dmg == 12);
    CHECK(p.hp == 108);
    CHECK(p.hits == 1u);
    CHECK(p.series_done == 1u);
    CHECK(p.combo == 1u);
    CHECK(wah_patriarch_combo_pct(&p) == 125);
    CHECK(wah_patriarch_hit_dmg(&p) == 15);
    /* После удара — ритм (фаза 1, одиночный замах). */
    CHECK(p.state == WAH_PAT_RHYTHM);
}

static void test_parry_and_reply_miss(void)
{
    wah_patriarch p;

    /* Промах парирования: 20 урона игроку, комбо = 0, снова ритм. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);
    p.combo = 2u;
    CHECK(run_until(&p, WAH_PAT_PARRY, 5000.0, NULL));
    CHECK(wah_patriarch_update(&p, 799.0) == 0);
    CHECK(p.state == WAH_PAT_PARRY); /* окно ещё идёт */
    CHECK(wah_patriarch_update(&p, 1.0) == 20);
    CHECK(p.parry_misses == 1u);
    CHECK(p.combo == 0u);
    CHECK(wah_patriarch_combo_pct(&p) == 100);
    CHECK(p.state == WAH_PAT_RHYTHM);
    CHECK(p.hp == 120); /* игрок бьёт Патриарха, не наоборот */

    /* Пропущенное окно удара: комбо = 0, урона игроку нет. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);
    p.combo = 3u;
    CHECK(run_until(&p, WAH_PAT_PARRY, 5000.0, NULL));
    CHECK(wah_patriarch_press_b(&p) == 2);
    CHECK(p.state == WAH_PAT_REPLY);
    CHECK(wah_patriarch_update(&p, 1199.0) == 0);
    CHECK(p.state == WAH_PAT_REPLY);
    CHECK(wah_patriarch_update(&p, 1.0) == 0);
    CHECK(p.reply_misses == 1u);
    CHECK(p.combo == 0u);
    CHECK(p.state == WAH_PAT_RHYTHM);
    CHECK(p.hp == 120);
}

static void test_clean_fight_numbers(void)
{
    wah_patriarch p;
    int dmgs[32];
    int ndmg = 0;
    int i;
    int sum = 0;

    /* TZ_V9 §5: без ошибок 7 серий 12+15+18+21+24+24+24 = 138 > 120. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);
    CHECK(play_clean(&p, 20, dmgs, &ndmg) == 7);
    CHECK(ndmg == 7);
    for (i = 0; i < ndmg; i++) {
        sum += dmgs[i];
    }
    CHECK(dmgs[0] == 12);
    CHECK(dmgs[1] == 15);
    CHECK(dmgs[2] == 18);
    CHECK(dmgs[3] == 21);
    CHECK(dmgs[4] == 24);
    CHECK(dmgs[5] == 24);
    CHECK(dmgs[6] == 24);
    CHECK(sum == 138);
    CHECK(p.hp == 0);
    CHECK(wah_patriarch_victory(&p) == 1);
    CHECK(p.state == WAH_PAT_DEAD);
    CHECK(p.parries == 7u);
    CHECK(p.hits == 7u);
    CHECK(p.parry_misses == 0u);
    CHECK(p.reply_misses == 0u);
    CHECK(wah_patriarch_update(&p, 10000.0) == 0);
    CHECK(wah_patriarch_press_b(&p) == 0);
}

static void test_combo_cap(void)
{
    wah_patriarch p;
    int dmgs[32];
    int ndmg = 0;

    /* Огромный HP: 8 чистых серий, множитель упирается в 2.0 (ступень 4). */
    wah_patriarch_init(&p, 10000);
    wah_patriarch_start(&p);
    CHECK(play_clean(&p, 8, dmgs, &ndmg) == 8);
    CHECK(p.combo == 4u);
    CHECK(wah_patriarch_combo_pct(&p) == 200);
    CHECK(dmgs[4] == 24);
    CHECK(dmgs[5] == 24);
    CHECK(dmgs[6] == 24);
    CHECK(dmgs[7] == 24);
    /* Сброс после ошибки возвращает множитель к 1.0. */
    CHECK(run_until(&p, WAH_PAT_PARRY, 5000.0, NULL));
    CHECK(wah_patriarch_update(&p, 800.0) == 20);
    CHECK(p.combo == 0u);
    CHECK(wah_patriarch_combo_pct(&p) == 100);
}

static void test_phases(void)
{
    wah_patriarch p;

    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    p.hp = 121 - 1; /* 120 -> фаза 1 */
    CHECK(wah_patriarch_phase_for_hp(&p) == 1);
    p.hp = 80; /* 66.67% -> фаза 1 */
    CHECK(wah_patriarch_phase_for_hp(&p) == 1);
    p.hp = 79; /* 65.8% -> фаза 2 */
    CHECK(wah_patriarch_phase_for_hp(&p) == 2);
    p.hp = 40; /* 33.3% -> фаза 2 */
    CHECK(wah_patriarch_phase_for_hp(&p) == 2);
    p.hp = 39; /* 32.5% -> фаза 3 */
    CHECK(wah_patriarch_phase_for_hp(&p) == 3);
    p.hp = 1;
    CHECK(wah_patriarch_phase_for_hp(&p) == 3);

    /* Фаза 2: ритм 2.0 с, двойной замах — два замаха подряд без паузы. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    p.hp = 75;
    wah_patriarch_start(&p);
    CHECK(p.phase == 2u);
    CHECK(wah_patriarch_rhythm_ms(&p) == 2000.0);
    CHECK(run_until(&p, WAH_PAT_WINDUP, 3000.0, NULL));
    CHECK(p.swing_left == 2u);
    CHECK(p.double_swing == 1u);
    CHECK(run_until(&p, WAH_PAT_PARRY, 1000.0, NULL));
    CHECK(wah_patriarch_press_b(&p) == 2);
    CHECK(wah_patriarch_press_b(&p) == 1);
    /* После первого удара двойного замаха — сразу новый замах, без ритма. */
    CHECK(p.state == WAH_PAT_WINDUP);
    CHECK(p.swing_left == 1u);
    CHECK(p.combo == 1u);
    CHECK(p.hp == 75 - 12);
    /* Второй замах: окно парирования то же (0.8 с), но проверяем, что окно
     * в фазе 2 не сужается. */
    CHECK(run_until(&p, WAH_PAT_PARRY, 1000.0, NULL));
    CHECK(wah_patriarch_update(&p, 799.0) == 0);
    CHECK(p.state == WAH_PAT_PARRY);
    CHECK(wah_patriarch_press_b(&p) == 2);
    CHECK(wah_patriarch_press_b(&p) == 1);
    CHECK(p.last_hit_dmg == 15); /* комбо 2-й серии: 12 x 1.25 */
    CHECK(p.state == WAH_PAT_RHYTHM); /* серия из двух замахов закрыта */

    /* Фаза 3: ритм 1.5 с, тоже двойной замах. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    p.hp = 39;
    wah_patriarch_start(&p);
    CHECK(p.phase == 3u);
    CHECK(wah_patriarch_rhythm_ms(&p) == 1500.0);
    CHECK(run_until(&p, WAH_PAT_WINDUP, 2500.0, NULL));
    CHECK(p.swing_left == 2u);
    CHECK(run_until(&p, WAH_PAT_PARRY, 1000.0, NULL));
    CHECK(wah_patriarch_update(&p, 799.0) == 0);
    CHECK(p.state == WAH_PAT_PARRY); /* окно 0.8 с и в фазе 3 */
}

static void test_fail_and_texts(void)
{
    wah_patriarch p;

    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);
    CHECK(wah_patriarch_failed(&p) == 0);
    wah_patriarch_player_dead(&p);
    CHECK(wah_patriarch_failed(&p) == 1);
    CHECK(p.state == WAH_PAT_FAILED);
    CHECK(wah_patriarch_victory(&p) == 0);
    CHECK(wah_patriarch_update(&p, 5000.0) == 0);
    CHECK(wah_patriarch_press_b(&p) == 0);

    /* Смерть игрока после победы не перетирает победу. */
    wah_patriarch_init(&p, WAH_PATRIARCH_HP);
    wah_patriarch_start(&p);
    CHECK(play_clean(&p, 20, NULL, NULL) == 7);
    CHECK(wah_patriarch_victory(&p) == 1);
    wah_patriarch_player_dead(&p);
    CHECK(wah_patriarch_victory(&p) == 1);
    CHECK(wah_patriarch_failed(&p) == 0);

    CHECK(strcmp(wah_patriarch_victory_text(), "ПАТРИАРХ ПОВЕРЖЕН") == 0);
    CHECK(strcmp(wah_patriarch_lore_text(), "ГРЕХ ПРОКЛЯТИЯ ЗАЧИЩЕН") == 0);
}

/* ---- T-0143: интеграция финала — миссия 20: 4 улья -> Патриарх -> победа ---- */

static const char FINAL_ROWS[] =
    "############"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "############";

/* Миссия 20: 4 ROOM-зоны (улей-комнаты cleanse), '!'-тайла и exit-зоны нет. */
static const wah_map_def FINAL_MAP = {
    "hist2_4", 12u, 10u, FINAL_ROWS,
    1u, { { 1u, 1u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    4u, { { 2u, 2u, 1u, 1u, WAH_MAP_ZONE_ROOM }, { 3u, 2u, 1u, 1u, WAH_MAP_ZONE_ROOM },
          { 4u, 2u, 1u, 1u, WAH_MAP_ZONE_ROOM }, { 5u, 2u, 1u, 1u, WAH_MAP_ZONE_ROOM } },
    0u, { { 0u, 0u, 0u } },
    0u
};

#define T_CUT(cond)                                                           \
    do {                                                                      \
        checks++;                                                             \
        if (!(cond)) {                                                        \
            fails++;                                                          \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
        }                                                                     \
    } while (0)

static void test_final_mission(void)
{
    wah_mission m;
    wah_game g;
    int i;
    int px;
    int py;
    int guard;

    /* T-0143 (TZ_V9 §5): миссия 20 — 4 улья (ROOM-зоны), после них Патриарх. */
    CHECK(wah_mission_init(&m, &FINAL_MAP, 20, 0x1234u) == 1);
    CHECK(m.goal == WAH_GOAL_SEAL_EXIT);
    CHECK(wah_mission_seal_need(&m) == 4u);
    CHECK(m.seal_uses_rooms == 1u);
    CHECK(wah_mission_seals_done(&m) == 0);
    CHECK(wah_mission_patriarch_spawned(&m) == 0);
    CHECK(m.patriarch.state == WAH_PAT_WAIT);
    CHECK(m.patriarch.hp == WAH_PATRIARCH_HP);
    CHECK(FINAL_MAP.rows[(int)m.pat_y * (int)FINAL_MAP.width + (int)m.pat_x] == '.');
    CHECK(wah_mission_exit_open(&m) == 0);
    CHECK(wah_mission_patriarch_active(&m) == 0);

    /* Первые три улья: печать растёт поштучно, Патриарха ещё нет. */
    for (i = 0; i < 3; i++) {
        CHECK(wah_mission_interact(&m, 2 + i, 2) == 1);
        CHECK(wah_mission_seals_done(&m) == i + 1);
        CHECK(m.sealed == 0u);
        CHECK(wah_mission_patriarch_spawned(&m) == 0);
        CHECK(wah_mission_exit_open(&m) == 0);
    }
    CHECK(wah_mission_interact(&m, 2, 2) == 0); /* тот же улей дважды — нет */
    CHECK(wah_mission_seals_done(&m) == 3);
    CHECK(wah_mission_interact(&m, 5, 2) == 1); /* четвёртый улей */
    CHECK(wah_mission_seals_done(&m) == 4);
    CHECK(m.sealed == 1u);
    CHECK(wah_mission_patriarch_spawned(&m) == 1);
    CHECK(m.patriarch.state == WAH_PAT_WAIT); /* ждёт подхода игрока */
    CHECK(wah_mission_exit_open(&m) == 0);   /* выход — только после победы */
    CHECK(wah_mission_patriarch_press_b(&m) == 0);
    CHECK(wah_mission_patriarch_active(&m) == 0);
    CHECK(wah_mission_walk_allowed(&m) == 1);

    px = (int)m.pat_x;
    py = (int)m.pat_y;

    /* Далеко от зала — обмен не начался. */
    CHECK(wah_mission_patriarch_update(&m, 100.0, 1, 1, NULL) == 0);
    CHECK(m.patriarch.state == WAH_PAT_WAIT);
    /* Подошёл (манхэттен <= WAH_MISSION_PATRIARCH_DIST) — бой начался. */
    px = (int)m.pat_x + 1;
    py = (int)m.pat_y;
    CHECK(wah_mission_patriarch_update(&m, 100.0, px, py, NULL) == 0);
    CHECK(m.patriarch.state == WAH_PAT_RHYTHM);
    CHECK(wah_mission_patriarch_active(&m) == 1);
    CHECK(wah_mission_walk_allowed(&m) == 0);

    /* Промах парирования: 20 урона игроку через g, комбо = 0. */
    memset(&g, 0, sizeof(g));
    g.marine.hp = 100u;
    g.marine.armor = 0u;
    for (i = 0; i < 31; i++) {
        CHECK(wah_mission_patriarch_update(&m, 100.0, px, py, NULL) == 0);
    }
    CHECK(m.patriarch.state == WAH_PAT_PARRY); /* ритм 2500 + замах 600 */
    CHECK(wah_mission_patriarch_update(&m, 800.0, px, py, &g) == 20);
    CHECK(g.marine.hp == 80u);
    CHECK(m.patriarch.combo == 0u);
    CHECK(m.patriarch.parry_misses == 1u);
    CHECK(m.patriarch.state == WAH_PAT_RHYTHM); /* фаза 1 — одиночный замах */

    /* Чистый бой: парировать и бить в окна — 7 серий, Патриарх побеждён. */
    guard = 0;
    while (!wah_patriarch_victory(&m.patriarch) && guard++ < 20000) {
        int st = (int)m.patriarch.state;

        if (st == WAH_PAT_PARRY) {
            CHECK(wah_mission_patriarch_press_b(&m) == 2);
        } else if (st == WAH_PAT_REPLY) {
            CHECK(wah_mission_patriarch_press_b(&m) == 1);
        } else {
            CHECK(wah_mission_patriarch_update(&m, 10.0, px, py, &g) == 0);
        }
    }
    CHECK(wah_patriarch_victory(&m.patriarch) == 1);
    CHECK(m.patriarch.hits == 7);
    CHECK(m.mission_done == 0u); /* миссия закрывается тиком update() */
    CHECK(wah_mission_exit_open(&m) == 1);
    wah_mission_update(&m, 16.0, px, py);
    CHECK(m.mission_done == 1u);
    CHECK(m.failed == 0u);

    /* Смерть игрока в дуэли — провал: HP 0, состояние FAILED, миссия не пройдена. */
    CHECK(wah_mission_init(&m, &FINAL_MAP, 20, 0x99u) == 1);
    for (i = 0; i < 4; i++) {
        CHECK(wah_mission_interact(&m, 2 + i, 2) == 1);
    }
    px = (int)m.pat_x + 1;
    py = (int)m.pat_y;
    CHECK(wah_mission_patriarch_update(&m, 10.0, px, py, NULL) == 0);
    for (i = 0; i < 31; i++) {
        (void)wah_mission_patriarch_update(&m, 100.0, px, py, NULL);
    }
    CHECK(m.patriarch.state == WAH_PAT_PARRY);
    memset(&g, 0, sizeof(g));
    g.marine.hp = 10u;
    g.mapMission = 1;
    CHECK(wah_mission_patriarch_update(&m, 800.0, px, py, &g) == 20);
    CHECK(g.pendingDeath == 1u); /* гибель бойца: kill_marine -> новый скаут */
    CHECK(wah_patriarch_failed(&m.patriarch) == 1);
    wah_mission_update(&m, 16.0, px, py);
    CHECK(m.mission_done == 0u);
    CHECK(wah_mission_patriarch_active(&m) == 0);
}

int main(void)
{
    test_init_start();
    test_base_cycle();
    test_parry_and_reply_miss();
    test_clean_fight_numbers();
    test_combo_cap();
    test_phases();
    test_fail_and_texts();
    test_final_mission();
    printf("PASS: checks=%d fails=%d\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
