#include <string.h>

#include "cgo_games.h"

void cgo_control_start(cgo_control *c, cgo_game *g)
{
    (void)g;
    memset(c, 0, sizeof(*c));
    c->durationMs = (uint32_t)cgi_content_get()->games[CGI_GAME_CONTROL].seconds * 1000u;
    c->insideNeedMs = (uint32_t)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_INSIDE_MS);
    c->radius = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_RADIUS_PX);
    c->fieldX = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_FIELD_X);
    c->impulseIntervalMs = (uint32_t)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_IMPULSE_INTERVAL_MS);
    c->impulse = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_IMPULSE);
    c->vmax = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_VMAX);
    c->accel = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_ACCEL);
    c->brake = (double)cgo_rule(CGI_GAME_CONTROL, CGI_RULE_BRAKE);
    c->x = 0.0;
    c->v = 0.0;
}

static void control_tick20(cgo_control *c, cgo_game *g)
{
    if (c->impulseIntervalMs != 0u &&
        (c->elapsedMs % c->impulseIntervalMs) == 0u) {
        double s = cgo_rng_bounded(&g->rng, 2u) ? 1.0 : -1.0;
        c->v += s * c->impulse;
    }
    if (c->heldB) {
        double dv = c->brake * 0.02;
        if (c->v > 0.0) {
            c->v -= dv;
            if (c->v < 0.0) {
                c->v = 0.0;
            }
        } else if (c->v < 0.0) {
            c->v += dv;
            if (c->v > 0.0) {
                c->v = 0.0;
            }
        }
    } else {
        double a = 0.0;
        if (c->heldA && !c->heldC) {
            a = -c->accel;
        } else if (c->heldC && !c->heldA) {
            a = c->accel;
        }
        c->v += a * 0.02;
    }
    if (c->v > c->vmax) {
        c->v = c->vmax;
    }
    if (c->v < -c->vmax) {
        c->v = -c->vmax;
    }
    c->x += c->v * 0.02;
    if (c->x > c->fieldX) {
        c->x = c->fieldX;
        c->v = 0.0;
    }
    if (c->x < -c->fieldX) {
        c->x = -c->fieldX;
        c->v = 0.0;
    }
    if (c->x >= -c->radius && c->x <= c->radius) {
        c->insideMs += 20u;
    }
    c->elapsedMs += 20u;
    if (c->elapsedMs >= c->durationMs) {
        c->done = 1u;
        c->won = (c->insideMs >= c->insideNeedMs) ? 1u : 0u;
        c->perfect = (c->insideMs >= c->durationMs) ? 1u : 0u;
    }
}

void cgo_control_step(cgo_control *c, cgo_game *g, uint32_t dt_ms)
{
    c->accumMs += dt_ms;
    while (!c->done && c->accumMs >= 20u) {
        c->accumMs -= 20u;
        control_tick20(c, g);
    }
}

uint32_t cgo_control_input(cgo_control *c, cgo_game *g, uint8_t button, uint8_t down)
{
    (void)g;
    switch (button) {
    case CGO_BTN_A: c->heldA = down ? 1u : 0u; break;
    case CGO_BTN_B: c->heldB = down ? 1u : 0u; break;
    case CGO_BTN_C: c->heldC = down ? 1u : 0u; break;
    default: break;
    }
    return 0u;
}
