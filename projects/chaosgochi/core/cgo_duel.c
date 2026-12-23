#include <string.h>

#include "cgo_games.h"

static void duel_new_round(cgo_duel *d, cgo_game *g)
{
    d->roundMs = 0u;
    d->phase = 0u;
    d->lastMiss = CGO_DUEL_MISS_NONE;
    d->counterDeadline = 0u;
    d->dir = (uint8_t)cgo_rng_bounded(&g->rng, 2u);
}

void cgo_duel_start(cgo_duel *d, cgo_game *g)
{
    memset(d, 0, sizeof(*d));
    d->attacks = (uint8_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_ATTACKS);
    d->required = (uint8_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_REQUIRED_PARRIES);
    if (d->attacks == 0u) {
        d->attacks = 1u;
    }
    duel_new_round(d, g);
}

static uint32_t duel_miss(cgo_duel *d, cgo_game *g, uint8_t code)
{
    d->lastMiss = code;
    d->phase = 3u;
    if (cgo_rage_save_try(g, &d->rageUsed)) {
        d->hits++;
        return CGO_EV_HIT | CGO_EV_RAGE_SAVE;
    }
    return CGO_EV_MISS;
}

static void duel_end_round(cgo_duel *d, cgo_game *g)
{
    if ((uint8_t)(d->round + 1u) >= d->attacks) {
        d->done = 1u;
        d->won = (d->hits >= d->required) ? 1u : 0u;
        d->perfect = (d->hits >= d->attacks && !d->rageUsed) ? 1u : 0u;
    } else {
        d->round++;
        duel_new_round(d, g);
    }
}

void cgo_duel_step(cgo_duel *d, cgo_game *g, uint32_t dt_ms)
{
    uint32_t round_ms = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_ROUND_MS);
    uint32_t parry_from = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_PARRY_FROM_MS);
    uint32_t parry_until = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_PARRY_UNTIL_MS);
    uint32_t dt = dt_ms;

    if (d->done) {
        return;
    }
    for (;;) {
        uint32_t next;

        if (d->roundMs >= round_ms) {
            duel_end_round(d, g);
            if (d->done) {
                break;
            }
            continue;
        }
        if (d->phase == 0u && d->roundMs >= parry_from) {
            d->phase = 1u;
            continue;
        }
        if (d->phase == 1u && d->roundMs >= parry_until) {
            (void)duel_miss(d, g, CGO_DUEL_MISS_LATE);
            continue;
        }
        if (d->phase == 2u && d->roundMs >= d->counterDeadline) {
            (void)duel_miss(d, g, CGO_DUEL_MISS_NO_ANSWER);
            continue;
        }
        if (d->done || dt == 0u) {
            break;
        }
        if (d->phase == 0u) {
            next = parry_from;
        } else if (d->phase == 1u) {
            next = parry_until;
        } else if (d->phase == 2u) {
            next = (d->counterDeadline < round_ms) ? d->counterDeadline : round_ms;
        } else {
            next = round_ms;
        }
        if (next > round_ms) {
            next = round_ms;
        }
        if (next <= d->roundMs) {
            break;
        }
        {
            uint32_t take = next - d->roundMs;
            if (take > dt) {
                take = dt;
            }
            d->roundMs += take;
            dt -= take;
        }
    }
}

uint32_t cgo_duel_input(cgo_duel *d, cgo_game *g, uint8_t button, uint8_t down)
{
    uint32_t guard_ms = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_GUARD_MS);
    uint32_t parry_from = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_PARRY_FROM_MS);
    uint32_t parry_until = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_PARRY_UNTIL_MS);
    uint32_t counter_ms = (uint32_t)cgo_rule(CGI_GAME_DUEL, CGI_RULE_COUNTER_MS);

    (void)g;
    if (!down || d->done) {
        return 0u;
    }
    if (d->phase == 0u && d->roundMs >= parry_from) {
        d->phase = 1u;
    }
    if (d->phase == 0u) {
        if (d->roundMs >= guard_ms) {
            return duel_miss(d, g, CGO_DUEL_MISS_EARLY);
        }
        return 0u;   /* раньше 300 мс — нажатие игнорируется */
    }
    if (d->phase == 1u) {
        if (d->roundMs >= parry_until) {
            return duel_miss(d, g, CGO_DUEL_MISS_LATE);
        }
        if (button == (d->dir ? (uint8_t)CGO_BTN_C : (uint8_t)CGO_BTN_A)) {
            d->phase = 2u;
            d->counterDeadline = d->roundMs + counter_ms;
            return 0u;
        }
        return duel_miss(d, g, CGO_DUEL_MISS_WRONG);
    }
    if (d->phase == 2u) {
        if (d->roundMs >= d->counterDeadline) {
            return duel_miss(d, g, CGO_DUEL_MISS_NO_ANSWER);
        }
        if (button == (uint8_t)CGO_BTN_B) {
            d->hits++;
            d->phase = 3u;
            return CGO_EV_HIT;
        }
        return duel_miss(d, g, CGO_DUEL_MISS_NEED_B);
    }
    return 0u;
}
