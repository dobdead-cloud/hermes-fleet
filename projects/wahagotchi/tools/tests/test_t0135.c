/* T-0135 + T-0138: нижняя строка навигации верхнего уровня — текста
 * «A/C — РАЗДЕЛЫ» нет; счётчик «N/6» в плашке, по краям стрелки ◄ ► и
 * подписи кнопок [A] / [C] (рисует эмулятор). Строка активна (жёлтая в
 * рамке) только на верхнем уровне, внутри подэкранов скрыта. */
#include <stdio.h>
#include <string.h>

#include "nav.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    char buf[32];
    int i;

    /* 1. Текста «A/C — РАЗДЕЛЫ» нет: подсказка верхнего уровня пуста. */
    CHECK(strcmp(WAH_NAV_HINT_TOP, "") == 0);
    CHECK(strstr(WAH_NAV_HINT_TOP, "РАЗДЕЛЫ") == NULL);
    CHECK(strstr(WAH_NAV_HINT_SUB, "РАЗДЕЛЫ") == NULL);
    CHECK(strcmp(wah_nav_hint(0, NULL), "") == 0);
    CHECK(strcmp(wah_nav_hint(0, "СВОЯ"), "") == 0);
    CHECK(strcmp(wah_nav_hint(1, NULL), WAH_NAV_HINT_SUB) == 0);
    CHECK(strcmp(wah_nav_hint(1, "СВОЯ"), "СВОЯ") == 0);

    /* 2. Счётчик разделов: только «N/6» (T-0138: [A]/[C] и стрелки ◄ ► —
     * отдельные элементы отрисовки, не часть строки счётчика). */
    wah_nav_top_counter(0, buf, sizeof(buf));
    CHECK(strcmp(buf, "1/6") == 0);
    wah_nav_top_counter(1, buf, sizeof(buf));
    CHECK(strcmp(buf, "2/6") == 0);
    wah_nav_top_counter(2, buf, sizeof(buf));
    CHECK(strcmp(buf, "3/6") == 0);
    wah_nav_top_counter(5, buf, sizeof(buf));
    CHECK(strcmp(buf, "6/6") == 0);
    /* вне 1..6 — прижимается к краям, «?» не появляется */
    wah_nav_top_counter(-5, buf, sizeof(buf));
    CHECK(strcmp(buf, "1/6") == 0);
    wah_nav_top_counter(99, buf, sizeof(buf));
    CHECK(strcmp(buf, "6/6") == 0);
    /* для каждого раздела строка ровно 3 символа «N/6» */
    for (i = 0; i < WAH_NAV_PAGE_COUNT; i++) {
        wah_nav_top_counter(i, buf, sizeof(buf));
        CHECK(strlen(buf) == 3);
        CHECK(buf[0] == (char)('1' + i));
        CHECK(buf[1] == '/' && buf[2] == '6');
    }
    /* NULL/нулевой буфер — без падения */
    wah_nav_top_counter(0, NULL, 0);
    buf[0] = 'X';
    wah_nav_top_counter(0, buf, 0);
    CHECK(buf[0] == 'X');

    /* 3. Строка активна (жёлтая в рамке) только на верхнем уровне. */
    CHECK(wah_nav_top_active(0) == 1);
    CHECK(wah_nav_top_active(1) == 0);
    CHECK(wah_nav_top_active(2) == 0);

    printf("PASS test_t0135 nav counter (N/6; A/C+arrows drawn by emu; top-only)\n");
    return 0;
}
