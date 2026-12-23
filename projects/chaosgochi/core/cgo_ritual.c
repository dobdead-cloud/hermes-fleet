#include <string.h>

#include "cgo_games.h"

static void ritual_begin_chain(cgo_ritual *r)
{
    r->chainLen = r->lens[r->chain];
    r->phase = 0u;
    r->pos = 0u;
    r->showElapsed = 0u;
    r->inputElapsed = 0u;
}

static void ritual_finish(cgo_ritual *r, uint8_t won)
{
    r->done = 1u;
    r->won = won;
    r->perfect = (won && r->errors == 0u) ? 1u : 0u;
}

static void ritual_chain_done(cgo_ritual *r)
{
    if (r->errors > r->allowedErrors) {
        ritual_finish(r, 0u);
        return;
    }
    r->chain++;
    if (r->chain >= r->chainCount) {
        ritual_finish(r, 1u);
        return;
    }
    ritual_begin_chain(r);
}

static void ritual_error(cgo_ritual *r)
{
    r->errors++;
    if (r->errors > r->allowedErrors) {
        ritual_finish(r, 0u);
        return;
    }
    r->pos++;
    r->inputElapsed = 0u;
    if (r->pos >= r->chainLen) {
        ritual_chain_done(r);
    }
}

void cgo_ritual_start(cgo_ritual *r, cgo_game *g)
{
    uint32_t c;
    uint32_t i;

    memset(r, 0, sizeof(*r));
    r->chainCount = 3u;
    r->lens[0] = (uint8_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_CHAIN_LENGTHS_0);
    r->lens[1] = (uint8_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_CHAIN_LENGTHS_1);
    r->lens[2] = (uint8_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_CHAIN_LENGTHS_2);
    r->showMs = (uint32_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_SHOW_MS);
    r->responseMs = (uint32_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_RESPONSE_MS);
    r->allowedErrors = (uint8_t)cgo_rule(CGI_GAME_RITUAL, CGI_RULE_ALLOWED_ERRORS);
    r->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_RITUAL].seconds * 1000u;
    for (c = 0u; c < r->chainCount; c++) {
        if (r->lens[c] > sizeof(r->signs[0])) {
            r->lens[c] = (uint8_t)sizeof(r->signs[0]);
        }
        for (i = 0u; i < r->lens[c]; i++) {
            r->signs[c][i] = (uint8_t)cgo_rng_bounded(&g->rng, 3u);
        }
    }
    r->chain = 0u;
    ritual_begin_chain(r);
}

void cgo_ritual_step(cgo_ritual *r, cgo_game *g, uint32_t dt_ms)
{
    uint32_t dt = dt_ms;

    (void)g;
    if (r->done) {
        return;
    }
    for (;;) {
        if (r->done) {
            break;
        }
        if (r->elapsedMs >= r->limitMs) {
            ritual_finish(r, 0u);
            break;
        }
        if (r->phase == 0u) {
            uint32_t total = (uint32_t)r->chainLen * r->showMs;
            uint32_t rem = (total > r->showElapsed) ? (total - r->showElapsed) : 0u;
            uint32_t take;

            if (rem == 0u) {
                r->phase = 1u;
                r->pos = 0u;
                r->inputElapsed = 0u;
                continue;
            }
            if (dt == 0u) {
                break;
            }
            take = rem;
            if (take > dt) {
                take = dt;
            }
            if (take > r->limitMs - r->elapsedMs) {
                take = r->limitMs - r->elapsedMs;
            }
            if (take == 0u) {
                break;
            }
            r->showElapsed += take;
            r->elapsedMs += take;
            dt -= take;
        } else {
            uint32_t rem = (r->responseMs > r->inputElapsed) ? (r->responseMs - r->inputElapsed) : 0u;
            uint32_t take;

            if (rem == 0u) {
                ritual_error(r);
                continue;
            }
            if (dt == 0u) {
                break;
            }
            take = rem;
            if (take > dt) {
                take = dt;
            }
            if (take > r->limitMs - r->elapsedMs) {
                take = r->limitMs - r->elapsedMs;
            }
            if (take == 0u) {
                r->elapsedMs = r->limitMs;
                continue;
            }
            r->inputElapsed += take;
            r->elapsedMs += take;
            dt -= take;
        }
    }
}

uint32_t cgo_ritual_input(cgo_ritual *r, cgo_game *g, uint8_t button, uint8_t down)
{
    (void)g;
    if (!down || r->done) {
        return 0u;
    }
    if (r->elapsedMs >= r->limitMs) {
        ritual_finish(r, 0u);
        return 0u;
    }
    if (r->phase != 1u) {
        return 0u;
    }
    if (button == r->signs[r->chain][r->pos]) {
        r->pos++;
        r->inputElapsed = 0u;
        if (r->pos >= r->chainLen) {
            ritual_chain_done(r);
        }
        return CGO_EV_HIT;
    }
    r->errors++;
    if (r->errors > r->allowedErrors) {
        ritual_finish(r, 0u);
        return CGO_EV_MISS;
    }
    r->pos++;
    r->inputElapsed = 0u;
    if (r->pos >= r->chainLen) {
        ritual_chain_done(r);
    }
    return CGO_EV_MISS;
}
