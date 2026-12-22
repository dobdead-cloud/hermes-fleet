#ifndef WAH_EVENTS_H
#define WAH_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "game.h"

/* T-0079d: дозор-события поисковых миссий — 3–4 архетипа, 2–3 варианта
 * действия. Выбор тратит/даёт HP/AR/TH/RG/рекв/реликвию; успех не сильнее
 * текущих значений, провал не смертельный. */

#define WAH_CARD_EVENT_COUNT 4

typedef struct {
    const char *label;     /* текст кнопки выбора */
    const char *result;    /* строка итога после выбора */
    int8_t dh;             /* HP (не опускается ниже 1: провал не смертелен) */
    int8_t da;             /* броня */
    int8_t dth;            /* Жажда */
    int8_t drg;            /* Ярость */
    int8_t dreq;           /* реквизиция */
    uint8_t relic_pct;     /* шанс реликвии, % (0 — нет) */
} wah_card_choice;

typedef struct {
    const char *title;
    const char *text;
    uint8_t nchoices;
    wah_card_choice ch[3];
} wah_card_event;

const wah_card_event *wah_card_event_get(uint8_t idx);
int wah_card_event_count(void);
int wah_card_event_pick(const wah_game *g);
/* T-0079d: дозор-событие по часам поисковой миссии (1 Эвакуация, 2 Шёпот
 * улья, 3 Реликвариум); 0 — любой архетип (RNG). */
int wah_card_event_pick_for(const wah_game *g, uint8_t hours);
int wah_card_apply(wah_game *g, uint8_t ev, uint8_t choice, char *out, size_t out_cap);

#endif /* WAH_EVENTS_H */
