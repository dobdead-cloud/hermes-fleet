#ifndef WAH_CURSE_H
#define WAH_CURSE_H

#include <stdint.h>

struct wah_game;

enum {
    WAH_RAGE_CALM = 0,
    WAH_RAGE_RESISTED = 1,
    WAH_RAGE_FELL = 2,
    WAH_RAGE_DEATH = 3,
    WAH_RAGE_SHOCK = 4 /* T-0076: пси-шок саркофага Дредноута */
};

/* T-0080: источники прироста Жажды/Ярости за вылазку — по ним строится
 * честная строка сводки (сколько какая шкала получила от чего). */
enum {
    WAH_CURSE_SRC_FRAG = 0,
    WAH_CURSE_SRC_BREACH,   /* цель дошла до центра: +2 TH / +2 RG (T-0117) */
    WAH_CURSE_SRC_MISS,     /* выстрел в пустоту: +0.5 TH / +1 RG (T-0117) */
    WAH_CURSE_SRC_PARRY,    /* парирование: +1 TH (T-0117) */
    WAH_CURSE_SRC_EVENT,    /* карточка дозора/события */
    WAH_CURSE_SRC_PATROL,   /* груз патруля */
    WAH_CURSE_SRC_RITUAL,   /* ритуал: сброс TH, Ярость за промах испытания */
    WAH_CURSE_SRC_EVAC,     /* эвакуация: +3 RG (T-0117) */
    WAH_CURSE_SRC_VICTORY,  /* сброс RG за победу — T-0117: не применяется */
    WAH_CURSE_SRC_TICK,     /* пассивный тик */
    WAH_CURSE_SRC_OTHER,    /* остальное */
    WAH_CURSE_SRC_COUNT
};

uint32_t wah_curse_floor_rage(const struct wah_game *g);
void wah_curse_add_thirst(struct wah_game *g, int delta);
void wah_curse_add_thirst_centi(struct wah_game *g, int centi);
void wah_curse_add_rage(struct wah_game *g, int delta);
/* T-0080: то же, но с записью фактического вклада в копилку источника. */
void wah_curse_add_thirst_centi_src(struct wah_game *g, int centi, uint8_t src);
void wah_curse_add_thirst_src(struct wah_game *g, int delta, uint8_t src);
void wah_curse_add_rage_src(struct wah_game *g, int delta, uint8_t src);
/* T-0119: единственное исключение из T-0117 — Молитва снимает Ярость
 * (дисциплина): 6 ч — −5, 12 ч — −12; не ниже 0, Рота Смерти — без эффекта.
 * Возвращает фактически снятое. */
int wah_curse_prayer_rage_relief(struct wah_game *g, int delta);
void wah_curse_src_reset(struct wah_game *g);
int wah_curse_th_src_centi(const struct wah_game *g, uint8_t src);
int wah_curse_rg_src(const struct wah_game *g, uint8_t src);
/* T-0112: Ярость 100 вне боя — флаг «на грани» (возвращает 1), не превращение. */
int wah_curse_on_edge(const struct wah_game *g);
/* T-0080: записать фактический вклад в копилку источника, не меняя шкалу.
 * Нужно пассивному тику: он считает сам (дроби, кап, перелив), а в копилку
 * идёт разница «было/стало». */
void wah_curse_note_th_centi(struct wah_game *g, int centi, uint8_t src);
void wah_curse_note_rage(struct wah_game *g, int delta, uint8_t src);
int wah_curse_th_rank_pct(const struct wah_game *g); /* T-0117 доп.: 100+5·ранг */
int wah_curse_roll(struct wah_game *g);
int wah_curse_on_rage(struct wah_game *g);
int wah_curse_check_rage_online(struct wah_game *g);
void wah_curse_enter_dc(struct wah_game *g);

#endif /* WAH_CURSE_H */
