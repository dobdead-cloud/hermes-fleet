/* T-0118: сводка баффов от носимых реликвий (wah_relic_summary_build).
 * Агрегат по ключам WCH_RP_*, флаги без числа, пусто — 0 строк.
 * T-0121: таблица пересобрана под RELICS_V2 (шансы, таймеры, флаги). */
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
    CHECK(wah_relic_unlock(&p, 0u) == 1);  /* Жетон 10-й роты: XP +3% */
    CHECK(wah_relic_unlock(&p, 1u) == 1);  /* Ауспекс: Ауспекс-импульс −30% (T-0127) */
    CHECK(wah_relic_unlock(&p, 2u) == 1);  /* Гильза болтера: окно крита +5% (T-0127) */
    CHECK(wah_relic_unlock(&p, 5u) == 1);  /* Осколок керамита: AR +10 (T-0127) */
    CHECK(wah_relic_unlock(&p, 14u) == 1); /* Фрагмент штандарта: XP +5% */
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 5u);
    CHECK(s.line_count == 4u);
    CHECK(has_line(&s, "ПОЛУЧАЕМЫЙ XP +8%"));
    CHECK(has_line(&s, "ПЕРЕЗАРЯДКА АУСПЕКС -30%"));
    CHECK(has_line(&s, "ОКНО КРИТА +5%"));
    CHECK(has_line(&s, "МАКС AR +10"));
    /* Сумма совпадает с ядром */
    CHECK(wah_relic_param_sum(&p, WCH_RP_XP_BONUS_PCT) == 8);
    CHECK(wah_relic_param_sum(&p, WCH_RP_ARMOR_MAX_BONUS) == 10);

    /* --- 3. Клинок Чемпиона: окно парирования +15%, строка с процентом --- */
    CHECK(wah_relic_unlock(&p, 20u) == 1);
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 6u);
    CHECK(s.line_count == 5u);
    CHECK(has_line(&s, "ОКНО ПАРИРОВАНИЯ +15%"));

    /* --- 4. Отрицательные значения печатаются со знаком --- */
    CHECK(wah_relic_unlock(&p, 3u) == 1); /* Инфопланшет: ремонт −5% времени */
    wah_relic_summary_build(&p, &s);
    CHECK(has_line(&s, "ВРЕМЯ РЕМОНТА -15%"));

    /* --- 5. Все 40 реликвий: 37 агрегированных строк (ключ DAMAGE не занят) --- */
    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        (void)wah_relic_unlock(&p, (uint8_t)i);
    }
    wah_relic_summary_build(&p, &s);
    CHECK(s.relic_count == 40u);
    CHECK(s.line_count == 38u);
    CHECK(has_line(&s, "МАКС HP +35"));   /* 15 + 20 */
    CHECK(has_line(&s, "МАКС HP +20%"));  /* Фрагмент доспеха Данте */
    CHECK(has_line(&s, "МАКС AR +45"));   /* 10 + 15 + 20 */
    CHECK(!has_line(&s, "УРОН +22%"));    /* T-0121: баффов урона нет */
    CHECK(has_line(&s, "ПОЛУЧАЕМЫЙ XP +28%")); /* 3 + 5 + 20 */
    CHECK(has_line(&s, "ОКНО КРИТА +25%"));    /* 5 + 8 + 12 */
    CHECK(has_line(&s, "ПЕРЕЗАРЯДКА АУСПЕКС -65%")); /* −30 − 35 */
    CHECK(has_line(&s, "БЛОК УДАРА ГЕНОКРАДА +15%"));
    CHECK(has_line(&s, "ЭВАКУАЦИЯ ПРИ 0 HP +15%"));
    CHECK(has_line(&s, "ВРЕМЯ ЛЕЧЕНИЯ -15%"));
    CHECK(has_line(&s, "ВРЕМЯ МОЛИТВЫ -10%"));
    CHECK(has_line(&s, "МГНОВЕННО: РИТУАЛ +15%"));
    CHECK(has_line(&s, "МОЛИТВА: ДОП. ЯРОСТЬ −2"));
    CHECK(has_line(&s, "РЕЛИКВИЯ В ПАТРУЛЕ +9%"));   /* 1 + 3 + 5 */
    CHECK(has_line(&s, "РЕЛИКВИЯ В МИССИЯХ +23%"));  /* T-0150: 8 + 15 */
    CHECK(has_line(&s, "УРОН В ПАТРУЛЕ -10%"));
    CHECK(has_line(&s, "СПАСЕНИЕ В ДРЕДНОУТА 100%"));
    CHECK(has_line(&s, "КЛЮЧ ГВАРДИИ (ПЕРО)"));
    CHECK(has_line(&s, "ИДЕАЛЬНЫЙ ПРИЦЕЛ (ТУСКЛАЯ 100%)"));
    CHECK(has_line(&s, "ПАССИВНАЯ ЖАЖДА -35%")); /* −10 − 25 */
    CHECK(!has_line(&s, "ПАССИВНАЯ ЯРОСТЬ")); /* T-0127: #31 → Ярость в бою */
    CHECK(has_line(&s, "ЯРОСТЬ В БОЮ (ВСЯ) -25%"));
    CHECK(has_line(&s, "МАГАЗИН +5"));
    CHECK(has_line(&s, "НАГРЕВ ОРУЖИЯ -65%"));  /* −15 − 50 */
    /* Все строки непустые и без переполнения буфера */
    for (i = 0; i < (int)s.line_count; i++) {
        CHECK(s.lines[i][0] != '\0');
        CHECK(strlen(s.lines[i]) < WAH_RELIC_SUMMARY_LINE);
    }

    printf("test_t0118: ok (40 relics -> %u lines)\n", (unsigned)s.line_count);
    return 0;
}
