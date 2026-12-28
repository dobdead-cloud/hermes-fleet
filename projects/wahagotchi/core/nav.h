#ifndef WAH_NAV_H
#define WAH_NAV_H

#include <stddef.h>

/* T-0130: модель навигации — верхние разделы (6) и подэкраны.
 *
 * Верхний уровень (МОСТИК/ВЫСАДКА/РИТУАЛ/РЕЛИКВАРИЙ/ХРОНИКА/КОГИТАТОР):
 * заголовок «РАЗДЕЛ N/6 · ИМЯ», внизу счётчик разделов «N/6» в плашке, по
 * краям стрелки ◄ ► и подписи кнопок [A] / [C] (T-0135 + T-0138: стрелки
 * вернули, A/C рядом с ними; текста «A/C — РАЗДЕЛЫ» нет).
 * Подэкран (список миссий, бриф, выбор ритуала, Досье и т.п.): хлебные крошки
 * «ВЫСАДКА › МИССИИ», подсказка «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД»,
 * индикатор разделов скрыт. Досье — подэкран Мостика (не раздел меню). */

#define WAH_NAV_PAGE_COUNT 6

/* T-0135: на верхнем уровне текстовой подсказки нет — вместо неё счётчик
 * «[A] N/6 [C]» (wah_nav_top_counter) жёлтым в рамке. */
#define WAH_NAV_HINT_TOP ""
#define WAH_NAV_HINT_SUB "A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД"
#define WAH_NAV_CRUMB_SEP " › "

typedef enum {
    WAH_NAV_BRIDGE = 0,
    WAH_NAV_SORTIE,
    WAH_NAV_RITUAL,
    WAH_NAV_RELIQUARY,
    WAH_NAV_CHRONICLE,
    WAH_NAV_COGITATOR
} wah_nav_page;

/* Подэкраны разделов (хвост хлебных крошек). */
typedef enum {
    WAH_NAV_SUB_NONE = 0,
    WAH_NAV_SUB_SORTIE_LIST,     /* ВЫСАДКА › ВЫБОР    — список пунктов ВЫСАДКИ */
    WAH_NAV_SUB_SORTIE_MISSIONS, /* ВЫСАДКА › МИССИИ   — список миссий кампании */
    WAH_NAV_SUB_SORTIE_RAID,     /* ВЫСАДКА › ЗАЧИСТКА — миссия радара */
    WAH_NAV_SUB_SORTIE_PATROL,   /* ВЫСАДКА › ПАТРУЛИ  — патрули 1-3 ч */
    WAH_NAV_SUB_BRIEF,           /* ВЫСАДКА › БРИФИНГ  — брифинг миссии */
    WAH_NAV_SUB_LOADOUT,         /* ВЫСАДКА › СБОР     — сбор перед миссией */
    WAH_NAV_SUB_RITUAL_SELECT,   /* РИТУАЛ › ВЫБОР     — выбор лечения/ритуала */
    WAH_NAV_SUB_DOSSIER,         /* МОСТИК › ДОСЬЕ     — досье с Мостика [B] */
    WAH_NAV_SUB_RELIQUARY,       /* РЕЛИКВАРИЙ › ТИР   — реликварий */
    WAH_NAV_SUB_CHRONICLE,       /* ХРОНИКА › ЛОГ      — хроника */
    WAH_NAV_SUB_COGITATOR        /* КОГИТАТОР › НАСТРОЙКИ */
} wah_nav_sub;

int wah_nav_page_count(void);
/* Имя раздела верхнего уровня ("МОСТИК", ...). */
const char *wah_nav_page_title(int page);
/* Заголовок верхнего уровня: «РАЗДЕЛ N/6 · ИМЯ». */
void wah_nav_top_label(int page, char *out, size_t cap);
/* Раздел верхнего уровня подэкрана. */
int wah_nav_sub_section(int sub);
/* Хвост крошек подэкрана ("МИССИИ", "ДОСЬЕ", ...). */
const char *wah_nav_sub_tail(int sub);
/* Досье — не раздел меню, а подэкран Мостика. */
int wah_nav_sub_is_dossier(int sub);
/* Хлебные крошки: «ВЫСАДКА › МИССИИ». */
void wah_nav_crumbs(int sub, char *out, size_t cap);
/* Подсказка внизу: верхний уровень — пустая строка (T-0135: вместо текста
 * счётчик «N/6» с ◄ ► и [A]/[C]); подэкран — своя или стандартная
 * «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД». */
const char *wah_nav_hint(int depth, const char *custom);
/* T-0135/T-0138: нижняя строка верхнего уровня — счётчик «N/6» (стрелки ◄ ► и
 * подписи [A]/[C] по краям рисует эмулятор). */
void wah_nav_top_counter(int page, char *out, size_t cap);
/* T-0135: на верхнем уровне A/C листают разделы — строка активна (жёлтая
 * в рамке); внутри подэкранов — не активна (скрыта, как индикатор N/6). */
int wah_nav_top_active(int depth);

#endif /* WAH_NAV_H */
