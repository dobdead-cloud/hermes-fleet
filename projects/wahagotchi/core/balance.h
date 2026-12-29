#ifndef WAH_BALANCE_H
#define WAH_BALANCE_H

/* T-0142 (TZ_V10 §1C): сложность = КОЛИЧЕСТВО.
 * Слово владельца 28.12: «генокрады не становятся сильнее — их становится больше».
 * HP и укус — константы навсегда, от номера миссии и ранга не зависят.
 * От m зависит только количество (B, волна, стартовая плотность, засада). */

/* Константы врага — не менять от m/ранга (защита принципа, тест T-0142). */
#define WAH_BAL_MOB_HP 30
#define WAH_BAL_BITE_MIN 8
#define WAH_BAL_BITE_MAX 12

/* B(m) = 6 + 2m — всего генокрадов за миссию (8 на м1 → 46 на м20). */
int wah_bal_total(int mission_no);
/* Волна: 4 + m/4 (4 → 9). */
int wah_bal_wave(int mission_no);
/* Стартовая плотность сверх спавнов карты: +m/3 из случайных точек. */
int wah_bal_start_extra(int mission_no);
/* Засада (T-0139): 1 (1–5), 2 (6–10), 3 (11–15), 4 (16–20). */
int wah_bal_ambush(int mission_no);
/* Ловушки: 4 + (W+H)/20 — как было, без ранга. */
int wah_bal_traps(int w, int h);
/* Строка брифа: «УГРОЗА: волна N · засад M». Возвращает длину. */
int wah_bal_threat_line(int mission_no, char *out, int out_sz);

#endif
