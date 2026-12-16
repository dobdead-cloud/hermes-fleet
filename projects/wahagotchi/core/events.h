#ifndef WAH_EVENTS_H
#define WAH_EVENTS_H

#include <stdint.h>

#define WAH_DAY_ORDERS_COUNT 10
#define WAH_DAY_ORDER_NONE 0xFF
#define WAH_URGENT_KIND_COUNT 8

typedef struct {
    float xp_multiplier;
    float requisition_multiplier;
    float loot_chance_delta;
    int8_t thirst_per_hour;
    int8_t rage_per_hour;
    float injury_risk_multiplier;
    float blip_rate_multiplier;
} wah_order_modifiers;

struct wah_game;

const char *events_order_name(uint8_t id);
const char *events_order_desc(uint8_t id);
void events_default_modifiers(wah_order_modifiers *out);
void events_order_modifiers(uint8_t id, wah_order_modifiers *out);
void events_offer_day_orders(struct wah_game *g);
int events_choose_day_order(struct wah_game *g, uint8_t choice);
void events_get_current_modifiers(const struct wah_game *g, wah_order_modifiers *out);
void events_tick(struct wah_game *g);
void events_urgent_start(struct wah_game *g, uint8_t kind, uint32_t window_min);
int events_urgent_ack(struct wah_game *g);
const char *events_urgent_name(uint8_t kind);

#endif /* WAH_EVENTS_H */
