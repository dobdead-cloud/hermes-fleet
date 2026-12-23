#include "cgo_items.h"

#include "cgo_hidden.h"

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

int cgo_use_item(cgo_game *g, int item)
{
    const cgi_content *c = cgi_content_get();
    const cgi_item *it;
    int hp_delta;

    if (!cgo_alive(g)) {
        return CGO_USE_DEAD;
    }
    if (item < 0 || (size_t)item >= c->item_count) {
        return CGO_USE_BAD_ID;
    }
    if (item == CGI_ITEM_RELIC) {
        return CGO_USE_UNUSABLE;
    }
    it = &c->items[item];
    if (g->hero.stock[item] == 0u) {
        return CGO_USE_NO_STOCK;
    }
    if (item == CGI_ITEM_HEART && g->hero.hp >= 100u) {
        return CGO_USE_DISABLED;
    }
    if (item == CGI_ITEM_CRYSTAL && g->hero.shield >= 100u) {
        return CGO_USE_DISABLED;
    }

    hp_delta = it->hp;
    if (item == CGI_ITEM_HEART && g->hero.path == CGI_PATH_PLAGUE) {
        /* Путь Мор: Сердце восстанавливает до 35 HP (bonus пути). */
        hp_delta = c->paths[CGI_PATH_TABLE_INDEX(CGI_PATH_PLAGUE)].bonus;
    }

    g->hero.stock[item]--;
    {
        int old_hp = (int)g->hero.hp;
        int new_hp = old_hp + hp_delta;
        if (new_hp > 100) {
            new_hp = 100;
        }
        if (new_hp < 0) {
            new_hp = 0;
        }
        g->hero.hp = (uint8_t)new_hp;
        if (item == CGI_ITEM_HEART && (uint32_t)(new_hp - old_hp) > 0u) {
            g->hero.healed += (uint32_t)(new_hp - old_hp);
        }
    }
    g->hero.shield = clamp100((int)g->hero.shield + (int)it->shield);
    g->hero.chaos = clamp100((int)g->hero.chaos + (int)it->chaos);
    g->hero.rage = clamp100((int)g->hero.rage + (int)it->rage);
    g->hero.will = clamp100((int)g->hero.will + (int)it->will);

    if (item == CGI_ITEM_SOUL) {
        cgo_hidden_event(g, CGI_HEV_USE_SOUL);
    } else if (item == CGI_ITEM_ESSENCE) {
        cgo_hidden_event(g, CGI_HEV_USE_ESSENCE);
    }
    if (g->hero.chaos >= 100u) {
        g->emergency = 1u;
    }
    return CGO_USE_OK;
}

int cgo_emergency_resolve(cgo_game *g, int win)
{
    const cgi_tuning *t = cgo_tuning();

    g->emergency = 0u;
    if (!cgo_alive(g)) {
        return 1;
    }
    if (win) {
        g->hero.chaos = t->emergency_win_chaos;
        g->hero.will = clamp100((int)g->hero.will + (int)t->emergency_win_will);
        cgo_hidden_event(g, CGI_HEV_CONTROL_WIN);
        return 0;
    }
    g->hero.chaos = t->emergency_loss_chaos;
    cgo_hidden_event(g, CGI_HEV_EMERGENCY_LOSS);
    return cgo_damage(g, t->emergency_loss_damage, CGO_CAUSE_POSSESSION);
}
