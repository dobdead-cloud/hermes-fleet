#include "events.h"

#include "curse.h"
#include "game.h"
#include "progression.h"

typedef struct {
    const char *name;
    const char *desc;
    wah_order_modifiers mods;
} wah_order_def;

static const wah_order_def WAH_ORDERS[WAH_DAY_ORDERS_COUNT] = {
    { "Строгий смотр", "Дисциплина важнее скорости.", { 1.15f, 0.90f, 0.00f, 0, 0, 1.00f, 1.00f } },
    { "Учения в коридорах", "Больше опыта, больше усталости.", { 1.20f, 1.00f, 0.00f, 1, 0, 1.15f, 1.00f } },
    { "Пост и бдение", "Служба приносит реквизицию.", { 1.00f, 1.20f, 0.00f, 0, 0, 1.00f, 1.10f } },
    { "Красная чаша на рассвете", "Ритуал гасит Ярость, но будит Жажду.", { 1.00f, 1.00f, 0.00f, 1, -2, 1.00f, 1.00f } },
    { "Зачистка складов", "Больше находок и реквизиции.", { 1.00f, 1.25f, 0.10f, 0, 0, 1.00f, 1.15f } },
    { "Тихий час", "Отдых и молитва.", { 0.90f, 1.00f, 0.00f, 0, -1, 1.00f, 1.00f } },
    { "Кузнечный день", "Уход за бронёй и оружием.", { 0.95f, 1.00f, 0.05f, 0, 0, 0.85f, 1.00f } },
    { "Проповедь капеллана", "Слова о Сангвинии.", { 1.00f, 1.00f, 0.00f, 0, -2, 1.00f, 1.00f } },
    { "Разведка боем", "Риск и добыча выше.", { 1.25f, 1.00f, 0.15f, 0, 0, 1.25f, 1.20f } },
    { "День памяти", "Служба павшим.", { 1.00f, 0.95f, 0.00f, 0, -2, 1.00f, 1.00f } }
};

static const char *const WAH_URGENT_NAMES[WAH_URGENT_KIND_COUNT] = {
    "Зачистить завал",
    "Подать сигнал",
    "Осмотреть шлюз",
    "Прикрыть дозор",
    "Перенести реликвию",
    "Проверить фильтры",
    "Отбить пост",
    "Заварить пробоину"
};

const char *events_order_name(uint8_t id)
{
    if (id >= WAH_DAY_ORDERS_COUNT) {
        return "—";
    }
    return WAH_ORDERS[id].name;
}

const char *events_order_desc(uint8_t id)
{
    if (id >= WAH_DAY_ORDERS_COUNT) {
        return "";
    }
    return WAH_ORDERS[id].desc;
}

void events_default_modifiers(wah_order_modifiers *out)
{
    if (out == NULL) {
        return;
    }
    out->xp_multiplier = 1.0f;
    out->requisition_multiplier = 1.0f;
    out->loot_chance_delta = 0.0f;
    out->thirst_per_hour = 0;
    out->rage_per_hour = 0;
    out->injury_risk_multiplier = 1.0f;
    out->blip_rate_multiplier = 1.0f;
}

void events_order_modifiers(uint8_t id, wah_order_modifiers *out)
{
    if (out == NULL) {
        return;
    }
    if (id >= WAH_DAY_ORDERS_COUNT) {
        events_default_modifiers(out);
        return;
    }
    *out = WAH_ORDERS[id].mods;
}

void events_offer_day_orders(wah_game *g)
{
    uint8_t chosen[3];
    uint8_t cnt = 0;

    if (g == NULL) {
        return;
    }
    while (cnt < 3) {
        uint8_t id = (uint8_t)wah_rng_bounded(&g->rng, WAH_DAY_ORDERS_COUNT);
        uint8_t ok = 1;
        uint8_t j;
        for (j = 0; j < cnt; j++) {
            if (chosen[j] == id) {
                ok = 0;
                break;
            }
        }
        if (ok) {
            chosen[cnt++] = id;
        }
    }
    g->order_offer[0] = chosen[0];
    g->order_offer[1] = chosen[1];
    g->order_offer[2] = chosen[2];
    g->order_pending = 1;
}

int events_choose_day_order(wah_game *g, uint8_t choice)
{
    uint8_t id;

    if (g == NULL || choice > 2) {
        return -1;
    }
    id = g->order_offer[choice];
    if (id >= WAH_DAY_ORDERS_COUNT) {
        return -2;
    }
    g->day_order_id = id;
    g->order_day = g->day;
    g->order_pending = 0;
    game_chronicle_add(g, WAH_CHRON_ORDER, (int16_t)id, (int16_t)g->day);
    return 0;
}

void events_get_current_modifiers(const wah_game *g, wah_order_modifiers *out)
{
    if (out == NULL) {
        return;
    }
    events_default_modifiers(out);
    if (g == NULL) {
        return;
    }
    if (g->day_order_id < WAH_DAY_ORDERS_COUNT && g->order_day == g->day) {
        events_order_modifiers(g->day_order_id, out);
    }
}

void events_urgent_start(wah_game *g, uint8_t kind, uint32_t window_min)
{
    if (g == NULL) {
        return;
    }
    if (kind >= WAH_URGENT_KIND_COUNT) {
        kind = (uint8_t)(kind % WAH_URGENT_KIND_COUNT);
    }
    if (window_min < 15u) {
        window_min = 15u;
    }
    if (window_min > 60u) {
        window_min = 60u;
    }
    g->urgent_active = 1;
    g->urgent_kind = kind;
    g->urgent_result = 0;
    g->urgent_deadline_tick = (uint32_t)g->tick + window_min;
}

int events_urgent_ack(wah_game *g)
{
    if (g == NULL || !g->urgent_active) {
        return 0;
    }
    g->urgent_active = 0;
    g->urgent_result = 2; /* выполнено */
    g->fighter.requisition += 15;
    game_chronicle_add(g, WAH_CHRON_URGENT, (int16_t)g->urgent_kind, 2);
    return 1;
}

const char *events_urgent_name(uint8_t kind)
{
    if (kind >= WAH_URGENT_KIND_COUNT) {
        return "—";
    }
    return WAH_URGENT_NAMES[kind];
}

void events_tick(wah_game *g)
{
    uint32_t day;

    if (g == NULL) {
        return;
    }
    day = (uint32_t)(g->tick / 1440u) + 1u;
    if (day != g->day) {
        g->day = day;
        g->day_order_id = WAH_DAY_ORDER_NONE;
        g->order_day = 0;
        g->order_pending = 1;
        events_offer_day_orders(g);
    }
    if (g->urgent_active && g->tick >= (uint64_t)g->urgent_deadline_tick) {
        g->urgent_active = 0;
        g->urgent_result = 1; /* провалено */
        if ((g->urgent_kind % 2u) == 0u) {
            g->fighter.requisition -= 25;
            if (g->fighter.requisition < 0) {
                g->fighter.requisition = 0;
            }
        } else {
            (void)progression_add_injury(g,
                                         (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                                         WAH_SEVERITY_LIGHT);
        }
        game_chronicle_add(g, WAH_CHRON_URGENT, (int16_t)g->urgent_kind, 1);
    }
}
