#include <string.h>

#include "cgo_games.h"

static uint8_t arena_required(const cgo_arena *a, uint8_t wave)
{
    switch (wave) {
    case 0: return a->required[0];
    case 1: return a->required[1];
    case 2: return a->required[2];
    case 3: return a->required[3];
    case 4: return a->required[4];
    default: return 0u;
    }
}

void cgo_arena_start(cgo_arena *a, cgo_game *g)
{
    static const int keys[5] = {
        CGI_RULE_REQUIRED_ANSWERS_0, CGI_RULE_REQUIRED_ANSWERS_1,
        CGI_RULE_REQUIRED_ANSWERS_2, CGI_RULE_REQUIRED_ANSWERS_3,
        CGI_RULE_REQUIRED_ANSWERS_4
    };
    uint8_t i;

    memset(a, 0, sizeof(*a));
    a->waves = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_WAVES);
    a->answersPerWave = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_ANSWERS_PER_WAVE);
    a->windowMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_ANSWER_WINDOW_MS);
    a->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_ARENA].seconds * 1000u;
    if (a->waves > 8u) {
        a->waves = 8u;
    }
    if (a->answersPerWave == 0u) {
        a->answersPerWave = 1u;
    }
    for (i = 0u; i < a->waves && i < 5u; i++) {
        a->required[i] = (uint8_t)cgo_rule(CGI_GAME_ARENA, keys[i]);
    }
    a->roundSpanMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_WAVE_MS) / a->answersPerWave;
    if (a->roundSpanMs == 0u) {
        a->roundSpanMs = 1u;
    }
    a->mark = (uint8_t)cgo_rng_bounded(&g->rng, 3u);
}

static uint32_t arena_miss(cgo_arena *a, cgo_game *g)
{
    a->answered = 1u;
    if (cgo_rage_save_try(g, &a->rageUsed)) {
        a->waveSuccess++;
        a->successTotal++;
        return CGO_EV_HIT | CGO_EV_RAGE_SAVE;
    }
    return CGO_EV_MISS;
}

void cgo_arena_step(cgo_arena *a, cgo_game *g, uint32_t dt_ms)
{
    uint32_t dt = dt_ms;

    if (a->done) {
        return;
    }
    for (;;) {
        uint32_t next;
        uint32_t take;

        if (a->done) {
            break;
        }
        if (a->roundMs >= a->roundSpanMs) {
            a->roundInWave++;
            if (a->roundInWave >= a->answersPerWave) {
                if (a->waveSuccess < arena_required(a, a->wave)) {
                    a->done = 1u;
                    a->won = 0u;
                    a->perfect = 0u;
                    break;
                }
                a->wave++;
                if (a->wave >= a->waves) {
                    a->done = 1u;
                    a->won = 1u;
                    a->perfect = (a->successTotal >=
                                  (uint8_t)(a->waves * a->answersPerWave) &&
                                  !a->rageUsed) ? 1u : 0u;
                    break;
                }
                a->roundInWave = 0u;
                a->waveSuccess = 0u;
            }
            a->roundMs = 0u;
            a->answered = 0u;
            a->mark = (uint8_t)cgo_rng_bounded(&g->rng, 3u);
            continue;
        }
        if (!a->answered && a->windowMs <= a->roundSpanMs && a->roundMs >= a->windowMs) {
            (void)arena_miss(a, g);
            continue;
        }
        if (dt == 0u) {
            break;
        }
        next = a->roundSpanMs;
        if (!a->answered && a->windowMs < next) {
            next = a->windowMs;
        }
        if (next > a->roundSpanMs) {
            next = a->roundSpanMs;
        }
        if (next <= a->roundMs) {
            break;
        }
        take = next - a->roundMs;
        if (take > dt) {
            take = dt;
        }
        a->roundMs += take;
        a->elapsedMs += take;
        dt -= take;
    }
}

uint32_t cgo_arena_input(cgo_arena *a, cgo_game *g, uint8_t button, uint8_t down)
{
    if (!down || a->done || a->answered) {
        return 0u;
    }
    if (a->roundMs >= a->windowMs) {
        return 0u;   /* окно закрыто: промах зафиксирует шаг */
    }
    a->answered = 1u;
    if (button == a->mark) {
        a->waveSuccess++;
        a->successTotal++;
        return CGO_EV_HIT;
    }
    return arena_miss(a, g);
}
