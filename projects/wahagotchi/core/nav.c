/* T-0130: модель навигации — верхние разделы и подэкраны. Чистый C99, без
 * зависимостей: используется рендером эмулятора и юнит-тестом test_t0130. */
#include "nav.h"

#include <stdio.h>
#include <string.h>

static const char *const NAV_TITLES[WAH_NAV_PAGE_COUNT] = {
    "МОСТИК", "ВЫСАДКА", "РИТУАЛ", "РЕЛИКВАРИЙ", "ХРОНИКА", "КОГИТАТОР"
};

/* Подэкраны: раздел-родитель и хвост хлебных крошек. */
static const int NAV_SUB_SECTION[] = {
    WAH_NAV_BRIDGE,    /* NONE */
    WAH_NAV_SORTIE,    /* SORTIE_LIST */
    WAH_NAV_SORTIE,    /* SORTIE_MISSIONS */
    WAH_NAV_SORTIE,    /* SORTIE_RAID */
    WAH_NAV_SORTIE,    /* SORTIE_PATROL */
    WAH_NAV_SORTIE,    /* BRIEF */
    WAH_NAV_SORTIE,    /* LOADOUT */
    WAH_NAV_RITUAL,    /* RITUAL_SELECT */
    WAH_NAV_BRIDGE,    /* DOSSIER */
    WAH_NAV_RELIQUARY, /* RELIQUARY */
    WAH_NAV_CHRONICLE, /* CHRONICLE */
    WAH_NAV_COGITATOR  /* COGITATOR */
};

static const char *const NAV_SUB_TAIL[] = {
    "", "ВЫБОР", "МИССИИ", "ЗАЧИСТКА", "ПАТРУЛИ", "БРИФИНГ", "СБОР",
    "ВЫБОР", "ДОСЬЕ", "ТИР", "ЛОГ", "НАСТРОЙКИ"
};

int wah_nav_page_count(void)
{
    return WAH_NAV_PAGE_COUNT;
}

const char *wah_nav_page_title(int page)
{
    if (page < 0 || page >= WAH_NAV_PAGE_COUNT) {
        return "?";
    }
    return NAV_TITLES[page];
}

void wah_nav_top_label(int page, char *out, size_t cap)
{
    if (out == NULL || cap == 0u) {
        return;
    }
    snprintf(out, cap, "РАЗДЕЛ %d/%d · %s", page + 1, WAH_NAV_PAGE_COUNT,
             wah_nav_page_title(page));
}

int wah_nav_sub_section(int sub)
{
    if (sub <= WAH_NAV_SUB_NONE || sub > WAH_NAV_SUB_COGITATOR) {
        return WAH_NAV_SUB_NONE;
    }
    return NAV_SUB_SECTION[sub];
}

const char *wah_nav_sub_tail(int sub)
{
    if (sub <= WAH_NAV_SUB_NONE || sub > WAH_NAV_SUB_COGITATOR) {
        return "";
    }
    return NAV_SUB_TAIL[sub];
}

int wah_nav_sub_is_dossier(int sub)
{
    return sub == WAH_NAV_SUB_DOSSIER ? 1 : 0;
}

void wah_nav_crumbs(int sub, char *out, size_t cap)
{
    int section;
    const char *tail;

    if (out == NULL || cap == 0u) {
        return;
    }
    out[0] = '\0';
    if (sub <= WAH_NAV_SUB_NONE || sub > WAH_NAV_SUB_COGITATOR) {
        return;
    }
    section = wah_nav_sub_section(sub);
    tail = wah_nav_sub_tail(sub);
    snprintf(out, cap, "%s%s%s", wah_nav_page_title(section), WAH_NAV_CRUMB_SEP,
             tail);
}

const char *wah_nav_hint(int depth, const char *custom)
{
    if (depth <= 0) {
        return WAH_NAV_HINT_TOP; /* T-0135: пусто — вместо текста счётчик [A] N/6 [C] */
    }
    if (custom != NULL && custom[0] != '\0') {
        return custom;
    }
    return WAH_NAV_HINT_SUB;
}

void wah_nav_top_counter(int page, char *out, size_t cap)
{
    int n;

    if (out == NULL || cap == 0u) {
        return;
    }
    n = page + 1;
    if (n < 1) {
        n = 1;
    }
    if (n > WAH_NAV_PAGE_COUNT) {
        n = WAH_NAV_PAGE_COUNT;
    }
    /* T-0138: только сам счётчик «N/6»; [A] / [C] и стрелки ◄ ► рисует
     * эмулятор по краям (владелец 28.12: стрелки вернуть, A/C — рядом с ними). */
    snprintf(out, cap, "%d/%d", n, WAH_NAV_PAGE_COUNT);
}

int wah_nav_top_active(int depth)
{
    return depth <= 0 ? 1 : 0;
}
