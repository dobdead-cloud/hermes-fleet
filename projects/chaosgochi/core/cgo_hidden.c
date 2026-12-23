#include "cgo_hidden.h"

static uint8_t add_clamped(uint8_t cur, int delta)
{
    int v = (int)cur + delta;

    if (v < 0) {
        return 0u;
    }
    if (v > 100) {
        return 100u;
    }
    return (uint8_t)v;
}

void cgo_hidden_add(cgo_game *g, int favor, int corruption, int glory, int essence)
{
    g->hero.favor = add_clamped(g->hero.favor, favor);
    g->hero.corruption = add_clamped(g->hero.corruption, corruption);
    g->hero.glory = add_clamped(g->hero.glory, glory);
    g->hero.essence = add_clamped(g->hero.essence, essence);
}

void cgo_hidden_event(cgo_game *g, int event)
{
    const cgi_content *c = cgi_content_get();

    if (event < 0 || (size_t)event >= c->hidden_delta_count) {
        return;
    }
    cgo_hidden_add(g,
                   c->hidden_deltas[event].favor,
                   c->hidden_deltas[event].corruption,
                   c->hidden_deltas[event].glory,
                   c->hidden_deltas[event].essence);
}
