/* T-0135: нижняя строка навигации верхнего уровня — текста «A/C — РАЗДЕЛЫ»
 * больше нет, вместо него счётчик «[A] N/6 [C]» (кнопки A/C вплотную к
 * счётчику разделов); строка активна (жёлтая в рамке) только на верхнем
 * уровне, внутри подэкранов скрыта. */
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

    /* 2. Счётчик разделов: «[A] N/6 [C]» — [A] слева, [C] справа вплотную. */
    wah_nav_top_counter(0, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 1/6 [C]") == 0);
    wah_nav_top_counter(1, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 2/6 [C]") == 0);
    wah_nav_top_counter(2, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 3/6 [C]") == 0);
    wah_nav_top_counter(5, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 6/6 [C]") == 0);
    /* вне 1..6 — прижимается к краям, «?» не появляется */
    wah_nav_top_counter(-5, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 1/6 [C]") == 0);
    wah_nav_top_counter(99, buf, sizeof(buf));
    CHECK(strcmp(buf, "[A] 6/6 [C]") == 0);
    /* для каждого раздела строка ровно 11 символов «[A] N/6 [C]» */
    for (i = 0; i < WAH_NAV_PAGE_COUNT; i++) {
        wah_nav_top_counter(i, buf, sizeof(buf));
        CHECK(strlen(buf) == 11);
        CHECK(buf[0] == '[' && buf[1] == 'A' && buf[2] == ']' && buf[3] == ' ');
        CHECK(buf[4] == (char)('1' + i));
        CHECK(buf[5] == '/' && buf[6] == '6' && buf[7] == ' ');
        CHECK(buf[8] == '[' && buf[9] == 'C' && buf[10] == ']');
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

    printf("PASS test_t0135 nav counter ([A] N/6 [C], no hint text, top-only)\n");
    return 0;
}
