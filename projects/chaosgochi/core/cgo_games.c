#include "cgo_games.h"

#include <string.h>

static uint8_t clamp100(int v)
{
    if (v < 0) {
        return 0u;
    }
    if (v > 100) {
        return 100u;
    }
    return (uint8_t)v;
}

int cgo_rage_save_try(cgo_game *g, uint8_t *used)
{
    const cgi_tuning *t = cgo_tuning();

    if (used == NULL || *used) {
        return 0;
    }
    if (t->rage_save_max_per_run == 0u) {
        return 0;
    }
    if (g->hero.rage < t->rage_save_min) {
        return 0;
    }
    g->hero.rage = (uint8_t)(g->hero.rage - t->rage_save_cost);
    *used = 1u;
    return 1;
}

int cgo_session_start(cgo_session *s, cgo_game *g, int game)
{
    const cgi_content *c = cgi_content_get();
    const cgi_game *gd;

    if (s->active && !s->finished) {
        return CGO_START_ACTIVE;
    }
    {
        int keep = game;
        memset(s, 0, sizeof(*s));
        s->game = keep;
        s->loot_item = -1;
    }
    if (!cgo_alive(g)) {
        return CGO_START_DEAD;
    }
    if (game == CGO_SESSION_EMERGENCY) {
        if (!g->emergency) {
            return CGO_START_NOT_EMERGENCY;
        }
        cgo_control_start(&s->control, g);
        s->active = 1u;
        return CGO_START_OK;
    }
    if (game < 0 || game >= (int)CGI_GAME_COUNT) {
        return CGO_START_BAD;
    }
    gd = &c->games[game];
    if (g->emergency) {
        return CGO_START_EMERGENCY_PENDING;
    }
    if ((int)cgo_hero_rank(g) + 1 < (int)gd->min_rank) {
        return CGO_START_LOCKED;
    }
    if (game == CGI_GAME_FORGE && g->hero.chaos == 0u) {
        return CGO_START_FORGE_CLOSED;
    }
    if (g->hero.chaos < gd->chaos_cost) {
        return CGO_START_NO_CHAOS;
    }
    g->hero.chaos = (uint8_t)(g->hero.chaos - gd->chaos_cost);
    switch (game) {
    case CGI_GAME_DUEL: cgo_duel_start(&s->duel, g); break;
    case CGI_GAME_INVASION: cgo_invasion_start(&s->invasion, g); break;
    case CGI_GAME_RITUAL: cgo_ritual_start(&s->ritual, g); break;
    case CGI_GAME_FORGE: cgo_forge_start(&s->forge, g); break;
    case CGI_GAME_ARENA: cgo_arena_start(&s->arena, g); break;
    case CGI_GAME_CONTROL: cgo_control_start(&s->control, g); break;
    default: return CGO_START_BAD;
    }
    s->active = 1u;
    return CGO_START_OK;
}

static void session_finish_emergency(cgo_session *s, cgo_game *g)
{
    int won = s->control.won ? 1 : 0;
    int died = cgo_emergency_resolve(g, won);

    s->active = 0u;
    s->finished = 1u;
    s->won = won ? 1u : 0u;
    s->perfect = 0u;
    s->died = died ? 1u : 0u;
    s->xp_gained = 0u;
    s->loot_item = -1;
}

static void session_finish_ordinary(cgo_session *s, cgo_game *g)
{
    const cgi_content *c = cgi_content_get();
    const cgi_game *gd = &c->games[s->game];
    uint8_t won = 0u;
    uint8_t perfect = 0u;
    uint8_t rage_used = 0u;

    switch (s->game) {
    case CGI_GAME_DUEL:
        won = s->duel.won;
        perfect = s->duel.perfect;
        rage_used = s->duel.rageUsed;
        break;
    case CGI_GAME_INVASION:
        won = s->invasion.won;
        perfect = s->invasion.perfect;
        break;
    case CGI_GAME_RITUAL:
        won = s->ritual.won;
        perfect = s->ritual.perfect;
        break;
    case CGI_GAME_FORGE:
        won = s->forge.won;
        perfect = s->forge.perfect;
        break;
    case CGI_GAME_ARENA:
        won = s->arena.won;
        perfect = s->arena.perfect;
        rage_used = s->arena.rageUsed;
        break;
    case CGI_GAME_CONTROL:
        won = s->control.won;
        perfect = s->control.perfect;
        break;
    default:
        break;
    }
    if (rage_used) {
        perfect = 0u;
    }
    s->active = 0u;
    s->finished = 1u;
    s->won = won ? 1u : 0u;
    s->perfect = (won && perfect) ? 1u : 0u;
    s->rage_used = rage_used ? 1u : 0u;

    if (s->cancelled) {
        return;
    }
    if (won) {
        int will_bonus = cgo_path_undivided_will_bonus(g);
        int rage_bonus = cgo_path_rage_bonus(g, s->game);
        uint32_t base = (uint32_t)gd->xp_win;
        uint8_t rage_gain;
        uint8_t will_gain;
        uint8_t shield_gain;

        if (s->perfect) {
            base += (uint32_t)cgo_path_perfect_xp_bonus(g, 1);
        }
        s->xp_gained = (uint8_t)cgo_add_xp(g, base);
        rage_gain = (uint8_t)((int)gd->win_rage + rage_bonus);
        will_gain = (uint8_t)((int)gd->win_will + will_bonus);
        shield_gain = gd->win_shield;
        if (s->game == CGI_GAME_ARENA) {
            uint32_t bonus = s->arena.comboShield;
            if (bonus > s->arena.shieldMax) {
                bonus = s->arena.shieldMax;
            }
            shield_gain = (uint8_t)(shield_gain + bonus);
        }
        s->rage_gain = rage_gain;
        s->will_gain = will_gain;
        s->shield_gain = shield_gain;
        g->hero.rage = clamp100((int)g->hero.rage + (int)rage_gain);
        g->hero.will = clamp100((int)g->hero.will + (int)will_gain);
        g->hero.shield = clamp100((int)g->hero.shield + (int)shield_gain);

        if (s->game == CGI_GAME_RITUAL) {
            int fav = cgo_path_ritual_favor_bonus(g);
            cgo_hidden_event(g, CGI_HEV_RITUAL_WIN);
            if (fav > 0) {
                cgo_hidden_add(g, fav, 0, 0, 0);
            }
        } else if (s->game == CGI_GAME_CONTROL) {
            cgo_hidden_event(g, CGI_HEV_CONTROL_WIN);
        } else if (s->game == CGI_GAME_ARENA) {
            s->boss_win = 1u;
            cgo_boss_defeated(g);
        }
        if (s->game == CGI_GAME_DUEL && s->perfect) {
            cgo_hidden_event(g, CGI_HEV_PERFECT_DUEL);
        }
        s->loot_item = cgo_loot_roll(g, s->game);
        if (s->loot_item >= 0 && s->loot_item < CGI_ITEM_COUNT &&
            g->hero.stock[s->loot_item] < 0xFFFFu) {
            g->hero.stock[s->loot_item]++;
        }
        cgo_record_win(g, s->game, s->perfect);
        return;
    }

    cgo_record_loss(g);
    s->damage_taken = gd->loss_damage;
    s->died = (uint8_t)cgo_damage(g, gd->loss_damage, CGO_CAUSE_DAMAGE);
    if (!s->died) {
        s->xp_gained = (uint8_t)cgo_add_xp(g, gd->xp_loss);
    }
}

void cgo_session_step(cgo_session *s, cgo_game *g, uint32_t dt_ms)
{
    if (!s->active) {
        return;
    }
    switch (s->game) {
    case CGI_GAME_DUEL:
        cgo_duel_step(&s->duel, g, dt_ms);
        if (s->duel.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_INVASION:
        cgo_invasion_step(&s->invasion, g, dt_ms);
        if (s->invasion.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_RITUAL:
        cgo_ritual_step(&s->ritual, g, dt_ms);
        if (s->ritual.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_FORGE:
        cgo_forge_step(&s->forge, g, dt_ms);
        if (s->forge.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_ARENA:
        cgo_arena_step(&s->arena, g, dt_ms);
        if (s->arena.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_CONTROL:
        cgo_control_step(&s->control, g, dt_ms);
        if (s->control.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGO_SESSION_EMERGENCY:
        cgo_control_step(&s->control, g, dt_ms);
        if (s->control.done) {
            session_finish_emergency(s, g);
        }
        break;
    default:
        break;
    }
}

uint32_t cgo_session_input(cgo_session *s, cgo_game *g, uint8_t button, uint8_t down)
{
    uint32_t ev = 0u;

    if (!s->active) {
        return 0u;
    }
    switch (s->game) {
    case CGI_GAME_DUEL:
        ev = cgo_duel_input(&s->duel, g, button, down);
        if (s->duel.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_INVASION:
        ev = cgo_invasion_input(&s->invasion, g, button, down);
        if (s->invasion.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_RITUAL:
        ev = cgo_ritual_input(&s->ritual, g, button, down);
        if (s->ritual.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_FORGE:
        ev = cgo_forge_input(&s->forge, g, button, down);
        if (s->forge.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_ARENA:
        ev = cgo_arena_input(&s->arena, g, button, down);
        if (s->arena.done) {
            session_finish_ordinary(s, g);
        }
        break;
    case CGI_GAME_CONTROL:
        ev = cgo_control_input(&s->control, g, button, down);
        break;
    case CGO_SESSION_EMERGENCY:
        ev = cgo_control_input(&s->control, g, button, down);
        break;
    default:
        break;
    }
    return ev;
}

void cgo_session_cancel(cgo_session *s, cgo_game *g)
{
    if (!s->active) {
        return;
    }
    if (s->game == CGO_SESSION_EMERGENCY) {
        s->control.done = 1u;
        s->control.won = 0u;
        s->control.perfect = 0u;
        session_finish_emergency(s, g);
        return;
    }
    s->cancelled = 1u;
    switch (s->game) {
    case CGI_GAME_DUEL: s->duel.done = 1u; s->duel.won = 0u; s->duel.perfect = 0u; break;
    case CGI_GAME_INVASION: s->invasion.done = 1u; s->invasion.won = 0u; s->invasion.perfect = 0u; break;
    case CGI_GAME_RITUAL: s->ritual.done = 1u; s->ritual.won = 0u; s->ritual.perfect = 0u; break;
    case CGI_GAME_FORGE: s->forge.done = 1u; s->forge.won = 0u; s->forge.perfect = 0u; break;
    case CGI_GAME_ARENA: s->arena.done = 1u; s->arena.won = 0u; s->arena.perfect = 0u; break;
    case CGI_GAME_CONTROL: s->control.done = 1u; s->control.won = 0u; s->control.perfect = 0u; break;
    default: break;
    }
    session_finish_ordinary(s, g);
}
