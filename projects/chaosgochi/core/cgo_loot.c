#include "cgo_loot.h"

#include "cgo_hidden.h"

int cgo_loot_choose_roll(int game, uint32_t roll)
{
    const cgi_content *c = cgi_content_get();
    const cgi_game *g;
    uint32_t acc = 0u;
    size_t i;

    if (game < 0 || (size_t)game >= c->game_count) {
        return -1;
    }
    g = &c->games[game];
    for (i = 0u; i < c->item_count; i++) {
        acc += g->drop[i];
        if (acc > roll) {
            return (int)i;
        }
    }
    return -1;
}

int cgo_loot_roll(cgo_game *g, int game)
{
    uint32_t roll = cgo_rng_bounded(&g->rng, 100u);

    return cgo_loot_choose_roll(game, roll);
}

void cgo_boss_defeated(cgo_game *g)
{
    const cgi_content *c = cgi_content_get();
    size_t i;

    if (g->hero.bosses < 0xFFFFu) {
        g->hero.bosses++;
    }
    cgo_hidden_event(g, CGI_HEV_BOSS_WIN);
    for (i = 0u; i < c->relic_floor_count; i++) {
        if ((uint32_t)g->hero.bosses == c->relic_floor_boss[i]) {
            uint8_t floor = c->relic_floor_relics[i];
            if (g->hero.stock[CGI_ITEM_RELIC] < floor) {
                g->hero.stock[CGI_ITEM_RELIC] = floor;
            }
        }
    }
}
