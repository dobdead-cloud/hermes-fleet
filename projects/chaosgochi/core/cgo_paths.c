#include "cgo_paths.h"

static const cgi_path *path_ref(int path)
{
    const cgi_content *c = cgi_content_get();

    if (path < CGI_PATH_BLOOD || path > CGI_PATH_UNDIVIDED) {
        return NULL;
    }
    return &c->paths[CGI_PATH_TABLE_INDEX(path)];
}

int cgo_path_unlocked(const cgo_game *g, int path)
{
    const cgi_path *p = path_ref(path);
    size_t i;

    if (p == NULL) {
        return 0;
    }
    switch (path) {
    case CGI_PATH_BLOOD:
        return ((uint32_t)g->hero.winsByGame[CGI_GAME_DUEL] +
                (uint32_t)g->hero.winsByGame[CGI_GAME_ARENA]) >= (uint32_t)p->need;
    case CGI_PATH_PLAGUE:
        return g->hero.healed >= (uint32_t)p->need;
    case CGI_PATH_ABYSS:
        return (uint32_t)g->hero.winsByGame[CGI_GAME_RITUAL] >= (uint32_t)p->need;
    case CGI_PATH_PRIDE:
        return (uint32_t)g->hero.perfectByGame[CGI_GAME_DUEL] >= (uint32_t)p->need;
    case CGI_PATH_UNDIVIDED:
        for (i = 0u; i < CGI_GAME_COUNT; i++) {
            if ((uint32_t)g->hero.winsByGame[i] < (uint32_t)p->need) {
                return 0;
            }
        }
        return 1;
    default:
        return 0;
    }
}

int cgo_path_choose(cgo_game *g, int path)
{
    const cgi_tuning *t = cgo_tuning();
    const cgi_path *p = path_ref(path);

    if (p == NULL) {
        return CGO_PATH_ERR_BAD_ID;
    }
    if (g->hero.path == (uint8_t)path) {
        return CGO_PATH_ERR_SAME;
    }
    if (g->hero.xp < (uint32_t)t->path_min_xp) {
        return CGO_PATH_ERR_XP;
    }
    if (!cgo_path_unlocked(g, path)) {
        return CGO_PATH_ERR_LOCKED;
    }
    if (g->hero.path != (uint8_t)CGI_PATH_NONE) {
        if (g->hero.time < g->hero.pathAt) {
            return CGO_PATH_ERR_COOLDOWN;
        }
        if (g->hero.stock[CGI_ITEM_SOUL] < t->path_change_soul) {
            return CGO_PATH_ERR_NO_SOUL;
        }
        g->hero.stock[CGI_ITEM_SOUL] = (uint16_t)(g->hero.stock[CGI_ITEM_SOUL] - t->path_change_soul);
    }
    g->hero.path = (uint8_t)path;
    g->hero.pathAt = g->hero.time + (uint32_t)t->path_change_hours * 3600u;
    return 0;
}

int cgo_path_rage_bonus(const cgo_game *g, int game)
{
    const cgi_path *p = path_ref(CGI_PATH_BLOOD);

    if (g->hero.path != CGI_PATH_BLOOD || p == NULL) {
        return 0;
    }
    if (game == CGI_GAME_DUEL || game == CGI_GAME_ARENA) {
        return p->bonus;
    }
    return 0;
}

int cgo_path_perfect_xp_bonus(const cgo_game *g, int perfect)
{
    const cgi_path *p = path_ref(CGI_PATH_PRIDE);

    if (!perfect || g->hero.path != CGI_PATH_PRIDE || p == NULL) {
        return 0;
    }
    return p->bonus;
}

int cgo_path_ritual_favor_bonus(const cgo_game *g)
{
    const cgi_path *p = path_ref(CGI_PATH_ABYSS);

    if (g->hero.path != CGI_PATH_ABYSS || p == NULL) {
        return 0;
    }
    return p->bonus;
}

int cgo_path_undivided_will_bonus(const cgo_game *g)
{
    const cgi_path *p = path_ref(CGI_PATH_UNDIVIDED);
    size_t i;

    if (g->hero.path != CGI_PATH_UNDIVIDED || p == NULL) {
        return 0;
    }
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        if (g->hero.winsToday[i] != 0u) {
            return 0;
        }
    }
    return p->bonus;
}

int cgo_path_heart_hp(const cgo_game *g)
{
    const cgi_content *c = cgi_content_get();
    const cgi_path *p = path_ref(CGI_PATH_PLAGUE);

    if (g->hero.path == CGI_PATH_PLAGUE && p != NULL) {
        return p->bonus;
    }
    return c->items[CGI_ITEM_HEART].hp;
}

void cgo_record_win(cgo_game *g, int game, int perfect)
{
    if (game < 0 || (size_t)game >= CGI_GAME_COUNT) {
        return;
    }
    if (g->hero.wins < 0xFFFFu) {
        g->hero.wins++;
    }
    if (g->hero.winsByGame[game] < 0xFFFFu) {
        g->hero.winsByGame[game]++;
    }
    if (g->hero.winsToday[game] < 0xFFu) {
        g->hero.winsToday[game]++;
    }
    if (perfect) {
        if (g->hero.perfect < 0xFFFFu) {
            g->hero.perfect++;
        }
        if (g->hero.perfectByGame[game] < 0xFFFFu) {
            g->hero.perfectByGame[game]++;
        }
    }
}

void cgo_record_loss(cgo_game *g)
{
    if (g->hero.losses < 0xFFFFu) {
        g->hero.losses++;
    }
}
