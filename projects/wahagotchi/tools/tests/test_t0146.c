/* T-0146 (TZ_V10 §1D): реликвии тира 4 за миссии 11..20 + pity 25/50/75/100 %.
 * Миссии 1..10 — без реликвии; уже есть — не падает; тир 4 только миссии. */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "core.h"
#include "game.h"
#include "mapmission.h"
#include "model.h"
#include "patrol.h"
#include "progression.h"
#include "radar.h"
#include "save.h"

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
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u
};

/* ТЗ TZ_V10 §1D: таблица «миссия → реликвия тира 4». */
static const char *const TZ_NAME[10] = {
    "Фрагмент доспеха Данте",   /* 11 */
    "Перо из крыла Примарха",   /* 12 */
    "Реликвия Первого Капитана",/* 13 */
    "Кристалл Астрономикона",   /* 14 */
    "Хроника Девятого легиона", /* 15 */
    "Знамя Осады Терры",        /* 16 */
    "Энкармин-осколок",         /* 17 */
    "Посмертная маска Героя",   /* 18 */
    "Саркофаг Фуриозо",         /* 19 */
    "Слеза Сангвиния"           /* 20 */
};

static void test_table(void)
{
    int m;
    int i;

    for (m = 1; m <= 10; m++) {
        CHECK(wah_mission_relic_index((uint8_t)m) == -1);
    }
    for (m = 11; m <= 20; m++) {
        int idx = wah_mission_relic_index((uint8_t)m);

        CHECK(idx >= 30 && idx <= 39);
        CHECK(wch_relics[idx].tier == 4u);
        CHECK(strcmp(wch_relics[idx].name, TZ_NAME[m - 11]) == 0);
    }
    CHECK(wah_mission_relic_index(0u) == -1);
    CHECK(wah_mission_relic_index(21u) == -1);
    /* Все 10 реликвий тира 4 розданы по одной — без повторов. */
    for (i = 0; i < 10; i++) {
        int j;
        for (j = i + 1; j < 10; j++) {
            CHECK(wah_mission_relic_index((uint8_t)(11 + i)) !=
                  wah_mission_relic_index((uint8_t)(11 + j)));
        }
    }
}

static void test_no_relic_missions_1_10(void)
{
    int k;

    for (k = 0; k < 100; k++) {
        wah_game g;
        wah_mission m;
        wah_mission_reward rw;
        int no = k % 10 + 1;

        game_init(&g, 100u + (uint64_t)k, 0u);
        CHECK(wah_mission_init(&m, &TEST_MAP, no, (uint32_t)(k + 1)) == 1);
        m.mission_done = 1u;
        CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
        CHECK(rw.relic == -1);
        CHECK(m.reward_relic_roll == 0u && m.reward_relic_guaranteed == 0u);
        CHECK(g.progress.missionRelicTries[no - 1] == 0u);
        CHECK(wah_relic_count_tier(&g.progress, 4u) == 0u);
        CHECK(rw.req == 20 + 12 * (no - 1));
    }
}

static void test_chance_pity(void)
{
    wah_game g;
    uint8_t m;

    game_init(&g, 7u, 0u);
    CHECK(wah_mission_relic_chance(&g.progress, 10u) == 0);
    CHECK(wah_mission_relic_chance(&g.progress, 1u) == 0);
    for (m = 11u; m <= 20u; m++) {
        g.progress.missionRelicTries[m - 1u] = 0u;
        CHECK(wah_mission_relic_chance(&g.progress, m) == 25);
        g.progress.missionRelicTries[m - 1u] = 1u;
        CHECK(wah_mission_relic_chance(&g.progress, m) == 50);
        g.progress.missionRelicTries[m - 1u] = 2u;
        CHECK(wah_mission_relic_chance(&g.progress, m) == 75);
        g.progress.missionRelicTries[m - 1u] = 3u;
        CHECK(wah_mission_relic_chance(&g.progress, m) == 100);
        g.progress.missionRelicTries[m - 1u] = 9u; /* мусор в сейве — потолок 100 */
        CHECK(wah_mission_relic_chance(&g.progress, m) == 100);
        g.progress.missionRelicTries[m - 1u] = 0u;
    }
}

static void test_chance_bonus(void)
{
    wah_game g;
    int b1;
    int b2;

    game_init(&g, 11u, 0u);
    CHECK(wah_relic_chance_sum(&g.progress, WCH_RP_RELIC_FIND_MISSION_PCT) == 0);
    CHECK(wah_mission_relic_chance(&g.progress, 12u) == 25);
    /* Когитатор (idx 22) +8 п.п. (T-0150: было 3). */
    CHECK(wah_relic_unlock(&g.progress, 22u) == 1);
    b1 = wah_relic_chance_sum(&g.progress, WCH_RP_RELIC_FIND_MISSION_PCT);
    CHECK(b1 == 8);
    CHECK(wah_mission_relic_chance(&g.progress, 12u) == 25 + b1);
    /* Кровь «Греха Проклятия» (idx 29) +15 п.п. (T-0150: было 5). */
    CHECK(wah_relic_unlock(&g.progress, 29u) == 1);
    b2 = wah_relic_chance_sum(&g.progress, WCH_RP_RELIC_FIND_MISSION_PCT);
    CHECK(b2 == b1 + 15);
    CHECK(wah_mission_relic_chance(&g.progress, 12u) == 25 + b2);
    /* Потолок 100: pity 100 + бонус не превышает 100; на 3-х попытках тоже. */
    g.progress.missionRelicTries[11] = 3u;
    CHECK(wah_mission_relic_chance(&g.progress, 12u) == 100);
    g.progress.missionRelicTries[11] = 2u;
    CHECK(wah_mission_relic_chance(&g.progress, 12u) == 75 + b2);
}

static void test_guaranteed_and_reset(void)
{
    wah_game g;
    wah_mission m;
    wah_mission_reward rw;

    game_init(&g, 21u, 0u);
    g.progress.missionRelicTries[10] = 3u; /* 4-я попытка — 100 % */
    CHECK(wah_mission_init(&m, &TEST_MAP, 11, 77u) == 1);
    m.mission_done = 1u;
    CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
    CHECK(rw.relic == (int)wah_mission_relic_index(11u));
    CHECK(m.reward_relic_guaranteed == 1u);
    CHECK(wah_relic_has(&g.progress, (uint8_t)rw.relic) == 1);
    CHECK(g.progress.missionRelicTries[10] == 0u); /* сброс после выпадения */

    /* Та же миссия ещё раз: реликвия уже есть — не падает, счётчик не трогаем. */
    CHECK(wah_mission_init(&m, &TEST_MAP, 11, 78u) == 1);
    m.mission_done = 1u;
    CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
    CHECK(rw.relic == -1);
    CHECK(m.reward_relic_roll == 0u && m.reward_relic_guaranteed == 0u);
    CHECK(g.progress.missionRelicTries[10] == 0u);
    CHECK(wah_relic_count_tier(&g.progress, 4u) == 1u);
}

static void test_already_owned_never_drops(void)
{
    int k;
    int bad = 0;

    for (k = 0; k < 100; k++) {
        wah_game g;
        wah_mission m;
        wah_mission_reward rw;

        game_init(&g, 300u + (uint64_t)k, 0u);
        CHECK(wah_relic_unlock(&g.progress, 32u) == 1); /* Перо уже есть */
        CHECK(wah_mission_init(&m, &TEST_MAP, 12, (uint32_t)(k + 5)) == 1);
        m.mission_done = 1u;
        if (wah_mission_grant_reward(&m, &g, &rw) != 1 || rw.relic != -1 ||
            m.reward_relic_roll != 0u || m.reward_relic_guaranteed != 0u ||
            g.progress.missionRelicTries[11] != 0u) {
            bad++;
        }
    }
    CHECK(bad == 0);
}

/* Pity-последовательность: за 4 попытки реликвия падает всегда; счётчик
 * растёт только на неудаче и сбрасывается после выпадения. */
static void test_pity_sequence(void)
{
    int seed;
    int first = 0;
    int second = 0;
    int third = 0;
    int fourth = 0;
    int bad = 0;

    for (seed = 1; seed <= 400; seed++) {
        wah_game g;
        int attempt;
        int got = -1;

        game_init(&g, 1000u + (uint64_t)seed, 0u);
        for (attempt = 1; attempt <= 4; attempt++) {
            wah_mission m;
            wah_mission_reward rw;
            int expect_chance = 25 * attempt + wah_relic_chance_sum(
                                  &g.progress, WCH_RP_RELIC_FIND_MISSION_PCT);

            if (expect_chance > 100) {
                expect_chance = 100;
            }
            CHECK(g.progress.missionRelicTries[12] == (uint8_t)(attempt - 1));
            CHECK(wah_mission_relic_chance(&g.progress, 13u) == expect_chance);
            CHECK(wah_mission_init(&m, &TEST_MAP, 13,
                                   (uint32_t)(seed * 2654435761u + attempt)) == 1);
            m.mission_done = 1u;
            CHECK(wah_mission_grant_reward(&m, &g, &rw) == 1);
            if (rw.relic >= 0) {
                if (rw.relic != (int)wah_mission_relic_index(13u)) {
                    bad++;
                }
                if (attempt == 4 && m.reward_relic_guaranteed != 1u) {
                    bad++;
                }
                if (attempt < 4 && m.reward_relic_guaranteed != 0u) {
                    bad++; /* до 4-й попытки гарантии нет */
                }
                if (g.progress.missionRelicTries[12] != 0u) {
                    bad++; /* сброс после выпадения */
                }
                got = attempt;
                break;
            }
            if (m.reward_relic_roll == 0u) {
                bad++;
            }
            if (attempt == 4) {
                bad++; /* на 100 % обязано упасть */
            }
        }
        if (got == 1) {
            first++;
        } else if (got == 2) {
            second++;
        } else if (got == 3) {
            third++;
        } else if (got == 4) {
            fourth++;
        } else {
            bad++;
        }
    }
    CHECK(bad == 0);
    CHECK(first + second + third + fourth == 400);
    /* 25 % на первой попытке: 400 испытаний — допуск 15..35 %. */
    CHECK(first >= 60 && first <= 140);
    /* Вторая попытка: ~50 % от остатка → 100..200. */
    CHECK(second >= 60 && second <= 220);
}

static void test_tier4_only_missions(void)
{
    /* TZ_V10 §1D: тир 4 из радара и патрулей убран (только миссии 11..20;
     * исключение — Перо с радара-Патриарха). 1500 вылазок и 1500 патрулей
     * на 31 уровне: реликвии 1..3 тира падают, тира 4 — ни одной. */
    int k;
    int t4 = 0;
    int low = 0;
    wah_game g;

    game_init(&g, 9001u, 0u);
    g.marine.level = 31u;
    wah_marine_clamp(&g.marine, &g.progress);
    for (k = 0; k < 1500; k++) {
        wah_radar_start(&g, 5u, 1000u + (uint32_t)k * 10000u);
        wah_radar_finish(&g, 0u, 0u);
        g.marine.activeActionType = WAH_ACTION_NONE;
        g.marine.hp = wah_max_hp(&g.progress, &g.marine);
        g.marine.rage = 0u;
        g.marine.thirst = 0u;
    }
    t4 = (int)wah_relic_count_tier(&g.progress, 4u);
    low = (int)wah_relic_count_tier(&g.progress, 1u) +
          (int)wah_relic_count_tier(&g.progress, 2u) +
          (int)wah_relic_count_tier(&g.progress, 3u);
    CHECK(t4 == 0);
    CHECK(low > 0);

    /* Патрули: h=3, 121..180 уровень не нужен — тот же 31. */
    game_init(&g, 9002u, 0u);
    g.marine.level = 31u;
    wah_marine_clamp(&g.marine, &g.progress);
    for (k = 0; k < 1500; k++) {
        g.marine.actionParam = 3u;
        g.marine.armor = wah_max_armor(&g.progress, &g.marine);
        g.marine.hp = wah_max_hp(&g.progress, &g.marine);
        g.marine.rage = 0u;
        g.marine.thirst = 0u;
        if (g.marine.hp < 20u) {
            break; /* умер — не даём патрулю убить бойца */
        }
        wah_patrol_complete_ex(&g, 0u);
        if (g.marine.rank == WAH_RANK_DEATH_COMPANY) {
            break;
        }
    }
    CHECK(wah_relic_count_tier(&g.progress, 4u) == 0u);
}

static void test_save_roundtrip(void)
{
    wah_game g;
    wah_game g2;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t n;
    int i;

    game_init(&g, 55u, 0u);
    for (i = 0; i < 20; i++) {
        g.progress.missionRelicTries[i] = (uint8_t)(i % 3);
    }
    g.progress.missionRelicTries[10] = 3u;
    n = save_serialize(&g, buf, sizeof(buf));
    CHECK(n > 0u);
    CHECK(save_deserialize(&g2, buf, n) == 0);
    for (i = 0; i < 20; i++) {
        if (i == 10) {
            CHECK(g2.progress.missionRelicTries[i] == 3u);
        } else {
            CHECK(g2.progress.missionRelicTries[i] == (uint8_t)(i % 3));
        }
    }
    CHECK(g2.progress.missionRelicTries[10] == 3u);
}

int main(void)
{
    test_table();
    test_no_relic_missions_1_10();
    test_chance_pity();
    test_chance_bonus();
    test_guaranteed_and_reset();
    test_already_owned_never_drops();
    test_pity_sequence();
    test_tier4_only_missions();
    test_save_roundtrip();
    printf("PASS: checks=%d fails=%d\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
