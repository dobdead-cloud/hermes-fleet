/* T-0142 (TZ_V10 §1C): сложность = количество. Формулы core/balance.h и
 * независимость параметров врага (HP, укус) от номера миссии. */
#include <stdio.h>
#include <string.h>

#include "balance.h"
#include "mapbattle.h"
#include "mapmission.h"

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

    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks,
           fails);
    return (fails == 0) ? 0 : 1;
}
