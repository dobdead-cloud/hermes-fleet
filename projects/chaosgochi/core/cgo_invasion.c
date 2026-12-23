#include <string.h>

#include "cgo_games.h"

static uint32_t inv_spawn_ms(const cgo_invasion *v, uint32_t k)
{
    return k * v->intervalMs;
}

static void inv_eval_end(cgo_invasion *v)
{
    v->done = 1u;
    v->won = (v->hits >= v->required) ? 1u : 0u;
    v->perfect = (v->hits >= v->targets && v->breaches == 0u) ? 1u : 0u;
}

void cgo_invasion_start(cgo_invasion *v, cgo_game *g)
{
    uint32_t i;

    memset(v, 0, sizeof(*v));
    v->lanes = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_LANES);
    v->targets = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_TARGETS);
    v->required = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_REQUIRED_HITS);
    v->breachesMax = (uint8_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_BREACHES);
    v->intervalMs = (uint32_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_INTERVAL_MS);
    v->travelMs = (uint32_t)cgo_rule(CGI_GAME_INVASION, CGI_RULE_TRAVEL_MS);
    v->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_INVASION].seconds * 1000u;
    if (v->lanes == 0u) {
        v->lanes = 1u;
    }
    if (v->targets > CGO_INV_TARGETS_MAX) {
        v->targets = (uint8_t)CGO_INV_TARGETS_MAX;
    }
    v->aim = (uint8_t)(v->lanes / 2u);
    for (i = 0u; i < v->targets; i++) {
        v->lane[i] = (uint8_t)cgo_rng_bounded(&g->rng, v->lanes);
        v->state[i] = 0u;
    }
}

void cgo_invasion_step(cgo_invasion *v, cgo_game *g, uint32_t dt_ms)
{
    uint64_t target;

    (void)g;
    if (v->done) {
        return;
    }
    target = (uint64_t)v->elapsedMs + (uint64_t)dt_ms;
    if (target > v->limitMs) {
        target = v->limitMs;
    }
    for (;;) {
        int best = -1;
        uint64_t best_exp = 0u;
        uint32_t k;

        for (k = 0u; k < v->targets; k++) {
            uint64_t exp;
            if (v->state[k] != 0u) {
                continue;
            }
            exp = (uint64_t)inv_spawn_ms(v, k) + v->travelMs;
            if (exp <= target && (best < 0 || exp < best_exp)) {
                best = (int)k;
                best_exp = exp;
            }
        }
        if (best < 0) {
            break;
        }
        v->elapsedMs = (uint32_t)best_exp;
        v->state[best] = 2u;
        v->resolvedCount++;
        v->breaches++;
        if (v->breaches >= v->breachesMax) {
            v->done = 1u;
            v->won = 0u;
            v->perfect = 0u;
            return;
        }
    }
    v->elapsedMs = (uint32_t)target;
    if (v->resolvedCount >= v->targets) {
        inv_eval_end(v);
        return;
    }
    if (v->elapsedMs >= v->limitMs) {
        inv_eval_end(v);
    }
}

uint32_t cgo_invasion_input(cgo_invasion *v, cgo_game *g, uint8_t button, uint8_t down)
{
    uint32_t k;

    (void)g;
    if (!down || v->done) {
        return 0u;
    }
    if (button == (uint8_t)CGO_BTN_A) {
        if (v->aim > 0u) {
            v->aim--;
        }
        return 0u;
    }
    if (button == (uint8_t)CGO_BTN_C) {
        if ((uint8_t)(v->aim + 1u) < v->lanes) {
            v->aim++;
        }
        return 0u;
    }
    if (button != (uint8_t)CGO_BTN_B) {
        return 0u;
    }
    for (k = 0u; k < v->targets; k++) {
        uint32_t sp;
        if (v->state[k] != 0u || v->lane[k] != v->aim) {
            continue;
        }
        sp = inv_spawn_ms(v, k);
        if (v->elapsedMs >= sp && v->elapsedMs < (uint64_t)sp + v->travelMs) {
            v->state[k] = 1u;
            v->resolvedCount++;
            v->hits++;
            if (v->resolvedCount >= v->targets) {
                inv_eval_end(v);
            }
            return CGO_EV_HIT;
        }
    }
    return 0u;
}
