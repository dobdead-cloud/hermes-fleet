/* T-0118: сводка баффов от носимых реликвий (wah_relic_summary_build).
 * Агрегат по ключам WCH_RP_*, флаги без числа, пусто — 0 строк. */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "model.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static int has_line(const wah_relic_summary *s, const char *text)
{
    int i;
    for (i = 0; i < (int)s->line_count; i++) {
        if (strcmp(s->lines[i], text) == 0) {
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    wah_progress p;
    wah_relic_summary s;
    int i;

    wah_progress_init(&p);

    /* --- 1. Пусто: 0 реликвий — 0 строк (экран рисует «РЕЛИКВИЙ НЕТ») --- */
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 0u);
    CHECK(s.line_count == 0u);

    /* NULL безопасен */
    wah_relic_summary_build(NULL, &s);
    CHECK(s.relic_count == 0u && s.line_count == 0u);
    wah_relic_summary_build(&p, NULL);

    /* --- 2. Агрегат: 5 реликвий --- */
    CHECK(wah_relic_unlock(&p, 0u) == 1);  /* Жетон 10-й роты: XP +2% */
    CHECK(wah_relic_unlock(&p, 1u) == 1);  /* Ауспекс: крит +3% */
    CHECK(wah_relic_unlock(&p, 2u) == 1);  /* Гильза: урон +2% */
    CHECK(wah_relic_unlock(&p, 5u) == 1);  /* Осколок керамита: AR +5 */
    CHECK(wah_relic_unlock(&p, 14u) == 1); /* Фрагмент штандарта: XP +5% */
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 5u);
    CHECK(s.line_count == 4u);
    CHECK(has_line(&s, "ПОЛУЧАЕМЫЙ XP +7%"));
    CHECK(has_line(&s, "ОКНО КРИТА +3%"));
    CHECK(has_line(&s, "УРОН +2%"));
    CHECK(has_line(&s, "МАКС AR +5"));
    /* Сумма совпадает с ядром */
    CHECK(wah_relic_param_sum(&p, WCH_RP_XP_BONUS_PCT) == 7);
    CHECK(wah_relic_param_sum(&p, WCH_RP_ARMOR_MAX_BONUS) == 5);

    /* --- 3. Флаг-реликвия: Клинок Чемпиона — 2 строки, флаг без числа --- */
    CHECK(wah_relic_unlock(&p, 20u) == 1);
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 6u);
    CHECK(s.line_count == 6u);
    CHECK(has_line(&s, "ПАРИРОВАНИЕ: AR +5%"));
    CHECK(has_line(&s, "ПАРИРОВАНИЕ БЕЗ ЖАЖДЫ"));

    /* --- 4. Отрицательные значения печатаются со знаком --- */
    CHECK(wah_relic_unlock(&p, 3u) == 1); /* Инфопланшет: ремонт −5% */
    wah_relic_summary_build(&p, &s);
    CHECK(has_line(&s, "СТОИМОСТЬ РЕМОНТА -5%"));

    /* --- 5. Все 40 реликвий: 38 агрегированных строк (все ключи) --- */
    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        (void)wah_relic_unlock(&p, (uint8_t)i);
    }
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 40u);
    CHECK(s.line_count == 38u);
    CHECK(has_line(&s, "МАКС HP +25"));   /* 10 + 15 */
    CHECK(has_line(&s, "МАКС HP +20%"));  /* Фрагмент доспеха Данте */
    CHECK(has_line(&s, "МАКС AR +30"));   /* 5 + 10 + 15 */
    CHECK(has_line(&s, "УРОН +22%"));     /* 2 + 20 */
    CHECK(has_line(&s, "ПОЛУЧАЕМЫЙ XP +27%")); /* 2 + 5 + 20 */
    CHECK(has_line(&s, "ОКНО КРИТА +28%"));    /* 3 + 25 */
    CHECK(has_line(&s, "СПАСЕНИЕ В ДРЕДНОУТА 100%"));
    CHECK(has_line(&s, "КЛЮЧ ГВАРДИИ (ПЕРО)"));
    CHECK(has_line(&s, "ПАССИВНАЯ ЖАЖДА -28%")); /* −3 − 25 */
    /* Чаша больше не повышает Ярость — флаг; проверка на 100 (T-0117) не затронута */
    CHECK(has_line(&s, "ЧАША БЕЗ ЯРОСТИ"));
    /* Все строки непустые и без переполнения буфера */
    for (i = 0; i < (int)s.line_count; i++) {
        CHECK(s.lines[i][0] != '\0');
        CHECK(strlen(s.lines[i]) < WAH_RELIC_SUMMARY_LINE);
    }

    printf("test_t0118: ok (40 relics -> %u lines)\n", (unsigned)s.line_count);
    return 0;
}
