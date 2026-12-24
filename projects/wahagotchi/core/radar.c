#include "radar.h"

#include <string.h>

#include "combat.h"
#include "content.h"
#include "curse.h"
#include "game.h"
#include "progression.h"

static const wah_content_enemy *enemy_by_kind(uint8_t kind)
{
    size_t i;

    for (i = 0; i < WCH_ENEMIES_COUNT; i++) {
        if (wch_enemies[i].kind == kind) {
            return &wch_enemies[i];
        }
    }
    return &wch_enemies[0];
}

/* v3.3: шаг движения — 1/4 кольца; скорость типа сохраняется (колец за оборот луча).
 * T-0111: генокрады медленнее — интервал шага +18% (был +18% скорости в T-0098). */
static uint32_t blip_micro_interval_ms(uint32_t beam_period_ms, uint8_t kind)
{
    const wah_content_enemy *e = enemy_by_kind(kind);
    uint32_t rpt = (uint32_t)e->rings_per_turn;
    uint32_t v;

    if (rpt == 0u) {
        return beam_period_ms; /* стрелок стоит на месте, только пересвет по обороту */
    }
    v = beam_period_ms / (WAH_RADAR_MICRO_STEPS * rpt);
    if (v < 1u) {
        v = 1u;
    }
    v = (v * WAH_RADAR_STEP_SLOW_PCT + 50u) / 100u;
    if (v < 1u) {
        v = 1u;
    }
    return v;
}

/* T-0098: блип на среднем/ближнем кольце (ближний бой) — не гаснет и не скрывается.
 * T-0111 (ревью): ближний бой — СРЕДНЕЕ кольцо ring 1 (R≈46 из 78), а не только
 * малое кольцо у крестика: порог ring >= rings-2 (для rings=3 это ring 1 и 2). */
uint8_t wah_radar_blip_point_blank(const wah_radar *r, const wah_blip *b)
{
    uint8_t edge;

    if (r == NULL || b == NULL || !b->active || r->rings == 0u) {
        return 0u;
    }
    if (r->rings < 2u) {
        return 1u;
    }
    edge = (r->rings >= 3u) ? (uint8_t)(r->rings - 2u) : (uint8_t)(r->rings - 1u);
    return (uint8_t)(b->ring >= edge ? 1u : 0u);
}

/* T-0098: полный шаг блипа — база × темп волны × модификатор Роты Смерти. */
uint32_t wah_radar_blip_step_ms(const wah_game *g, const wah_blip *b)
{
    uint32_t interval;
    uint8_t spct;

    if (g == NULL || b == NULL) {
        return 1u;
    }
    interval = blip_micro_interval_ms(g->radar.beam_period_ms, b->kind);
    spct = b->speed_pct ? b->speed_pct : 100u;
    interval = (interval * (uint32_t)spct) / 100u;
    if (interval < 1u) {
        interval = 1u;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        interval = (interval * 4u) / 5u; /* T-0072: блипы +25% скорости */
        if (interval < 1u) {
            interval = 1u;
        }
    }
    return interval;
}

void wah_radar_reset_state(wah_radar *r)
{
    if (r == NULL) {
        return;
    }
    memset(r, 0, sizeof(*r));
    r->status = WAH_RADAR_IDLE;
    r->parry_target = -1;
}

static int spawn_blip(wah_game *g, uint8_t kind, uint8_t ring)
{
    wah_radar *r = &g->radar;
    const wah_content_enemy *e = enemy_by_kind(kind);
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        if (!r->blips[i].active) {
            wah_blip *b = &r->blips[i];
            memset(b, 0, sizeof(*b));
            b->active = 1u;
            b->kind = kind;
            b->ring = ring;
            b->hp = e->hp;
            b->max_hp = e->hp;
            b->phase = (kind == WAH_BLIP_PATRIARCH) ? 1u : 0u;
            b->micro = 0u;
            b->angle = (uint16_t)(((r->elapsed_ms % r->beam_period_ms) * 360u) /
                                  r->beam_period_ms);
            b->speed_pct = 100u;
            b->next_move_ms = r->elapsed_ms + blip_micro_interval_ms(r->beam_period_ms, kind);
            b->lit = 1u;
            b->lit_age_ms = 0u;
            r->blip_count++;
            return i;
        }
    }
    return -1;
}

static void spawn_blip_speed(wah_game *g, uint8_t kind, uint8_t ring, uint8_t pct)
{
    int idx = spawn_blip(g, kind, ring);
    if (idx >= 0) {
        wah_blip *b = &g->radar.blips[idx];
        b->speed_pct = pct;
        b->next_move_ms = g->radar.elapsed_ms +
            (blip_micro_interval_ms(g->radar.beam_period_ms, kind) * (uint32_t)pct) / 100u;
    }
}

static void spawn_random(wah_game *g)
{
    wah_radar *r = &g->radar;
    uint32_t wave;
    uint8_t roll;

    wave = r->elapsed_ms / WAH_SPAWN_INTERVAL_MS;
    roll = (uint8_t)wah_rng_bounded(&g->rng, 100u);
    r->scenario = (uint8_t)(wave % 3u);
    /* T-0079c: сценарии волн — «одиночка» (1 быстрая, ×1.0) / «рой» (2-3
     * медленные, ×1.5) / «смешанный» (×1.0). */
    if (r->scenario == 0u) {
        (void)spawn_blip_speed(g, WAH_BLIP_SINGLE, 0u, 100u);
    } else if (r->scenario == 1u) {
        int n = 2 + (int)(roll % 2u);
        int k;
        for (k = 0; k < n && k < 3; k++) {
            (void)spawn_blip_speed(g, WAH_BLIP_SWARM, (uint8_t)(k & 1u), 150u);
        }
    } else if (roll < 50u) {
        (void)spawn_blip_speed(g, WAH_BLIP_SINGLE, 0u, 100u);
        (void)spawn_blip_speed(g, WAH_BLIP_JUMPER, 1u, 100u);
    } else {
        (void)spawn_blip_speed(g, WAH_BLIP_SHOOTER, 1u, 100u);
        (void)spawn_blip_speed(g, WAH_BLIP_SINGLE, 0u, 100u);
    }
}

void wah_radar_start(wah_game *g, uint8_t duration_min, uint32_t nowEpoch)
{
    wah_radar *r;

    if (g == NULL) {
        return;
    }
    r = &g->radar;
    wah_curse_src_reset(g); /* T-0080: копилки источников — с чистого листа на вылазку */
    wah_radar_reset_state(r);
    r->breath_done = 1u; /* T-0079c: первый спавн без выдоха */
    r->status = WAH_RADAR_ACTIVE;
    r->duration_min = duration_min;
    r->rings = (duration_min == 5u) ? 4u : 3u;
    r->scale = 1u; /* T-0132: радар/вылазка режимом «УСКОРЕНИЕ ×5» не ускоряются */
    r->sector = game_pick_sector(g);
    g->selectedSector = r->sector;
    r->duration_ms = game_sortie_duration_ms(g, duration_min);
    if (r->duration_ms < 500u) {
        r->duration_ms = 500u;
    }
    r->beam_period_ms = wah_combat_beam_period_ms(g);
    {
        /* v3.3: затухание 1.8 с; реликвия «Кристалл Астрономикона» — дольше. */
        int fade_pct = wah_relic_param_sum(&g->progress, WCH_RP_BLIP_FADE_PCT);
        uint32_t fv;
        if (fade_pct < -90) {
            fade_pct = -90;
        }
        fv = WAH_RADAR_FADE_MS * (uint32_t)(100 + fade_pct) / 100u;
        if (fv < 200u) {
            fv = 200u;
        }
        if (fv > 10000u) {
            fv = 10000u;
        }
        r->fade_ms = fv;
    }
    r->next_spawn_ms = WAH_SPAWN_FIRST_MS;
    r->next_cool_ms = r->beam_period_ms;
    r->boss_at_ms = (duration_min == 5u) ? (WAH_BOSS_SPAWN_BASE_MS / (uint32_t)r->scale) : 0u;
    r->auspex_ready_ms = 0u;
    r->parry_target = -1;
    /* T-0104: ствол по рангу (эмулятор затем перебьёт его стволом из СБОРа). */
    wah_combat_radar_default_loadout(g);
    g->marine.activeActionType = WAH_ACTION_SORTIE;
    g->marine.actionParam = 0u;
    g->marine.lastUpdateEpoch = nowEpoch;
    g->marine.actionEndEpoch = nowEpoch + (r->duration_ms + 999u) / 1000u;
    g->report.valid = 0u;
    g->report.relic = -1;
}

static uint8_t rank_base(const wah_game *g)
{
    uint8_t br = wah_marine_base_rank(&g->marine);
    if (br > (uint8_t)WAH_RANK_SANGUINARY_GUARD) {
        br = (uint8_t)WAH_RANK_SANGUINARY_GUARD;
    }
    return br;
}

static void radar_complete_normal(wah_game *g)
{
    wah_radar *r = &g->radar;
    uint8_t br = rank_base(g);
    uint32_t mult = game_xp_mult(g);
    uint32_t pct = wah_progression_xp_bonus_pct(g);
    uint32_t bonus;
    uint32_t total_xp;
    uint32_t req;
    int relic_idx = -1;
    uint8_t duration_min = r->duration_min;
    uint8_t level = g->marine.level;
    uint32_t kills = r->kills;
    uint32_t missed = r->missed;
    uint16_t ar_dmg = r->ar_dmg;
    uint16_t hp_dmg = r->hp_dmg;

    r->status = WAH_RADAR_DONE;
    bonus = WAH_SORTIE_XP_BONUS * mult; /* T-0097: плоский бонус, не растёт с рангом */
    if (pct > 0u) {
        bonus = (bonus * (100u + pct) + 99u) / 100u;
    } else {
        bonus = (bonus * (100u + pct)) / 100u;
    }
    total_xp = r->xp_frag + bonus;
    req = (r->req_frag + 25u + 5u * (uint32_t)br) * 2u; /* T-0071: реквизиция за вылазку ×2 */
    wah_progression_add_xp(g, total_xp);
    g->progress.requisitionPoints += req;
    g->marine.sortiesDone++;

    {
        uint32_t chance_bp = (duration_min == 5u) ? 300u : 150u; /* T-0078: 3%/1.5% за вылазку */
        if (wah_rng_bounded(&g->rng, 10000u) < chance_bp) {
            uint8_t weights[4] = {0u, 0u, 0u, 0u};
            uint8_t open = wah_progression_relic_tier_open_level(level);
            uint8_t tier;
            if (open >= 4u) {
                weights[0] = 28u;
                weights[1] = 28u;
                weights[2] = 29u;
                weights[3] = 15u;
            } else {
                uint8_t i;
                uint8_t share = (uint8_t)(100u / open);
                for (i = 0u; i < open; i++) {
                    weights[i] = share;
                }
            }
            if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
                /* T-0072: шанс III/IV тиров в вылазке +15% (вес ×1.15). */
                weights[2] = (uint8_t)((weights[2] * 115u + 50u) / 100u);
                weights[3] = (uint8_t)((weights[3] * 115u + 50u) / 100u);
            }
            tier = wah_progression_roll_tier(g, weights);
            if (tier >= 1u) {
                relic_idx = wah_progression_grant_relic_tier(g, tier);
            }
        }
    }
    /* T-0071: победа над Патриархом — повышенный шанс «Пера из крыла Примарха». */
    if (r->patriarch_killed &&
        wah_progression_relic_tier_open_level(level) >= 4u &&
        !wah_relic_has(&g->progress, WCH_RELIC_FEATHER_IDX) &&
        wah_rng_bounded(&g->rng, 100u) < WAH_BOSS_FEATHER_CHANCE_PCT) {
        wah_progression_add_relic(g, WCH_RELIC_FEATHER_IDX);
        if (relic_idx < 0) {
            relic_idx = (int)WCH_RELIC_FEATHER_IDX;
        }
    }

    if (!r->jammed_any) {
        (void)wah_progression_unlock_trigger(g, WCH_ACH_SORTIE_NO_JAM);
    }
    if (r->no_damage_ms >= 300000u) {
        (void)wah_progression_unlock_trigger(g, WCH_ACH_RADAR_NO_DAMAGE_SEC);
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        wah_progression_dc_survived_sortie(g); /* T-0072: пережитая вылазка */
    }
    /* T-0117: сброс RG за победу на радаре отменён — Ярость не уменьшается. */
    wah_progression_achievements_sync(g);

    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_SORTIE;
    g->report.sector = r->sector;
    g->report.evac = 0u;
    g->report.died = 0u;
    g->report.duration_h = 0u;
    g->report.kills = (uint16_t)kills;
    g->report.missed = (uint16_t)missed;
    g->report.ar_dmg = ar_dmg;
    g->report.hp_dmg = hp_dmg;
    g->report.xp = total_xp;
    g->report.req = req;
    g->report.relic = (int16_t)relic_idx;
    g->marine.activeActionType = WAH_ACTION_RESULT;
    g->marine.actionParam = 0u;
    g->marine.actionEndEpoch = g->marine.lastUpdateEpoch;
    {
        int out = wah_curse_check_rage_online(g);
        if (out == WAH_RAGE_DEATH) {
            g->report.died = 1u;
            g->marine.activeActionType = WAH_ACTION_NONE;
        }
    }
}

static void radar_complete_evac(wah_game *g)
{
    wah_radar *r = &g->radar;
    uint32_t xp = (r->xp_frag * 30u + 99u) / 100u; /* T-0097: 30% с округлением вверх (фраг 2 XP) */
    uint16_t kills = r->kills;
    uint16_t missed = r->missed;
    uint16_t ar_dmg = r->ar_dmg;
    uint16_t hp_dmg = r->hp_dmg;
    int out;

    r->status = WAH_RADAR_EVAC;
    wah_progression_add_xp(g, xp);
    /* T-0117: эвакуация +3 RG (было +6); кап 99 снят — RG=100 остаётся флагом «на грани». */
    wah_curse_add_rage_src(g, 3, WAH_CURSE_SRC_EVAC);
    out = WAH_RAGE_CALM;
    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_EVAC;
    g->report.sector = r->sector;
    g->report.evac = 1u;
    g->report.died = (out == WAH_RAGE_DEATH) ? 1u : 0u;
    g->report.duration_h = 0u;
    g->report.kills = kills;
    g->report.missed = missed;
    g->report.ar_dmg = ar_dmg;
    g->report.hp_dmg = hp_dmg;
    g->report.xp = xp;
    g->report.req = 0u;
    g->report.relic = -1;
    if (out == WAH_RAGE_DEATH) {
        g->marine.activeActionType = WAH_ACTION_NONE;
    } else {
        g->marine.activeActionType = WAH_ACTION_RESULT;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY && out != WAH_RAGE_DEATH) {
        wah_progression_dc_survived_sortie(g); /* T-0072: эвакуация засчитана как пережитая */
    }
    g->marine.actionParam = 0u;
    g->marine.actionEndEpoch = g->marine.lastUpdateEpoch;
    game_chronicle_add(g, WAH_CHRON_EVAC, (int16_t)kills, (int16_t)(xp > 30000u ? 30000u : xp));
}

static void radar_complete_death(wah_game *g)
{
    wah_radar *r = &g->radar;
    uint16_t kills = r->kills;

    r->status = WAH_RADAR_DEAD;
    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_DEATH;
    g->report.sector = r->sector;
    g->report.evac = 0u;
    g->report.died = 1u;
    g->report.duration_h = 0u;
    g->report.kills = kills;
    g->report.missed = r->missed;
    g->report.ar_dmg = r->ar_dmg;
    g->report.hp_dmg = r->hp_dmg;
    g->report.xp = 0u;
    g->report.req = 0u;
    g->report.relic = -1;
    g->marine.activeActionType = WAH_ACTION_NONE;
    g->marine.actionParam = 0u;
    g->marine.actionEndEpoch = g->marine.lastUpdateEpoch;
}

void wah_radar_finish(wah_game *g, uint8_t evac, uint8_t died)
{
    if (g == NULL || g->radar.status != WAH_RADAR_ACTIVE) {
        return;
    }
    if (died) {
        radar_complete_death(g);
    } else if (evac) {
        radar_complete_evac(g);
    } else {
        radar_complete_normal(g);
    }
}

void wah_radar_evacuate(wah_game *g)
{
    if (g == NULL || g->radar.status != WAH_RADAR_ACTIVE) {
        return;
    }
    wah_radar_finish(g, 1u, 0u);
}

static void do_cooling(wah_game *g)
{
    wah_radar *r = &g->radar;
    uint32_t amt;

    if (r->jammed) {
        return;
    }
    amt = wah_combat_cooling_pct(g);
    if (r->heat > amt) {
        r->heat = (uint16_t)(r->heat - (uint16_t)amt);
    } else {
        r->heat = 0u;
    }
}

static void process_due(wah_game *g)
{
    wah_radar *r = &g->radar;
    int guard = 0;
    int i;

    while (r->status == WAH_RADAR_ACTIVE && guard++ < 512) {
        int did = 0;

        if (r->elapsed_ms >= r->duration_ms) {
            wah_radar_finish(g, 0u, 0u);
            return;
        }
        if (r->c_down && r->c_hold_ms >= WAH_EVAC_HOLD_MS) {
            wah_radar_finish(g, 1u, 0u);
            return;
        }
        if (r->elapsed_ms >= r->next_spawn_ms) {
            if (r->blip_count == 0u && !r->breath_done) {
                /* T-0079c: «выдох» 2.5 с после зачистки перед следующей волной */
                r->breath_done = 1u;
                r->next_spawn_ms = r->elapsed_ms + WAH_RADAR_BREATH_MS;
            } else {
                if (r->blip_count < (uint8_t)(WAH_MAX_BLIPS - 2)) {
                    spawn_random(g);
                    r->breath_done = 0u;
                }
                r->next_spawn_ms += WAH_SPAWN_INTERVAL_MS;
                if (r->next_spawn_ms <= r->elapsed_ms) {
                    r->next_spawn_ms = r->elapsed_ms + WAH_SPAWN_INTERVAL_MS;
                }
            }
            did = 1;
        }
        if (r->boss_at_ms > 0u && !r->boss_spawned && r->elapsed_ms >= r->boss_at_ms) {
            r->boss_spawned = 1u;
            (void)spawn_blip(g, WAH_BLIP_PATRIARCH, 0u);
            did = 1;
        }
        if (r->elapsed_ms >= r->next_cool_ms) {
            do_cooling(g);
            r->next_cool_ms += r->beam_period_ms;
            if (r->next_cool_ms <= r->elapsed_ms) {
                r->next_cool_ms = r->elapsed_ms + r->beam_period_ms;
            }
            did = 1;
        }
        if (r->parry_active && r->elapsed_ms >= r->parry_deadline_ms) {
            wah_combat_parry_timeout(g);
            if (r->status != WAH_RADAR_ACTIVE) {
                return;
            }
            did = 1;
        }
        if (r->elapsed_ms >= r->melee_next_ms) {
            /* T-0134 (доп. 24.12): авто-мили по ближней цели (ring 1 и ближе) —
             * урон/задержка как у мили, без патронов и нагрева. */
            uint32_t md = r->melee_delay_ms ? (uint32_t)r->melee_delay_ms : WAH_RADAR_MELEE_MS;

            (void)wah_combat_melee_apply(g);
            if (r->status != WAH_RADAR_ACTIVE) {
                return;
            }
            r->melee_next_ms = r->elapsed_ms + md;
            did = 1;
        }
        for (i = 0; i < (int)WAH_MAX_BLIPS && r->status == WAH_RADAR_ACTIVE; i++) {
            wah_blip *b = &r->blips[i];
            if (!b->active) {
                continue;
            }
            if (r->elapsed_ms >= b->next_move_ms) {
                const wah_content_enemy *be = enemy_by_kind(b->kind);
                uint32_t interval = wah_radar_blip_step_ms(g, b);
                b->next_move_ms += interval;
                if (b->next_move_ms <= r->elapsed_ms) {
                    b->next_move_ms = r->elapsed_ms + interval;
                }
                if (be->rings_per_turn == 0u) {
                    /* стрелок не движется: только пересвет/выстрел раз в оборот */
                    b->micro = 0u;
                    wah_combat_pass_event(g, (uint8_t)i);
                } else {
                    uint8_t steps_per_ring = (uint8_t)(WAH_RADAR_MICRO_STEPS * be->rings_per_turn);
                    int pause = 0;
                    int hide = 0;
                    /* T-0098: вплотную (ближнее кольцо) блип не мигает и не скрывается. */
                    if (b->turns >= 1u && b->kind != WAH_BLIP_PATRIARCH) {
                        uint32_t rr = wah_rng_bounded(&g->rng, 100u);
                        if (rr < 18u) {
                            pause = 1; /* T-0079c: цель встала на шаг */
                        } else if (rr < 28u) {
                            /* T-0098: на ближнем кольце/вплотную не скрывается. */
                            if (!wah_radar_blip_point_blank(r, b)) {
                                hide = 1; /* T-0079c: мигнула и ушла с луча */
                            }
                        }
                    }
                    if (hide) {
                        b->lit = 0u;
                        b->lit_age_ms = 10000000u;
                    } else if (!pause) {
                        b->micro++;
                        if (b->micro >= steps_per_ring) {
                            b->micro = 0u;
                            /* граница кольца: combat сдвигает ring на rings_per_turn */
                            wah_combat_pass_event(g, (uint8_t)i);
                        }
                    }
                }
                if (r->status != WAH_RADAR_ACTIVE) {
                    return;
                }
                did = 1;
            }
        }
        if (!did) {
            break;
        }
    }
}

/* T-0111: пересечение лучом возрождает цель — снова lit с нуля (яркая,
 * 100% попадание). all=1 — луч сделал полный оборот, пересечены все цели. */
static void relight_crossed(wah_game *g, uint16_t a0, uint16_t a1, int all)
{
    wah_radar *r = &g->radar;
    int span = ((int)a1 - (int)a0 + 360) % 360;
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        wah_blip *b = &r->blips[i];
        int d;

        if (!b->active || b->venting) {
            continue;
        }
        d = ((int)(b->angle % 360u) - (int)a0 + 360) % 360;
        if (all || d <= span) {
            b->lit = 1u;
            b->lit_age_ms = 0u;
        }
    }
}

static uint32_t next_event_time(const wah_game *g)
{
    const wah_radar *r = &g->radar;
    uint32_t next = r->duration_ms;
    int i;

    if (r->next_spawn_ms < next) {
        next = r->next_spawn_ms;
    }
    if (r->next_cool_ms < next) {
        next = r->next_cool_ms;
    }
    if (r->boss_at_ms > 0u && !r->boss_spawned && r->boss_at_ms < next) {
        next = r->boss_at_ms;
    }
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        if (r->blips[i].active && r->blips[i].next_move_ms < next) {
            next = r->blips[i].next_move_ms;
        }
    }
    if (r->parry_active && r->parry_deadline_ms < next) {
        next = r->parry_deadline_ms;
    }
    /* T-0134 (доп. 24.12): авто-мили — ближайший удар, только пока есть
     * ближняя мили-цель (иначе таймер не будит радар). */
    if (r->status == WAH_RADAR_ACTIVE && wah_combat_melee_target(g) >= 0 &&
        r->melee_next_ms < next) {
        next = r->melee_next_ms;
    }
    if (r->c_down && r->status == WAH_RADAR_ACTIVE) {
        uint32_t need = (r->c_hold_ms < WAH_EVAC_HOLD_MS) ?
                        (WAH_EVAC_HOLD_MS - r->c_hold_ms) : 0u;
        uint32_t cand = r->elapsed_ms + need;
        if (cand < next) {
            next = cand;
        }
    }
    if (next <= r->elapsed_ms) {
        next = r->elapsed_ms + 1u;
    }
    return next;
}

void wah_radar_advance(wah_game *g, uint32_t ms)
{
    wah_radar *r;
    uint32_t remaining = ms;
    int guard = 0;

    if (g == NULL || ms == 0u) {
        return;
    }
    r = &g->radar;
    if (r->status != WAH_RADAR_ACTIVE) {
        return;
    }
    while (remaining > 0u && r->status == WAH_RADAR_ACTIVE && guard++ < 200000) {
        uint32_t next;
        uint32_t dt;
        uint32_t elapsed_dt;
        int i;

        process_due(g);
        if (r->status != WAH_RADAR_ACTIVE) {
            return;
        }
        next = next_event_time(g);
        if (next <= r->elapsed_ms) {
            next = r->elapsed_ms + 1u;
        }
        dt = next - r->elapsed_ms;
        if (dt > remaining) {
            dt = remaining;
        }
        if (dt == 0u) {
            dt = 1u;
        }
        elapsed_dt = dt;
        r->elapsed_ms += elapsed_dt;
        remaining -= elapsed_dt;
        r->no_damage_ms += elapsed_dt;
        if (r->auspex_ms > 0u) {
            if (r->auspex_ms > elapsed_dt) {
                r->auspex_ms -= elapsed_dt;
            } else {
                r->auspex_ms = 0u;
            }
        }
        if (r->c_down) {
            r->c_hold_ms += elapsed_dt;
        }
        /* T-0133: трассер выстрела гаснет по времени. */
        if (r->shot_flash_ms > 0u) {
            if ((uint32_t)r->shot_flash_ms > elapsed_dt) {
                r->shot_flash_ms = (uint16_t)(r->shot_flash_ms - elapsed_dt);
            } else {
                r->shot_flash_ms = 0u;
            }
        }
        /* T-0098: вспышка урона гаснет по времени. */
        if (r->hit_flash_ms > 0u) {
            if ((uint32_t)r->hit_flash_ms > elapsed_dt) {
                r->hit_flash_ms = (uint16_t)(r->hit_flash_ms - elapsed_dt);
            } else {
                r->hit_flash_ms = 0u;
            }
        }
        for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
            wah_blip *b = &r->blips[i];
            if (!b->active) {
                continue;
            }
            if (b->lit_age_ms < 10000000u) {
                b->lit_age_ms += elapsed_dt;
            }
        }
        {
            uint16_t prev_beam = r->beam_angle;
            r->beam_angle = (uint16_t)(((r->elapsed_ms % r->beam_period_ms) * 360u) /
                                       r->beam_period_ms);
            if (elapsed_dt >= r->beam_period_ms) {
                relight_crossed(g, 0u, 0u, 1); /* луч сделал полный оборот */
            } else if (r->beam_angle != prev_beam) {
                relight_crossed(g, prev_beam, r->beam_angle, 0);
            }
        }
    }
    process_due(g);
    wah_combat_radar_reload_step(g); /* T-0104: магазин дозаряжен по времени */
}

int wah_radar_press_a(wah_game *g)
{
    wah_radar *r;

    if (g == NULL) {
        return -1;
    }
    r = &g->radar;
    if (r->status != WAH_RADAR_ACTIVE) {
        return -1;
    }
    if (r->jammed) {
        r->jam_clicks++;
        if (r->jam_clicks >= wah_combat_jam_clear(g)) {
            r->jammed = 0u;
            r->jam_clicks = 0u;
            r->heat = 0u;
            /* T-0104: к сбросу перегрева добавляется перезарядка магазина. */
            r->ammo = 0u;
            r->reload_until_ms = r->elapsed_ms + (uint32_t)r->reload_ms;
            return 2;
        }
        return 1;
    }
    if (r->heat > 0u) {
        r->heat = (uint16_t)(r->heat / 2u);
        r->shoot_block_until_ms = r->elapsed_ms + WAH_BLOCK_MS;
        return 3;
    }
    return 0;
}

static void kill_all_blips(wah_game *g)
{
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        wah_blip *b = &g->radar.blips[i];
        uint8_t kind;
        if (!b->active) {
            continue;
        }
        kind = b->kind;
        b->active = 0u;
        if (g->radar.blip_count > 0u) {
            g->radar.blip_count--;
        }
        g->radar.kills++;
        if (kind == WAH_BLIP_PATRIARCH) {
            g->radar.patriarch_killed = 1u;
            (void)wah_progression_unlock_trigger(g, WCH_ACH_PATRIARCH_KILLED);
        }
        {
            uint32_t base_xp = WAH_SORTIE_XP_FRAG; /* T-0097: плоский XP зачистки, не растёт с рангом */
            uint32_t mult = game_xp_mult(g);
            uint32_t pct = wah_progression_xp_bonus_pct(g);
            uint32_t v = base_xp * mult;
            if (pct > 0u) {
                v = (v * (100u + pct) + 99u) / 100u;
            } else {
                v = (v * (100u + pct)) / 100u;
            }
            g->radar.xp_frag += v;
            g->radar.req_frag += 1u;
            g->marine.killsTotal++;
            wah_curse_add_thirst_centi_src(g, (int)wah_combat_th_gain_centi(g, 5u),
                                           WAH_CURSE_SRC_FRAG); /* T-0112: +0.05 TH за фраг */
        }
    }
    wah_progression_achievements_sync(g);
}

int wah_radar_press_c_short(wah_game *g)
{
    wah_radar *r;
    uint8_t br;
    uint32_t cd;

    if (g == NULL) {
        return -1;
    }
    r = &g->radar;
    if (r->status != WAH_RADAR_ACTIVE) {
        return -1;
    }
    br = rank_base(g);
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
        return 0;
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        int pct;
        if (r->elapsed_ms < r->auspex_ready_ms) {
            return 0;
        }
        pct = wah_relic_param_sum(&g->progress, WCH_RP_AUSPEX_COOLDOWN_PCT);
        if (pct < -90) {
            pct = -90;
        }
        cd = WAH_AUSPEX_CD_MS * (uint32_t)(100 + pct) / 100u;
        r->auspex_ready_ms = r->elapsed_ms + cd;
        kill_all_blips(g);
        return 1;
    }
    if (br < (uint8_t)WAH_RANK_SERGEANT) {
        return 0;
    }
    if (r->elapsed_ms < r->auspex_ready_ms) {
        return 0;
    }
    {
        int pct = wah_relic_param_sum(&g->progress, WCH_RP_AUSPEX_COOLDOWN_PCT);
        if (pct < -90) {
            pct = -90;
        }
        cd = WAH_AUSPEX_CD_MS * (uint32_t)(100 + pct) / 100u;
        r->auspex_ready_ms = r->elapsed_ms + cd;
    }
    r->auspex_ms = WAH_AUSPEX_MS;
    return 1;
}

void wah_radar_press_c_hold_begin(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (g->radar.status == WAH_RADAR_ACTIVE) {
        g->radar.c_down = 1u;
        g->radar.c_hold_ms = 0u;
    }
}

void wah_radar_press_c_hold_end(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (!g->radar.c_down) {
        return;
    }
    g->radar.c_down = 0u;
    if (g->radar.status == WAH_RADAR_ACTIVE && g->radar.c_hold_ms < WAH_EVAC_HOLD_MS) {
        (void)wah_radar_press_c_short(g);
    }
    g->radar.c_hold_ms = 0u;
}

/* T-0079c: цель горит, пока не дойдёт до внутреннего кольца (не фикс. 1.8 с). */
uint32_t wah_radar_blip_lit_ms(const wah_radar *r, const wah_blip *b)
{
    const wah_content_enemy *e;
    uint32_t rpt;
    double pos, last, remain;
    uint32_t ms;

    if (r == NULL || b == NULL) {
        return WAH_RADAR_FADE_MS;
    }
    e = enemy_by_kind(b->kind);
    rpt = (uint32_t)e->rings_per_turn;
    if (rpt == 0u || r->rings < 2u) {
        return r->fade_ms ? r->fade_ms : 1u;
    }
    pos = (double)b->ring + (double)b->micro / (double)WAH_RADAR_MICRO_STEPS;
    last = (double)(r->rings - 1u);
    remain = last - pos;
    if (remain < 0.0) {
        remain = 0.0;
    }
    ms = (uint32_t)(remain * (double)r->beam_period_ms / (double)rpt);
    /* T-0133: затухание привязано к движению, но база сокращена 1800 -> 1300 мс:
     * lit_ms масштабируется на r->fade_ms / WAH_RADAR_FADE_REF_MS (−28% без реликвии). */
    if (r->fade_ms > 0u) {
        ms = ms * r->fade_ms / WAH_RADAR_FADE_REF_MS;
    }
    if (ms < 1200u) {
        ms = 1200u;
    }
    return ms;
}

/* T-0133: плавная позиция блипа — интерполяция между микро-шагами (1/4 кольца).
 * Та же формула, что рисовал эмулятор; теперь одна на ядро и рендер. */
double wah_radar_blip_pos(const wah_game *g, const wah_blip *b)
{
    const wah_content_enemy *be;
    const wah_radar *r;
    uint32_t interval;
    double frac = 0.0;

    if (g == NULL || b == NULL) {
        return 0.0;
    }
    r = &g->radar;
    be = enemy_by_kind(b->kind);
    if (be == NULL || be->rings_per_turn == 0u) {
        return (double)b->ring + (double)b->micro / (double)WAH_RADAR_MICRO_STEPS;
    }
    interval = wah_radar_blip_step_ms(g, b);
    if (b->next_move_ms > r->elapsed_ms && interval > 0u) {
        frac = 1.0 - (double)(b->next_move_ms - r->elapsed_ms) / (double)interval;
        if (frac < 0.0) {
            frac = 0.0;
        }
        if (frac > 1.0) {
            frac = 1.0;
        }
    }
    return (double)b->ring +
           ((double)b->micro + frac) / (double)WAH_RADAR_MICRO_STEPS;
}

/* T-0111: состояние цели по кольцу-индикатору: 2 — яркое (100% попадание),
 * 1 — тусклое (50%), 0 — «еле видно» (попасть нельзя). Вплотную — всегда 2. */
uint8_t wah_radar_blip_state(const wah_radar *r, const wah_blip *b)
{
    uint32_t lit_ms;
    uint32_t bright_ms;

    if (r == NULL || b == NULL || !b->active || b->venting) {
        return 0u;
    }
    if (wah_radar_blip_point_blank(r, b)) {
        return 2u; /* T-0098: вплотную виден и бьётся всегда, не затухает */
    }
    lit_ms = wah_radar_blip_lit_ms(r, b);
    if (b->lit && b->lit_age_ms < lit_ms) {
        bright_ms = (lit_ms * WAH_RADAR_BRIGHT_PCT) / 100u;
        if (bright_ms < 1u) {
            bright_ms = 1u;
        }
        return (b->lit_age_ms < bright_ms) ? 2u : 1u;
    }
    if (r->auspex_ms > 0u) {
        return 1u; /* ауспекс показывает тусклые цели — 50% */
    }
    return 0u; /* «еле видно» — выстрел не тратит патрон */
}

uint8_t wah_radar_visible_count(const wah_game *g)
{
    uint8_t n = 0u;
    int i;

    if (g == NULL) {
        return 0u;
    }
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &g->radar.blips[i];
        if (wah_radar_blip_state(&g->radar, b) >= 1u) {
            n++;
        }
    }
    return n;
}

const wah_blip *wah_radar_first_visible(const wah_game *g)
{
    int i;

    if (g == NULL) {
        return NULL;
    }
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &g->radar.blips[i];
        if (wah_radar_blip_state(&g->radar, b) >= 1u) {
            return b;
        }
    }
    return NULL;
}
