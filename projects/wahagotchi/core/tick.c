#include "tick.h"

#include <string.h>

#include "content.h"
#include "game.h"
#include "patrol.h"
#include "progression.h"

uint32_t wah_tick_interval_sec(const wah_game *g)
{
    uint32_t ts = (g != NULL) ? game_time_scale(g) : 1u;

    return WAH_PASSIVE_TICK_SEC / ts;
}

void wah_tick_passive_one(wah_game *g, uint8_t offline)
{
    int pct_th;
    int pct_rg;
    int th_add;
    int spill;
    int rg_add;
    int rank;
    uint32_t total;
    uint32_t cap;

    if (g == NULL) {
        return;
    }
    rank = g->marine.rank;
    pct_th = wah_relic_param_sum(&g->progress, WCH_RP_PASSIVE_THIRST_PCT);
    if (pct_th < -90) {
        pct_th = -90;
    }
    pct_rg = wah_relic_param_sum(&g->progress, WCH_RP_PASSIVE_RAGE_PCT);
    if (pct_rg < -90) {
        pct_rg = -90;
    }

    th_add = 200 * (100 + pct_th) / 100;
    if (rank == WAH_RANK_DREADNOUGHT_LIB) {
        th_add /= 2;
    }
    if (th_add < 0) {
        th_add = 0;
    }
    spill = 0;
    if (g->marine.thirst >= 100u) {
        spill = 1;
    } else {
        total = (uint32_t)g->marine.thirst * 100u + (uint32_t)g->marine.thirstFrac +
                (uint32_t)th_add;
        if (total >= 10000u) {
            g->marine.thirst = 100u;
            g->marine.thirstFrac = 0u;
            spill = 1;
        } else {
            g->marine.thirst = (uint8_t)(total / 100u);
            g->marine.thirstFrac = (uint8_t)(total % 100u);
        }
    }

    rg_add = 0;
    if (spill) {
        rg_add += 300;
    }
    if (rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
        rg_add += 400;
    }
    if (rg_add > 0) {
        rg_add = rg_add * (100 + pct_rg) / 100;
        if (rank == WAH_RANK_DREADNOUGHT_LIB) {
            rg_add /= 2;
        }
        if (rg_add > 0) {
            uint32_t floor_rage;
            total = (uint32_t)g->marine.rage * 100u + (uint32_t)g->marine.rageFrac +
                    (uint32_t)rg_add;
            cap = offline ? 99u : 100u;
            g->marine.rage = (uint8_t)(total / 100u);
            g->marine.rageFrac = (uint8_t)(total % 100u);
            if (g->marine.rage > cap) {
                g->marine.rage = (uint8_t)cap;
                g->marine.rageFrac = 0u;
            }
            floor_rage = wah_min_rage(g->marine.level);
            if (g->marine.rage < floor_rage) {
                g->marine.rage = (uint8_t)floor_rage;
                g->marine.rageFrac = 0u;
            }
        }
    }
}

static void apply_ticks_range(wah_game *g, uint32_t t0, uint32_t t1, uint32_t interval,
                              uint8_t offline, wah_tick_result *res)
{
    uint32_t k0;
    uint32_t k1;
    uint32_t n;
    uint32_t i;

    if (interval == 0u || t1 <= t0) {
        return;
    }
    k0 = t0 / interval;
    k1 = t1 / interval;
    if (k1 <= k0) {
        return;
    }
    n = k1 - k0;
    if (n > 100000u) {
        n = 100000u;
    }
    for (i = 0u; i < n; i++) {
        wah_tick_passive_one(g, offline);
        if (res != NULL) {
            res->ticks++;
        }
    }
}

void wah_tick_advance_ex(wah_game *g, uint32_t nowEpoch, uint8_t offline,
                         wah_tick_result *res)
{
    uint32_t start;
    uint32_t dt;
    uint32_t end;
    uint32_t cursor;
    uint32_t interval;
    uint32_t action_end;
    uint8_t action;
    int guard;

    if (res != NULL) {
        memset(res, 0, sizeof(*res));
        res->offline = offline ? 1u : 0u;
    }
    if (g == NULL) {
        return;
    }
    start = g->marine.lastUpdateEpoch;
    if (nowEpoch <= start) {
        if (nowEpoch < start) {
            g->marine.lastUpdateEpoch = nowEpoch;
        }
        return;
    }
    dt = nowEpoch - start;
    if (dt > WAH_OFFLINE_CAP_SEC) {
        dt = WAH_OFFLINE_CAP_SEC;
    }
    end = start + dt;
    cursor = start;
    interval = wah_tick_interval_sec(g);
    if (interval == 0u) {
        interval = WAH_PASSIVE_TICK_SEC;
    }

    guard = 0;
    while (cursor < end && guard++ < 16) {
        action = g->marine.activeActionType;
        if (action == WAH_ACTION_PATROL || action == WAH_ACTION_RITUAL_ART) {
            action_end = g->marine.actionEndEpoch;
            if (action_end <= end) {
                if (action_end > cursor) {
                    apply_ticks_range(g, cursor, action_end, interval, offline, res);
                    cursor = action_end;
                }
                if (action == WAH_ACTION_PATROL) {
                    wah_patrol_complete(g);
                    if (res != NULL) {
                        res->patrol_done = 1u;
                        res->action_done = 1u;
                    }
                } else {
                    game_art_complete(g);
                    if (res != NULL) {
                        res->art_done = 1u;
                        res->action_done = 1u;
                    }
                }
                continue;
            }
        }
        apply_ticks_range(g, cursor, end, interval, offline, res);
        cursor = end;
    }
    if (cursor < end) {
        apply_ticks_range(g, cursor, end, interval, offline, res);
    }
    if (offline && g->marine.rage > 99u) {
        g->marine.rage = 99u;
        g->marine.rageFrac = 0u;
    }
    wah_marine_clamp(&g->marine, &g->progress);
    g->marine.lastUpdateEpoch = nowEpoch;
}
