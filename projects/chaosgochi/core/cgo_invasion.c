#include <string.h>

#include "cgo_games.h"

/* Отражение вторжения V18.1 (механика V17.1):
 *  - подготовка prep_ms; затем targets слотов по interval_ms;
 *  - в слоте первые land_ms — высадка капсулы (нажатия игнорируются),
 *    остальное — окно выстрела; один выстрел на цель;
 *  - верный сектор — попадание, неверный или пропуск окна — прорыв;
 *  - breachesMax прорывов (3) — поражение; после required_hits бой не
 *    заканчивается, играются все цели; идеал — все цели сбиты, 0 прорывов. */

static void inv_finish(cgo_invasion *v)
{
    v->done = 1u;
    v->phase = 4u;
    v->won = (v->hits >= v->required && v->breaches < v->breachesMax) ? 1u : 0u;
    v->perfect = (v->won && v->hits == v->targets && v->breaches == 0u) ? 1u : 0u;
}

static uint32_t inv_slot_start(const cgo_invasion *v, uint8_t turn)
{
    return v->prepMs + (uint32_t)turn * v->periodMs;
}

void cgo_invasion_start(cgo_invasion *v, cgo_game *g)
{
    uint32_t i;

    memset(v, 0, sizeof(*v));
    v->lanes = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_LANES);
    v->targets = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_TARGETS);
    v->required = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_REQUIRED_HITS);
    v->breachesMax = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_BREACHES);
    v->prepMs = (uint32_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_PREP_MS);
    v->periodMs = (uint32_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_INTERVAL_MS);
    v->landMs = (uint32_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_LAND_MS);
    v->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_INVASION].seconds * 1000u;
    if (v->lanes == 0u || v->lanes > 3u) {
        v->lanes = 3u;
    }
    if (v->targets > CGO_INV_TARGETS_MAX) {
        v->targets = (uint8_t)CGO_INV_TARGETS_MAX;
    }
    if (v->periodMs == 0u) {
        v->periodMs = 1u;
    }
    if (v->landMs > v->periodMs) {
        v->landMs = v->periodMs;
    }
    if (v->limitMs == 0u) {
        v->limitMs = v->prepMs + (uint32_t)v->targets * v->periodMs;
    }
    for (i = 0u; i < v->targets; i++) {
        v->lane[i] = (uint8_t)cgo_rng_bounded(&g->rng, v->lanes);
        v->outcome[i] = 0u;
    }
    v->shotLane = 0xFFu;
    v->turn = 0u;
    v->phase = 0u;
}

void cgo_invasion_step(cgo_invasion *v, cgo_game *g, uint32_t dt_ms)
{
    uint64_t target;
    uint32_t t;

    (void)g;
    if (v->done) {
        return;
    }
    target = (uint64_t)v->elapsedMs + dt_ms;
    if (target > v->limitMs) {
        target = v->limitMs;
    }
    if ((uint64_t)v->elapsedMs < v->prepMs) {
        if (target < (uint64_t)v->prepMs) {
            v->elapsedMs = (uint32_t)target;
            return;
        }
        v->elapsedMs = v->prepMs;
        v->phase = 1u;
    }
    t = v->elapsedMs;
    while (v->turn < v->targets) {
        uint32_t slot_start = inv_slot_start(v, v->turn);
        uint32_t slot_end = slot_start + v->periodMs;

        if (t < slot_start) {
            t = slot_start;
        }
        if (v->outcome[v->turn] == 0u) {
            if (target < (uint64_t)slot_end) {
                v->elapsedMs = (uint32_t)target;
                if (v->phase == 4u) {
                    v->phase = 1u;
                }
                return;
            }
            /* окно закрылось без выстрела — прорыв */
            v->outcome[v->turn] = 2u;
            v->breaches++;
            v->resolved++;
            v->feedbackMs = slot_end;
            v->phase = 3u;
            if (v->breaches >= v->breachesMax) {
                v->elapsedMs = slot_end;
                v->done = 1u;
                v->phase = 4u;
                v->won = 0u;
                v->perfect = 0u;
                return;
            }
            t = slot_end;
        } else {
            if (target < (uint64_t)slot_end) {
                v->elapsedMs = (uint32_t)target;
                return;
            }
            t = slot_end;
        }
        v->turn++;
        if (v->turn >= v->targets) {
            v->elapsedMs = (uint32_t)(slot_end > v->limitMs ? v->limitMs : slot_end);
            inv_finish(v);
            return;
        }
        v->elapsedMs = t;
        v->phase = 1u;
        if ((uint64_t)t >= target) {
            return;
        }
    }
    v->elapsedMs = (uint32_t)(target > v->limitMs ? v->limitMs : target);
    inv_finish(v);
}

uint32_t cgo_invasion_input(cgo_invasion *v, cgo_game *g, uint8_t button, uint8_t down)
{
    uint32_t slot_start;
    uint32_t slot_end;
    uint8_t lane;

    (void)g;
    if (!down || v->done || v->turn >= v->targets) {
        return 0u;
    }
    slot_start = inv_slot_start(v, v->turn);
    slot_end = slot_start + v->periodMs;
    if (v->elapsedMs < v->prepMs) {
        return 0u;
    }
    if (v->outcome[v->turn] != 0u) {
        return 0u;   /* цель уже обработана — повторное нажатие игнорируется */
    }
    if (v->elapsedMs < slot_start + v->landMs) {
        return 0u;   /* высадка капсулы: выстрел не засчитывается */
    }
    if (v->elapsedMs >= slot_end) {
        return 0u;   /* окно закрыто */
    }
    lane = (button == (uint8_t)CGO_BTN_A) ? 0u :
           (button == (uint8_t)CGO_BTN_B) ? 1u : 2u;
    v->shotLane = lane;
    v->feedbackMs = v->elapsedMs;
    if (lane == v->lane[v->turn]) {
        v->outcome[v->turn] = 1u;
        v->hits++;
        v->resolved++;
        v->phase = 2u;
        return CGO_EV_HIT;
    }
    v->outcome[v->turn] = 2u;
    v->breaches++;
    v->resolved++;
    v->phase = 3u;
    if (v->breaches >= v->breachesMax) {
        v->done = 1u;
        v->phase = 4u;
        v->won = 0u;
        v->perfect = 0u;
    }
    return CGO_EV_MISS;
}
