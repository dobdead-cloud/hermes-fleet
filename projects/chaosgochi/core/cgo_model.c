#include "cgo_model.h"

#include <string.h>

#include "cgo_hidden.h"

#define CGO_HP0 100u
#define CGO_SHIELD0 70u
#define CGO_CHAOS0 55u
#define CGO_RAGE0 10u
#define CGO_WILL0 70u

const cgi_tuning *cgo_tuning(void)
{
    return cgi_content_get()->tuning;
}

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

int cgo_alive(const cgo_game *g)
{
    return (g != NULL && !g->hero.dead && g->hero.hp > 0u) ? 1 : 0;
}

int cgo_rank_for_xp(uint32_t xp)
{
    const cgi_content *c = cgi_content_get();
    int rank = 0;
    size_t i;

    for (i = 0u; i < c->rank_count; i++) {
        const cgi_rank *r = &c->ranks[i];
        if (!r->visible || r->xp == CGI_RANK_XP_NONE) {
            continue;
        }
        if (xp >= r->xp) {
            rank = (int)i;
        }
    }
    return rank;
}

int cgo_hero_rank(const cgo_game *g)
{
    if (g->hero.ascended) {
        return CGI_RANK_ASCENDED;
    }
    return cgo_rank_for_xp(g->hero.xp);
}

uint32_t cgo_rank_next_xp(int rank)
{
    const cgi_content *c = cgi_content_get();

    if (rank < 0) {
        rank = 0;
    }
    if ((size_t)rank + 1u < c->rank_count) {
        const cgi_rank *n = &c->ranks[rank + 1];
        if (n->visible && n->xp != CGI_RANK_XP_NONE) {
            return n->xp;
        }
    }
    return 0u;
}

const char *cgo_rank_name(int rank)
{
    const cgi_content *c = cgi_content_get();

    if (rank < 0 || (size_t)rank >= c->rank_count) {
        return "";
    }
    return c->ranks[rank].name;
}

void cgo_new_hero(cgo_game *g)
{
    const cgi_content *c = cgi_content_get();
    const cgi_tuning *t = c->tuning;
    size_t i;

    memset(&g->hero, 0, sizeof(g->hero));
    g->hero.hp = CGO_HP0;
    g->hero.shield = CGO_SHIELD0;
    g->hero.chaos = CGO_CHAOS0;
    g->hero.rage = CGO_RAGE0;
    g->hero.will = CGO_WILL0;
    g->hero.xp = 0u;
    for (i = 0u; i < c->item_count; i++) {
        g->hero.stock[i] = c->items[i].start;
    }
    g->hero.fateRoll = (uint8_t)cgo_rng_bounded(&g->rng, (uint32_t)(t->fate_roll_max - t->fate_roll_min + 1u));
    g->hero.fateRoll = (uint8_t)(g->hero.fateRoll + t->fate_roll_min);
    g->hero.vision = (uint8_t)(g->hero.fateRoll % t->vision_mod);
    g->hero.path = CGI_PATH_NONE;
    g->hero.pathAt = 0u;
    g->hero.ascendRoll = -1;
    g->hero.time = CGO_START_TIME_SEC;
    g->hero.xpDay = g->hero.time / CGO_DAY_SEC;
    g->hero.dead = 0u;
    g->hero.deadCause = CGO_CAUSE_NONE;
    memset(&g->ritual, 0, sizeof(g->ritual));
    g->emergency = 0u;
}

void cgo_init(cgo_game *g, uint64_t seed)
{
    memset(g, 0, sizeof(*g));
    cgo_rng_seed(&g->rng, seed);
    g->prog.timeScale = 1u;
    g->prog.soundOn = 1u;
    g->prog.brightness = 128u;
    g->prog.lastUpdateEpoch = 0u;
    cgo_new_hero(g);
}

uint32_t cgo_active_sec(uint32_t t)
{
    uint32_t day = t / CGO_DAY_SEC;
    uint32_t h = t % CGO_DAY_SEC;
    uint32_t within;

    /* Окно сна 01:00–07:00 заморожено: вклад часа фиксируется на 1 ч. */
    if (h < 3600u) {
        within = h;
    } else if (h < 25200u) {
        within = 3600u;
    } else {
        within = h - 21600u;
    }
    return day * 64800u + within;
}

uint32_t cgo_age_days(const cgo_game *g)
{
    if (g->hero.time <= CGO_START_TIME_SEC) {
        return 0u;
    }
    return (g->hero.time - CGO_START_TIME_SEC) / CGO_DAY_SEC;
}

void cgo_day_check(cgo_game *g)
{
    uint32_t day = g->hero.time / CGO_DAY_SEC;

    if (day != g->hero.xpDay) {
        g->hero.xpDay = day;
        g->hero.todayXp = 0u;
        memset(g->hero.winsToday, 0, sizeof(g->hero.winsToday));
    }
}

void cgo_advance(cgo_game *g, uint32_t nowEpoch, uint8_t offline, cgo_tick_result *res)
{
    const cgi_tuning *t = cgo_tuning();
    uint32_t old_time = g->hero.time;
    uint32_t dt = (nowEpoch >= g->prog.lastUpdateEpoch) ? (nowEpoch - g->prog.lastUpdateEpoch) : 0u;
    uint32_t ts = g->prog.timeScale ? g->prog.timeScale : 1u;
    uint64_t nt = (uint64_t)old_time + (uint64_t)dt * (uint64_t)ts;
    uint32_t new_time = (nt > 0xFFFFFFFFull) ? 0xFFFFFFFFu : (uint32_t)nt;
    uint64_t a0;
    uint64_t a1;
    uint64_t ticks = 0u;
    uint32_t applied = 0u;

    g->prog.lastUpdateEpoch = nowEpoch;
    if (new_time < old_time) {
        new_time = old_time;
    }
    g->hero.time = new_time;
    if (res != NULL) {
        res->hours = 0u;
        res->died = g->hero.dead;
    }
    if (g->hero.dead) {
        return;
    }

    a0 = cgo_active_sec(old_time);
    a1 = cgo_active_sec(new_time);
    if (a1 > a0) {
        ticks = a1 / 3600u - a0 / 3600u;
    }
    if (offline && ticks > t->offline_max_hours) {
        ticks = t->offline_max_hours;
    }
    while ((uint32_t)ticks > applied && cgo_alive(g)) {
        int chaos = (int)g->hero.chaos + (int)t->hour_chaos;
        int rage = (int)g->hero.rage + (int)t->hour_rage;

        g->hero.chaos = clamp100(chaos);
        g->hero.rage = clamp100(rage);
        applied++;
        if ((int)g->hero.chaos < (int)t->hour_low_threshold) {
            int hp = (int)g->hero.hp + (int)t->hour_low_hp;
            if (offline && hp < (int)t->offline_hp_floor) {
                hp = (int)t->offline_hp_floor;
            }
            if (hp < 0) {
                hp = 0;
            }
            g->hero.hp = (uint8_t)hp;
            if (g->hero.hp == 0u) {
                cgo_death(g, CGO_CAUSE_STARVATION);
                break;
            }
        }
        if ((int)g->hero.chaos >= (int)t->hour_will_from &&
            (int)g->hero.chaos <= (int)t->hour_will_to) {
            g->hero.will = clamp100((int)g->hero.will + (int)t->hour_will_bonus);
        }
        if ((int)g->hero.chaos >= 90) {
            cgo_hidden_event(g, CGI_HEV_HOUR_CHAOS_GE_90);
        }
    }
    g->hero.partialMs = 0u;
    cgo_day_check(g);
    if (res != NULL) {
        res->hours = applied;
        res->died = g->hero.dead;
    }
}

uint32_t cgo_add_xp(cgo_game *g, uint32_t base)
{
    const cgi_tuning *t = cgo_tuning();
    uint32_t avail;
    uint32_t gain;

    if (!cgo_alive(g)) {
        return 0u;
    }
    cgo_day_check(g);
    avail = (g->hero.todayXp < t->daily_xp_cap) ? (uint32_t)t->daily_xp_cap - g->hero.todayXp : 0u;
    gain = (base < avail) ? base : avail;
    if (g->hero.xp > 0xFFFFFFFFu - gain) {
        g->hero.xp = 0xFFFFFFFFu;
    } else {
        g->hero.xp += gain;
    }
    g->hero.todayXp = (uint16_t)(g->hero.todayXp + gain);
    return gain;
}

void cgo_death(cgo_game *g, uint8_t cause)
{
    cgo_fallen rec;
    uint32_t days;
    size_t i;

    if (g->hero.dead) {
        return;
    }
    g->hero.dead = 1u;
    g->hero.hp = 0u;
    g->hero.deadCause = cause;
    days = cgo_age_days(g);
    rec.rank = (uint8_t)cgo_hero_rank(g);
    rec.days = (days > 0xFFFFu) ? 0xFFFFu : (uint16_t)days;
    rec.cause = cause;
    for (i = 1u; i < CGO_FALLEN_MAX; i++) {
        g->prog.fallen[i - 1u] = g->prog.fallen[i];
    }
    g->prog.fallen[CGO_FALLEN_MAX - 1u] = rec;
    if (g->prog.deadCount < 0xFFFFu) {
        g->prog.deadCount++;
    }
}

int cgo_damage(cgo_game *g, uint32_t amount, uint8_t cause)
{
    uint32_t block;
    uint32_t rem;

    if (!cgo_alive(g) || amount == 0u) {
        return g->hero.dead;
    }
    block = (amount < (uint32_t)g->hero.shield) ? amount : (uint32_t)g->hero.shield;
    g->hero.shield = (uint8_t)(g->hero.shield - block);
    rem = amount - block;
    if (rem >= (uint32_t)g->hero.hp) {
        cgo_death(g, cause);
        return 1;
    }
    g->hero.hp = (uint8_t)(g->hero.hp - rem);
    return 0;
}

int cgo_help_ready(const cgo_game *g, int kind)
{
    const cgi_tuning *t = cgo_tuning();
    const cgo_hero *h = &g->hero;
    uint32_t cd;

    if (g == NULL || !cgo_alive(g)) {
        return 0;
    }
    cd = (uint32_t)t->help_cooldown_hours * 3600u;
    if (kind == 0) {
        if (h->chaos >= t->help_chaos_under) return 0;
        if (h->stock[CGI_ITEM_ENERGY] || h->stock[CGI_ITEM_SOUL] ||
            h->stock[CGI_ITEM_ESSENCE]) return 0;
        if (h->time < h->foodAt + cd) return 0;
        return 1;
    }
    if (kind != 1) return 0;
    if (h->hp >= t->help_hp_under) return 0;
    if (h->stock[CGI_ITEM_HEART]) return 0;
    if (h->time < h->restAt + cd) return 0;
    return 1;
}

int cgo_help_apply(cgo_game *g, int kind)
{
    const cgi_tuning *t = cgo_tuning();

    if (!cgo_help_ready(g, kind)) {
        return -1;
    }
    if (kind == 0) {
        g->hero.chaos = t->help_chaos_to;
        g->hero.foodAt = g->hero.time;
    } else {
        g->hero.hp = t->help_hp_to;
        g->hero.restAt = g->hero.time;
    }
    return 0;
}
