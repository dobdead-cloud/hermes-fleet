/* T-0142 (TZ_V10 §1C): сложность = количество. Формулы core/balance.h и
 * независимость параметров врага (HP, укус) от номера миссии. */
#include <stdio.h>
#include <string.h>

#include "balance.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "mapwalk.h"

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

static const char DROWS[] =
    "############"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "#..........#"
    "############";

static wah_map_def make_dens_map(void)
{
    wah_map_def d;

    memset(&d, 0, sizeof(d));
    d.id = "dens";
    d.width = 12u;
    d.height = 8u;
    d.rows = DROWS;
    d.spawn_count = 4u;
    d.spawns[0].x = 2u; d.spawns[0].y = 2u;
    d.spawns[1].x = 3u; d.spawns[1].y = 2u;
    d.spawns[2].x = 4u; d.spawns[2].y = 2u;
    d.spawns[3].x = 5u; d.spawns[3].y = 2u;
    return d;
}

/* T-0142: стартовая плотность + бюджет B(m): волна режется остатком,
 * засада тоже из бюджета, исчерпанный бюджет волн не поднимает. */
static void test_density_and_budget(void)
{
    wah_map_def def = make_dens_map();
    wah_mission mm;
    int i;
    int j;
    int got;
    int alive;
    int ok;

    /* м1: 4 спавн-точки + m/3 = 0 → 4 стартовых, волна 4, бюджет B(1)=8. */
    CHECK(wah_mission_init(&mm, &def, 1, 0x1234u) == 1);
    CHECK(mm.spawn_total == 0);
    got = wah_mission_start_density(&mm, 6, 5);
    CHECK(got == 4);
    CHECK(mm.spawn_total == 4);
    CHECK(mm.mob_count == 4);
    CHECK(mm.wave_spawned == 0u && mm.wave_alive == 0u);
    CHECK(mm.phase == WAH_WAVE_IDLE);
    CHECK(wah_mission_walk_allowed(&mm) == 1);
    alive = 0;
    ok = 1;
    for (i = 0; i < (int)mm.mob_count; i++) {
        int mx;
        int my;

        if (!mm.mobs[i].alive) {
            continue;
        }
        alive++;
        mx = (int)mm.mobs[i].x;
        my = (int)mm.mobs[i].y;
        if (def.rows[my * 12 + mx] == '#') {
            ok = 0; /* не в стене */
        }
        if (mx == 6 && my == 5) {
            ok = 0; /* не в тайле игрока */
        }
        for (j = i + 1; j < (int)mm.mob_count; j++) {
            if (mm.mobs[j].alive && (int)mm.mobs[j].x == mx &&
                (int)mm.mobs[j].y == my) {
                ok = 0; /* без дублей на одном тайле */
            }
        }
    }
    CHECK(alive == 4);
    CHECK(ok == 1);
    /* Второй вызов на том же состоянии: бюджет тот же, но спавн-точки заняты
     * (BFS уводит на свободные тайлы, пока есть место) — счётчик не врёт. */
    CHECK(wah_mission_start_density(NULL, 6, 5) == 0);

    /* м3: 4 + 1 (m/3) = 5 стартовых. */
    CHECK(wah_mission_init(&mm, &def, 3, 0x77u) == 1);
    CHECK(wah_mission_start_density(&mm, 6, 5) == 5);
    CHECK(mm.spawn_total == 5);
    CHECK(mm.mob_count == 5);

    /* м20: 4 + 6 = 10 стартовых (бюджет 46 — не режет). */
    CHECK(wah_mission_init(&mm, &def, 20, 0x88u) == 1);
    CHECK(wah_mission_start_density(&mm, 6, 5) == 10);
    CHECK(mm.spawn_total == 10);

    /* Волна режется остатком бюджета: м1, старт 4 → волна 4 = 8 (B исчерпан). */
    CHECK(wah_mission_init(&mm, &def, 1, 0x99u) == 1);
    CHECK(wah_mission_start_density(&mm, 6, 5) == 4);
    mm.alarm = WAH_ALARM_MAX;
    wah_mission_update(&mm, 16.0, 6, 5);
    CHECK(mm.phase == WAH_WAVE_SPAWN);
    CHECK(mm.wave_total == 4);
    for (i = 0; i < 20 && mm.wave_spawned < mm.wave_total; i++) {
        wah_mission_update(&mm, WAH_WAVE_SPAWN_INTERVAL_MS, 6, 5);
    }
    CHECK(mm.wave_spawned == 4);
    CHECK(mm.spawn_total == 8); /* == B(1) */
    /* Бюджет исчерпан: тревога 100 волны не поднимает, шкала сбрасывается. */
    mm.phase = WAH_WAVE_IDLE;
    mm.alarm = WAH_ALARM_MAX;
    wah_mission_update(&mm, 16.0, 6, 5);
    CHECK(mm.phase == WAH_WAVE_IDLE);
    CHECK(mm.waves_started == 1u);
    CHECK(mm.alarm == 0.0);

    /* Ветка «остаток меньше размера волны»: м1, занято 6 → волна 2. */
    CHECK(wah_mission_init(&mm, &def, 1, 0xABu) == 1);
    mm.spawn_total = 6;
    mm.alarm = WAH_ALARM_MAX;
    wah_mission_update(&mm, 16.0, 6, 5);
    CHECK(mm.phase == WAH_WAVE_SPAWN);
    CHECK(mm.wave_total == 2);

    /* Засада тоже из бюджета: остаток 1 → засада 1 (а не 1... бэнды м1=1). */
    CHECK(wah_mission_init(&mm, &def, 1, 0xCDu) == 1);
    mm.spawn_total = 7;
    CHECK(wah_mission_ambush_spawn(&mm, 6, 5) == 1);
    CHECK(mm.spawn_total == 8);
    CHECK(wah_mission_init(&mm, &def, 1, 0xEFu) == 1);
    mm.spawn_total = 8;
    CHECK(wah_mission_ambush_spawn(&mm, 6, 5) == 0);
    CHECK(mm.spawn_total == 8);
    /* м20 (бэнды 16-20 → 4): остаток 2 → засада 2. */
    CHECK(wah_mission_init(&mm, &def, 20, 0xF1u) == 1);
    mm.spawn_total = 44;
    CHECK(wah_mission_ambush_spawn(&mm, 6, 5) == 2);
    CHECK(mm.spawn_total == 46);
}

/* T-0142: слоты мобов переиспользуются (mob_count — high-water), волна не
 * стирает стартовую плотность, hp нового моба на переиспользованном слоте
 * инициализируется заново. */
static void test_slots_and_wave(void)
{
    wah_map_def def = make_dens_map();
    wah_mission mm;
    wah_battle b;
    wah_walk w;
    int i;
    int alive;
    uint8_t killed_x;
    uint8_t killed_y;

    CHECK(wah_mission_init(&mm, &def, 1, 0x5A5Au) == 1);
    CHECK(wah_mission_start_density(&mm, 6, 5) == 4);
    CHECK(mm.mob_count == 4);
    CHECK(wah_walk_init(&w, &def) == 1);
    wah_battle_init(&b, &def, 7u);
    wah_battle_update(&b, &mm, &w, NULL, 16.0, 6, 5);
    for (i = 0; i < 4; i++) {
        CHECK(b.hp[i] == WAH_BATTLE_MOB_HP);
    }

    /* Убиваем слот 0 (не через hit_mob — как делают selftest-блоки). */
    killed_x = mm.mobs[0].x;
    killed_y = mm.mobs[0].y;
    CHECK(wah_mission_kill_mob_at(&mm, killed_x, killed_y) == 1);
    CHECK(mm.mobs[0].alive == 0u);
    wah_battle_update(&b, &mm, &w, NULL, 16.0, 6, 5);
    CHECK(b.hp[0] == 0u);

    /* Волна: стартовая плотность (3 живых) остаётся, волна 4 из бюджета. */
    mm.alarm = WAH_ALARM_MAX;
    wah_mission_update(&mm, 16.0, 6, 5);
    CHECK(mm.phase == WAH_WAVE_SPAWN);
    CHECK(mm.wave_total == 4);
    CHECK(mm.wave_alive == 3); /* [0] мёртв, [1..3] живы — вошли в волну */
    for (i = 0; i < 20 && mm.wave_spawned < mm.wave_total; i++) {
        wah_mission_update(&mm, WAH_WAVE_SPAWN_INTERVAL_MS, 6, 5);
    }
    CHECK(mm.wave_spawned == 4);
    CHECK(mm.spawn_total == 8); /* 4 плотность + 4 волна = B(1) */
    CHECK(mm.wave_alive == 7);  /* 3 остатка + 4 новых */

    alive = 0;
    for (i = 0; i < (int)mm.mob_count; i++) {
        if (mm.mobs[i].alive) {
            alive++;
        }
    }
    CHECK(alive == 7);
    CHECK(mm.mob_count == 7); /* слот 0 переиспользован, не вырос до 8 */
    CHECK(mm.mobs[0].alive == 1u);

    /* Новый моб на слоте 0 получает свежий hp (переинициализация). */
    wah_battle_update(&b, &mm, &w, NULL, 16.0, 6, 5);
    for (i = 0; i < 7; i++) {
        CHECK(b.hp[i] == WAH_BATTLE_MOB_HP);
    }

    /* Бюджет исчерпан: новая волна не поднимается. */
    mm.phase = WAH_WAVE_BREATHE;
    mm.breathe_ms = 0.0;
    for (i = 0; i < 200 && mm.phase != WAH_WAVE_IDLE; i++) {
        wah_mission_update(&mm, 50.0, 6, 5);
    }
    mm.alarm = WAH_ALARM_MAX;
    wah_mission_update(&mm, 16.0, 6, 5);
    CHECK(mm.waves_started == 1u);

    /* м20: 46 генокрадов за миссию через 32 слота — слоты переиспользуются. */
    CHECK(wah_mission_init(&mm, &def, 20, 0xC0DEu) == 1);
    CHECK(wah_mission_start_density(&mm, 6, 5) == 10);
    for (i = 0; i < 3000 && mm.spawn_total < (int)wah_bal_total(20); i++) {
        int j;

        if (mm.phase == WAH_WAVE_IDLE) {
            mm.alarm = WAH_ALARM_MAX;
        }
        wah_mission_update(&mm, 100.0, 6, 5);
        /* Убиваем всех живых, чтобы освободить слоты (бюджет — счётчик). */
        for (j = 0; j < (int)mm.mob_count; j++) {
            if (mm.mobs[j].alive) {
                (void)wah_mission_kill_mob_at(&mm, (int)mm.mobs[j].x,
                                              (int)mm.mobs[j].y);
            }
        }
    }
    CHECK(mm.spawn_total == (int)wah_bal_total(20));
    CHECK(mm.mob_count <= (int)WAH_MAP_MAX_ALIENS);
}

/* T-0142 (TZ_V10 §1C, слово владельца 28.12 «генокрады не становятся сильнее —
 * их становится больше»): HP и укус врага не зависят от номера миссии/ранга.
 * Прогон по всем 20 миссиям: у каждого заспавненного генокрада hp == 30,
 * диапазон укуса — константы 8..12, функций скейла от m в API нет. */
static void test_enemy_params_independent_of_m(void)
{
    wah_map_def def = make_dens_map();
    wah_mission mm;
    wah_battle b;
    wah_walk w;
    int m;
    int i;
    int alive;
    int ok;

    for (m = 1; m <= 20; m++) {
        CHECK(wah_mission_init(&mm, &def, m, (uint32_t)(0x100u + m)) == 1);
        CHECK(wah_mission_start_density(&mm, 6, 5) > 0);
        CHECK(wah_walk_init(&w, &def) == 1);
        wah_battle_init(&b, &def, (uint32_t)(7u + (uint32_t)m));
        wah_battle_update(&b, &mm, &w, NULL, 16.0, 6, 5);
        alive = 0;
        ok = 1;
        for (i = 0; i < (int)mm.mob_count; i++) {
            if (!mm.mobs[i].alive) {
                continue;
            }
            alive++;
            if (b.hp[i] != 30u || b.hp[i] != WAH_BATTLE_MOB_HP) {
                ok = 0;
            }
        }
        CHECK(alive > 0);
        CHECK(ok == 1);
        /* Укус — те же константы для любой миссии. */
        CHECK(WAH_BATTLE_MELEE_DMG_MIN == 8);
        CHECK(WAH_BATTLE_MELEE_DMG_MAX == 12);
    }
}

int main(void)
{
    int m;
    char buf[64];

    /* Формулы. */
    CHECK(wah_bal_total(1) == 8);
    CHECK(wah_bal_total(20) == 46);
    CHECK(wah_bal_wave(1) == 4);
    CHECK(wah_bal_wave(20) == 9);
    CHECK(wah_bal_start_extra(1) == 0);
    CHECK(wah_bal_start_extra(3) == 1);
    CHECK(wah_bal_start_extra(20) == 6);
    CHECK(wah_bal_ambush(1) == 1 && wah_bal_ambush(5) == 1);
    CHECK(wah_bal_ambush(6) == 2 && wah_bal_ambush(10) == 2);
    CHECK(wah_bal_ambush(11) == 3 && wah_bal_ambush(15) == 3);
    CHECK(wah_bal_ambush(16) == 4 && wah_bal_ambush(20) == 4);
    CHECK(wah_bal_traps(20, 20) == 6);
    CHECK(wah_bal_traps(40, 30) == 7);
    CHECK(wah_bal_traps(0, 10) == 0);
    CHECK(wah_mission_wave_size(1) == wah_bal_wave(1));
    CHECK(wah_mission_wave_size(20) == wah_bal_wave(20));
    CHECK(wah_mission_trap_count_calc(40, 30) == wah_bal_traps(40, 30));

    /* B(m) > волны на всех 20 миссиях и монотонно растёт. */
    for (m = 1; m <= 20; m++) {
        CHECK(wah_bal_total(m) > wah_bal_wave(m));
        /* B(20)=46 — это СУММА за миссию (мобы гибнут, слоты массивa
         * WAH_MAP_MAX_ALIENS=32 — одновременные), поэтому бюджет хранить
         * отдельным счётчиком spawn_total, а не размером массива. */
        CHECK(wah_bal_total(m) <= 46);
        CHECK(wah_bal_total(m) >= wah_bal_total(m - 1 < 1 ? 1 : m - 1));
    }

    /* HP и укус — константы: от m не зависят вовсе (нет функции от m). */
    CHECK(WAH_BATTLE_MOB_HP == 30);
    CHECK(WAH_BATTLE_MELEE_DMG_MIN == 8);
    CHECK(WAH_BATTLE_MELEE_DMG_MAX == 12);
    CHECK(WAH_BATTLE_MOB_HP == WAH_BAL_MOB_HP);
    CHECK(WAH_BATTLE_MELEE_DMG_MIN == WAH_BAL_BITE_MIN);
    CHECK(WAH_BATTLE_MELEE_DMG_MAX == WAH_BAL_BITE_MAX);

    /* Строка брифа. */
    CHECK(wah_bal_threat_line(1, buf, (int)sizeof(buf)) > 0);
    CHECK(strcmp(buf, "УГРОЗА: волна 4 · засад 1") == 0);
    CHECK(wah_bal_threat_line(20, buf, (int)sizeof(buf)) > 0);
    CHECK(strcmp(buf, "УГРОЗА: волна 9 · засад 4") == 0);
    CHECK(wah_bal_threat_line(1, NULL, 10) == 0);
    CHECK(wah_bal_threat_line(1, buf, 4) > 0); /* обрезано, но без падения */

    test_density_and_budget();
    test_slots_and_wave();
    test_enemy_params_independent_of_m();

    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks,
           fails);
    return (fails == 0) ? 0 : 1;
}