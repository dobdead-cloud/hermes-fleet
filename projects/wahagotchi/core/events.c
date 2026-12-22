/* T-0079d: дозор-события поисковых миссий (Эвакуация / Шёпот улья /
 * Реликварий). 4 архетипа, по 2–3 варианта; выбор меняет HP/AR/TH/RG/рекв и
 * может дать реликвию. Новые ассеты не нужны — карточка рисуется текстом. */

#include "events.h"

#include <string.h>

#include "content.h"
#include "curse.h"
#include "model.h"
#include "progression.h"
#include "rng.h"

static const wah_card_event EVENTS[WAH_CARD_EVENT_COUNT] = {
    {
        "СИГНАЛ ИЗ УЛЬЯ",
        "Ауспекс ловит повторяющийся сигнал из глубины улья.",
        2,
        {
            { "ИДТИ НА СИГНАЛ", "След найден, но твари почуяли тебя.", -2, -3, 1, 1, 3, 0 },
            { "ОБОЙТИ СТОРОНОЙ", "Ты теряешь время, зато без потерь.", 0, 0, 2, 0, 0, 0 }
        }
    },
    {
        "ЗАСАДА НА КОНВОЕ",
        "Разбитый конвой и свежие следы ксеносов рядом.",
        2,
        {
            { "ПРОВЕРИТЬ ОБЛОМКИ", "Реквизиция и находка; в ответ — когти.", -1, -2, 1, 1, 4, 0 },
            { "ПРОЙТИ МИМО", "Ни прибыли, ни ран.", 0, 0, 1, 0, 0, 0 }
        }
    },
    {
        "РЕЛИКВАРИЙ",
        "Запечатанная ниша с реликварием в глубине палуб.",
        3,
        {
            { "ВСКРЫТЬ НИШУ", "Печати сняты; часть реликвий уцелела.", 0, -2, 1, 1, 0, 25 },
            { "ВЗЯТЬ ТОЛЬКО ЯВНОЕ", "Скромно, зато верно.", 0, -1, 0, 0, 2, 0 },
            { "НЕ ТРОГАТЬ", "Ниша остаётся ждать другого.", 0, 0, 0, 0, 0, 0 }
        }
    },
    {
        "БРАТ В БЕДЕ",
        "Слабый сигнал SOS от застрявшего брата в соседнем отсеке.",
        2,
        {
            { "ВЫТАЩИТЬ ЕГО", "Брат жив, но вытаскивать его тяжело.", -2, -3, 1, 1, 2, 0 },
            { "ОТМЕТИТЬ МЕСТО", "Координаты переданы, ждём следующей зачистки.", 0, 0, 1, 0, 0, 0 }
        }
    }
};

int wah_card_event_count(void)
{
    return WAH_CARD_EVENT_COUNT;
}

const wah_card_event *wah_card_event_get(uint8_t idx)
{
    if (idx >= (uint8_t)WAH_CARD_EVENT_COUNT) {
        return NULL;
    }
    return &EVENTS[idx];
}

int wah_card_event_pick(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    return (int)wah_rng_bounded((wah_rng *)&g->rng, (uint32_t)WAH_CARD_EVENT_COUNT);
}

/* T-0079d: привязка дозор-события к поисковой миссии по её часам:
 * 1 ч «ЭВАКУАЦИЯ» — ЗАСАДА НА КОНВОЕ (1) или БРАТ В БЕДЕ (3), 50/50;
 * 2 ч «ШЁПОТ УЛЬЯ» — СИГНАЛ ИЗ УЛЬЯ (0);
 * 3 ч «РЕЛИКВАРИЙ» — РЕЛИКВАРИЙ (2);
 * 0/прочее — любой архетип по RNG. */
int wah_card_event_pick_for(const wah_game *g, uint8_t hours)
{
    if (g == NULL) {
        return 0;
    }
    if (hours == 1u) {
        return (wah_rng_bounded((wah_rng *)&g->rng, 2u) == 0u) ? 1 : 3;
    }
    if (hours == 2u) {
        return 0;
    }
    if (hours == 3u) {
        return 2;
    }
    return wah_card_event_pick(g);
}

int wah_card_apply(wah_game *g, uint8_t ev, uint8_t choice, char *out, size_t out_cap)
{
    const wah_card_event *e;
    const wah_card_choice *c;
    int v;
    int hpmax;
    int armax;

    if (g == NULL) {
        return -1;
    }
    e = wah_card_event_get(ev);
    if (e == NULL || choice >= e->nchoices) {
        return -1;
    }
    c = &e->ch[choice];
    hpmax = (int)wah_max_hp(&g->progress, &g->marine);
    armax = (int)wah_max_armor(&g->progress, &g->marine);

    v = (int)g->marine.hp + (int)c->dh;
    if (v < 1) {
        v = 1; /* провал не смертелен */
    }
    if (v > hpmax) {
        v = hpmax;
    }
    g->marine.hp = (uint16_t)v;

    v = (int)g->marine.armor + (int)c->da;
    if (v < 0) {
        v = 0;
    }
    if (v > armax) {
        v = armax;
    }
    g->marine.armor = (uint16_t)v;

    if (c->dth != 0) {
        wah_curse_add_thirst_src(g, (int)c->dth, WAH_CURSE_SRC_EVENT);
    }
    if (c->drg != 0) {
        wah_curse_add_rage_src(g, (int)c->drg, WAH_CURSE_SRC_EVENT);
    }
    if (c->dreq != 0) {
        v = (int)g->progress.requisitionPoints + (int)c->dreq;
        g->progress.requisitionPoints = (uint32_t)(v < 0 ? 0 : v);
    }
    if (c->relic_pct > 0u) {
        if ((uint32_t)wah_rng_bounded(&g->rng, 100u) < (uint32_t)c->relic_pct) {
            uint8_t ridx;
            for (ridx = 0u; ridx < (uint8_t)WCH_RELICS_COUNT; ridx++) {
                if (!wah_relic_has(&g->progress, ridx)) {
                    (void)wah_relic_unlock(&g->progress, ridx);
                    break;
                }
            }
        }
    }
    if (out != NULL && out_cap > 0u) {
        strncpy(out, c->result, out_cap - 1u);
        out[out_cap - 1u] = '\0';
    }
    return 0;
}
