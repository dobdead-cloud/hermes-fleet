#include <string.h>

#include "cgo_games.h"

static void forge_finish(cgo_forge *f)
{
    f->done = 1u;
    f->won = (f->hits >= f->required) ? 1u : 0u;
    f->perfect = (f->hits >= f->attempts && f->attemptsDone >= f->attempts) ? 1u : 0u;
}

static void forge_new_attempt(cgo_forge *f, cgo_game *g)
{
    int16_t span = (int16_t)(f->scaleMax - f->zoneWidth);

    f->pos = 0.0;
    f->dir = 1;
    f->running = 1u;
    if (span < 0) {
        span = 0;
    }
    f->zoneStart = (int16_t)cgo_rng_bounded(&g->rng, (uint32_t)span + 1u);
}

void cgo_forge_start(cgo_forge *f, cgo_game *g)
{
    memset(f, 0, sizeof(*f));
    f->attempts = (uint8_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_ATTEMPTS);
    f->required = (uint8_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_REQUIRED_HITS);
    f->scaleMax = (int16_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_SCALE_MAX);
    f->zoneWidth = (int16_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_ZONE_WIDTH);
    f->speed = (int16_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_SPEED);
    f->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_FORGE].seconds * 1000u;
    forge_new_attempt(f, g);
}

static void forge_advance_slider(cgo_forge *f, uint32_t ms)
{
    double rem = (double)f->speed * (double)ms / 1000.0;
    double lo = 0.0;
    double hi = (double)f->scaleMax;
    double p = f->pos;
    int dir = f->dir ? 1 : -1;

    if (f->speed <= 0) {
        return;
    }
    while (rem > 0.0) {
        double room = (dir > 0) ? (hi - p) : (p - lo);
        if (room >= rem) {
            p += (double)dir * rem;
            rem = 0.0;
        } else {
            p += (double)dir * room;
            rem -= room;
            dir = -dir;
        }
    }
    if (p < lo) {
        p = lo;
    }
    if (p > hi) {
        p = hi;
    }
    f->pos = p;
    f->dir = (int8_t)dir;
}

void cgo_forge_step(cgo_forge *f, cgo_game *g, uint32_t dt_ms)
{
    uint32_t dt = dt_ms;

    (void)g;
    for (;;) {
        if (f->done) {
            break;
        }
        if (f->elapsedMs >= f->limitMs) {
            forge_finish(f);
            break;
        }
        if (dt == 0u) {
            break;
        }
        if (!f->running) {
            uint32_t take = dt;
            if (take > f->pauseRemaining) {
                take = f->pauseRemaining;
            }
            if (take > f->limitMs - f->elapsedMs) {
                take = f->limitMs - f->elapsedMs;
            }
            f->elapsedMs += take;
            f->pauseRemaining -= take;
            dt -= take;
            if (f->pauseRemaining == 0u) {
                if (f->attemptsDone >= f->attempts) {
                    forge_finish(f);
                    break;
                }
                forge_new_attempt(f, g);
            }
            continue;
        }
        {
            uint32_t take = dt;
            if (take > f->limitMs - f->elapsedMs) {
                take = f->limitMs - f->elapsedMs;
            }
            forge_advance_slider(f, take);
            f->elapsedMs += take;
            dt -= take;
        }
    }
}

uint32_t cgo_forge_input(cgo_forge *f, cgo_game *g, uint8_t button, uint8_t down)
{
    uint8_t hit;

    (void)g;
    if (!down || f->done || button != (uint8_t)CGO_BTN_B || !f->running) {
        return 0u;
    }
    hit = (f->pos >= (double)f->zoneStart &&
           f->pos <= (double)(f->zoneStart + f->zoneWidth)) ? 1u : 0u;
    f->attemptsDone++;
    if (hit) {
        f->hits++;
    }
    f->running = 0u;
    if (f->attemptsDone >= f->attempts) {
        forge_finish(f);
    } else {
        f->pauseRemaining = (uint32_t)cgo_rule(CGI_GAME_FORGE, CGI_RULE_PAUSE_MS);
    }
    return hit ? CGO_EV_HIT : CGO_EV_MISS;
}
