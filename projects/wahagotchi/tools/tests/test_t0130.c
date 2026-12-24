/* T-0130: навигация — 6 разделов верхнего уровня (без ДОСЬЕ), заголовок
 * «РАЗДЕЛ N/6 · ИМЯ», подсказка «A/C — РАЗДЕЛЫ»; подэкраны с хлебными
 * крошками («ВЫСАДКА › МИССИИ») и подсказкой «A/C — ВЫБОР · B — ОК ·
 * ДОЛГОЕ B — НАЗАД»; Досье — подэкран Мостика, а не раздел меню. */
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

static int has_word(const char *hay, const char *word)
{
    return hay != NULL && strstr(hay, word) != NULL;
}

int main(void)
{
    static const char *const TITLES[6] = {
        "МОСТИК", "ВЫСАДКА", "РИТУАЛ", "РЕЛИКВАРИЙ", "ХРОНИКА", "КОГИТАТОР"
    };
    char buf[64];
    int i;

    /* 1. Шесть разделов верхнего уровня, ДОСЬЕ среди них нет. */
    CHECK(WAH_NAV_PAGE_COUNT == 6);
    CHECK(wah_nav_page_count() == 6);
    for (i = 0; i < 6; i++) {
        CHECK(strcmp(wah_nav_page_title(i), TITLES[i]) == 0);
        CHECK(strstr(wah_nav_page_title(i), "ДОСЬЕ") == NULL);
    }
    CHECK(strcmp(wah_nav_page_title(-1), "?") == 0);
    CHECK(strcmp(wah_nav_page_title(6), "?") == 0);
    CHECK(WAH_NAV_BRIDGE == 0 && WAH_NAV_SORTIE == 1 && WAH_NAV_RITUAL == 2 &&
          WAH_NAV_RELIQUARY == 3 && WAH_NAV_CHRONICLE == 4 &&
          WAH_NAV_COGITATOR == 5);

    /* 2. Заголовок верхнего уровня: «РАЗДЕЛ N/6 · ИМЯ». */
    wah_nav_top_label(0, buf, sizeof(buf));
    CHECK(strcmp(buf, "РАЗДЕЛ 1/6 · МОСТИК") == 0);
    wah_nav_top_label(1, buf, sizeof(buf));
    CHECK(strcmp(buf, "РАЗДЕЛ 2/6 · ВЫСАДКА") == 0);
    wah_nav_top_label(5, buf, sizeof(buf));
    CHECK(strcmp(buf, "РАЗДЕЛ 6/6 · КОГИТАТОР") == 0);

    /* 3. Подсказки: верх пуст (T-0135: текста «A/C — РАЗДЕЛЫ» нет — вместо
     * него счётчик «[A] N/6 [C]»), подэкран — стандартная. */
    CHECK(strcmp(wah_nav_hint(0, NULL), "") == 0);
    CHECK(strcmp(wah_nav_hint(0, "что угодно"), "") == 0);
    CHECK(strcmp(wah_nav_hint(1, NULL),
                 "A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД") == 0);
    CHECK(strcmp(wah_nav_hint(1, ""),
                 "A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД") == 0);
    CHECK(strcmp(wah_nav_hint(1, "СВОЯ"), "СВОЯ") == 0);

    /* 4. Хлебные крошки: «РАЗДЕЛ › ПОДЭКРАН». */
    wah_nav_crumbs(WAH_NAV_SUB_SORTIE_MISSIONS, buf, sizeof(buf));
    CHECK(strcmp(buf, "ВЫСАДКА › МИССИИ") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_SORTIE_LIST, buf, sizeof(buf));
    CHECK(strcmp(buf, "ВЫСАДКА › ВЫБОР") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_SORTIE_PATROL, buf, sizeof(buf));
    CHECK(strcmp(buf, "ВЫСАДКА › ПАТРУЛИ") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_BRIEF, buf, sizeof(buf));
    CHECK(strcmp(buf, "ВЫСАДКА › БРИФИНГ") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_RITUAL_SELECT, buf, sizeof(buf));
    CHECK(strcmp(buf, "РИТУАЛ › ВЫБОР") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_DOSSIER, buf, sizeof(buf));
    CHECK(strcmp(buf, "МОСТИК › ДОСЬЕ") == 0);
    wah_nav_crumbs(WAH_NAV_SUB_NONE, buf, sizeof(buf));
    CHECK(buf[0] == '\0');

    /* 5. Досье — подэкран Мостика (не раздел верхнего уровня). */
    CHECK(wah_nav_sub_is_dossier(WAH_NAV_SUB_DOSSIER) == 1);
    CHECK(wah_nav_sub_is_dossier(WAH_NAV_SUB_SORTIE_LIST) == 0);
    CHECK(wah_nav_sub_section(WAH_NAV_SUB_DOSSIER) == WAH_NAV_BRIDGE);
    CHECK(wah_nav_sub_section(WAH_NAV_SUB_SORTIE_RAID) == WAH_NAV_SORTIE);
    CHECK(wah_nav_sub_section(WAH_NAV_SUB_RITUAL_SELECT) == WAH_NAV_RITUAL);
    CHECK(wah_nav_sub_section(WAH_NAV_SUB_NONE) == WAH_NAV_SUB_NONE);
    CHECK(wah_nav_sub_section(99) == WAH_NAV_SUB_NONE);
    CHECK(strcmp(wah_nav_sub_tail(WAH_NAV_SUB_DOSSIER), "ДОСЬЕ") == 0);
    CHECK(strcmp(wah_nav_sub_tail(99), "") == 0);
    for (i = 1; i <= WAH_NAV_SUB_COGITATOR; i++) {
        int sec = wah_nav_sub_section(i);
        CHECK(sec >= 0 && sec < WAH_NAV_PAGE_COUNT);
        CHECK(strcmp(wah_nav_page_title(sec), "КОГИТАТОР") != 0 || i == WAH_NAV_SUB_COGITATOR);
        CHECK(has_word(wah_nav_sub_tail(i), "") == 1);
        CHECK(wah_nav_sub_tail(i)[0] != '\0');
    }

    printf("PASS test_t0130 nav (6 sections, crumbs, hints, dossier=sub of bridge)\n");
    return 0;
}
