#include "tick.h"

#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "patrol.h"
#include "progression.h"
#include "radar.h"

uint32_t wah_tick_interval_sec(const wah_game *g)
{
    /* T-0132: пассивный тик TH/RG всегда 60 мин — «УСКОРЕНИЕ ×5» его не трогает. */
    (void)g;
    return WAH_PASSIVE_TICK_SEC;
}

/* T-0072: выгорание тела в Роте Смерти — −3 HP каждые 2 ч (7200 игровых сек);
 * оффлайн останавливается на HP=1. Счётчик суток — полные 24 ч в Роте. */
static void dc_apply_time(wah_game *g, uint32_t real_dt, uint8_t offline)
{
    uint32_t ts;
    uint32_t game_sec;
    uint32_t old_s;
    uint32_t new_s;
    uint32_t old_days;
    uint32_t new_days;
    uint32_t old_b;
    uint32_t new_b;
    uint32_t burns;
    uint32_t i;

    if (g == NULL || g->marine.rank != WAH_RANK_DEATH_COMPANY || real_dt == 0u) {
        return;
    }
    ts = 1u; /* T-0132: выгорание Роты Смерти «УСКОРЕНИЕ ×5» не ускоряет */
    if (ts < 1u) {
        ts = 1u;
    }
    game_sec = real_dt * ts;
    old_s = g->marine.dcSeconds;
    if (old_s > 0xFFFFFFFFu - game_sec) {
        new_s = 0xFFFFFFFFu;
    } else {
        new_s = old_s + game_sec;
    }
    g->marine.dcSeconds = new_s;
    old_days = old_s / 86400u;
    new_days = new_s / 86400u;
    if (new_days > old_days) {
        uint32_t add = new_days - old_days;
        uint32_t cur = g->marine.dcDaysSurvived;
        if (add > 0xFFFFu - cur) {
            add = 0xFFFFu - cur;
        }
        g->marine.dcDaysSurvived = (uint16_t)(cur + add);
    }
    old_b = old_s / 7200u;
    new_b = new_s / 7200u;
    burns = (new_b > old_b) ? (new_b - old_b) : 0u;
    if (burns > 64u) {
        burns = 64u;
    }
    for (i = 0u; i < burns; i++) {
        if (g->newRecruit) {
            break;
        }
        if (offline) {
            if (g->marine.hp <= 1u) {
                break; /* оффлайн-выгорание останавливается на HP=1 */
            }
            if (g->marine.hp <= 4u) {
                g->marine.hp = 1u;
            } else {
                g->marine.hp = (uint16_t)(g->marine.hp - 3u);
            }
        } else {
            if (g->marine.hp <= 3u) {
                g->marine.hp = 0u;
            } else {
                g->marine.hp = (uint16_t)(g->marine.hp - 3u);
            }
            if (g->marine.hp == 0u) {
                int out = wah_progression_handle_zero_hp(g);
                if (out == 2 && g->radar.status == WAH_RADAR_ACTIVE) {
                    wah_radar_finish(g, 0u, 1u);
                }
                break;
            }
        }
    }
}

void wah_tick_passive_one(wah_game *g, uint8_t offline)
{
    int pct_th;
    int pct_rg;
    int th_add;
    int th_before;
    int rg_before;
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

    th_add = 100 * (100 + pct_th) / 100; /* T-0071: +1 TH / 60 мин */
    th_add = th_add * wah_curse_th_rank_pct(g) / 100; /* T-0117 доп.: ×(1+0.05·ранг) */
    if (rank == WAH_RANK_DREADNOUGHT_FURIOSO || rank == WAH_RANK_DREADNOUGHT_LIB) {
        th_add /= 2; /* T-0079a: Дредноут (оба подтипа) копит TH ×0.5 */
    }
    if (offline) {
        th_add /= 2; /* T-0073: оффлайн TH +1/90 мин (+0.5/45) */
    }
    if (th_add < 0) {
        th_add = 0;
    }
    spill = 0;
    th_before = (int)g->marine.thirst * 100 + (int)g->marine.thirstFrac;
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
    /* T-0080: пассивный тик — источник ВРЕМЯ; в копилку фактическая дельта. */
    wah_curse_note_th_centi(g, (int)g->marine.thirst * 100 +
                                   (int)g->marine.thirstFrac - th_before,
                            WAH_CURSE_SRC_TICK);

    rg_add = 0;
    if (spill) {
        /* T-0120: перелив TH→RG порезан: +1 RG / 4 ч (25 сотых за 60-мин тик) =
         * 6 RG/сутки онлайн; оффлайн и Дредноут ×0.5 (12 сотых/ч → 1 RG за ~8.3 ч). */
        rg_add += WAH_SPILL_RG_CENTI;
    }
    if (rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
        rg_add += 400;
    }
    if (rg_add > 0) {
        rg_add = rg_add * (100 + pct_rg) / 100;
        if (rank == WAH_RANK_DREADNOUGHT_FURIOSO || rank == WAH_RANK_DREADNOUGHT_LIB) {
            rg_add /= 2; /* T-0079a: Дредноут (оба подтипа) копит RG ×0.5 */
        }
        if (offline) {
            rg_add /= 2; /* T-0117: оффлайн-перелив ×0.5 (6/ч) */
        }
        if (rg_add > 0) {
            int rg_diff;
            rg_before = (int)g->marine.rage * 100 + (int)g->marine.rageFrac;
            total = (uint32_t)g->marine.rage * 100u + (uint32_t)g->marine.rageFrac +
                    (uint32_t)rg_add;
            cap = 100u; /* T-0117: Ярость не уменьшается — оффлайн-кап 75 снят */
            g->marine.rage = (uint8_t)(total / 100u);
            g->marine.rageFrac = (uint8_t)(total % 100u);
            if (g->marine.rage > cap) {
                g->marine.rage = (uint8_t)cap;
                g->marine.rageFrac = 0u;
            }
            /* T-0080: пассивный тик — источник ВРЕМЯ (в целых единицах RG). T-0120:
             * перелив < 1 RG/тик, поэтому в копилку идёт разница целых (дробь
             * копится в rageFrac и засчитывается, когда набирается целая). */
            rg_diff = ((int)g->marine.rage * 100 + (int)g->marine.rageFrac) / 100 -
                      rg_before / 100;
            wah_curse_note_rage(g, rg_diff, WAH_CURSE_SRC_TICK);
        }
    }
    /* T-0071: онлайн-тик достиг RG=100 — проверка воли; оффлайн-кап 99. */
    if (!offline && !g->newRecruit) {
        (void)wah_curse_check_rage_online(g);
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
        if (g->newRecruit) {
            break;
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
    uint8_t was_dc;
    int guard;

    if (res != NULL) {
        memset(res, 0, sizeof(*res));
        res->offline = offline ? 1u : 0u;
    }
    if (g == NULL) {
        return;
    }
    start = g->marine.lastUpdateEpoch;
    was_dc = (g->marine.rank == WAH_RANK_DEATH_COMPANY) ? 1u : 0u;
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
                    wah_patrol_complete_ex(g, offline);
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
    if (was_dc && g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        dc_apply_time(g, dt, offline);
    }
    /* T-0117: оффлайн-кап RG 75 снят — Ярость не уменьшается ни в каком тике. */
    wah_marine_clamp(&g->marine, &g->progress);
    g->marine.lastUpdateEpoch = nowEpoch;
}
