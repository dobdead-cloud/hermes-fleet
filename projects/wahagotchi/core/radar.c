#include "radar.h"

#include <string.h>

#include "combat.h"
#include "game.h"
#include "progression.h"

uint32_t radar_interval_ms(uint64_t seed, uint32_t blip_index, uint8_t rate_pct)
{
    uint64_t h;
    uint32_t ms;
    uint64_t mixed;

    mixed = seed ^ (0x9E3779B97F4A7C15ULL * ((uint64_t)blip_index + 1u));
    h = wah_rng_hash64(mixed);
    if (blip_index == 0u) {
        ms = 60000u + (uint32_t)(h % 60001u); /* первый блип: 1–2 игровые минуты */
    } else {
        ms = 240000u + (uint32_t)(h % 360001u); /* далее каждые 4–10 минут */
    }
    if (rate_pct < 50u) {
        rate_pct = 50u;
    }
    if (rate_pct > 200u) {
        rate_pct = 200u;
    }
    ms = (uint32_t)(((uint64_t)ms * 100u) / (uint64_t)rate_pct);
    if (ms < 10000u) {
        ms = 10000u;
    }
    return ms;
}

uint32_t radar_window_ms(uint8_t sector, uint8_t equipment)
{
    uint32_t w = WAH_BLIP_WINDOW_MS;

    if (sector == 1u) { /* Ксено-улей: окно 4 с */
        w = WAH_BLIP_WINDOW_FAST_MS;
    }
    if (equipment == 2u) { /* молот+щит: медленный, окно короче на 1 с */
        if (w > 3000u + 1000u) {
            w -= 1000u;
        } else if (w > 3000u) {
            w = 3000u;
        }
    }
    return w;
}

uint8_t radar_sector_blip_kind(uint8_t sector, uint32_t blip_index, uint64_t seed)
{
    static const uint8_t kinds[6][2] = {
        { WAH_BLIP_CONTACT, WAH_BLIP_CEILING },
        { WAH_BLIP_SWARM, WAH_BLIP_CONTACT },
        { WAH_BLIP_RITUAL, WAH_BLIP_CONTACT },
        { WAH_BLIP_STALKER, WAH_BLIP_CEILING },
        { WAH_BLIP_RITUAL, WAH_BLIP_SWARM },
        { WAH_BLIP_WARP, WAH_BLIP_STALKER }
    };
    uint64_t h;
    uint8_t s = (sector < 6u) ? sector : 0u;

    h = wah_rng_hash64(seed ^ ((uint64_t)blip_index * 0xD1B54A32D192ED03ULL));
    return kinds[s][(uint8_t)(h % 2u)];
}

const char *radar_blip_kind_name(uint8_t kind)
{
    switch (kind) {
    case WAH_BLIP_CONTACT:
        return "контакт";
    case WAH_BLIP_STALKER:
        return "скрытень";
    case WAH_BLIP_CEILING:
        return "с потолка";
    case WAH_BLIP_SWARM:
        return "рой";
    case WAH_BLIP_RITUAL:
        return "культ";
    case WAH_BLIP_WARP:
        return "варп";
    default:
        return "?";
    }
}

static void radar_finish(wah_game *g, int retreated)
{
    wah_mission *m = &g->mission;

    m->status = retreated ? WAH_MISSION_RETREAT : WAH_MISSION_DONE;
    m->blip_active = 0;
    combat_apply_mission_result(g, retreated);
    if (g->pending_death) {
        g->state = ST_DEATH;
    } else if (g->fighter.pending_rubicon) {
        g->state = ST_RUBICON;
    } else {
        g->state = ST_RESULT;
    }
}

void radar_start(wah_game *g, uint8_t sector, uint8_t equipment, uint8_t duration_min)
{
    wah_mission *m;
    wah_order_modifiers mods;
    int pct;

    if (g == NULL) {
        return;
    }
    if (sector >= 6u) {
        sector = 0u;
    }
    if (equipment >= 3u) {
        equipment = 0u;
    }
    if (duration_min != 5u && duration_min != 15u && duration_min != 45u) {
        duration_min = 5u;
    }
    m = &g->mission;
    memset(m, 0, sizeof(*m));
    events_get_current_modifiers(g, &mods);
    pct = (int)(mods.blip_rate_multiplier * 100.0f + 0.5f);
    if (pct < 50) {
        pct = 50;
    }
    if (pct > 200) {
        pct = 200;
    }
    m->status = WAH_MISSION_ACTIVE;
    m->sector = sector;
    m->equipment = equipment;
    m->duration_min = duration_min;
    m->duration_ms = (uint32_t)duration_min * 60000u;
    m->started_dc = g->fighter.flag_black_rage;
    m->result_applied = 0;
    m->blip_rate_pct = (uint8_t)pct;
    m->fuel_shots = (equipment == 1u) ? 3u : 0u;
    m->seed = wah_rng_next(&g->rng);
    if (m->seed == 0u) {
        m->seed = 1u;
    }
    m->elapsed_ms = 0;
    m->next_blip_index = 0;
    m->next_blip_at_ms = radar_interval_ms(m->seed, 0u, m->blip_rate_pct);
    m->blip_active = 0;
    m->blip_kind = 0;
    m->blip_born_ms = 0;
    m->blip_window_ms = radar_window_ms(sector, equipment);
    m->blips_spawned = 0;
    m->blips_dodged = 0;
    m->blips_missed = 0;
    m->empty_dozors = 0;
    m->ambushes = 0;
    m->ambush_pending = 0;
    m->xp_gained = 0;
    m->req_gained = 0;
    m->finds_gained = 0;

    g->selected_duration_idx = game_duration_index(duration_min);
    g->selected_sector = sector;
    g->selected_equipment = equipment;
    g->state = ST_RADAR;
}

void radar_spawn_blip(wah_game *g)
{
    wah_mission *m;

    if (g == NULL) {
        return;
    }
    m = &g->mission;
    if (m->status != WAH_MISSION_ACTIVE || m->blip_active) {
        return;
    }
    m->blip_kind = radar_sector_blip_kind(m->sector, m->next_blip_index, m->seed);
    m->blip_born_ms = m->elapsed_ms;
    m->blip_window_ms = radar_window_ms(m->sector, m->equipment);
    m->blip_active = 1;
    m->blips_spawned++;
    m->next_blip_index++;
    m->next_blip_at_ms = m->elapsed_ms + radar_interval_ms(m->seed, m->next_blip_index,
                                                            m->blip_rate_pct);
}

int radar_press_dozor(wah_game *g)
{
    wah_mission *m;
    wah_fighter *f;

    if (g == NULL) {
        return -1;
    }
    m = &g->mission;
    if (m->status != WAH_MISSION_ACTIVE) {
        return -1;
    }
    if (m->blip_active) {
        m->blip_active = 0;
        m->blips_dodged++;
        m->xp_gained += 3u;
        m->req_gained += 2;
        f = &g->fighter;
        f->requisition += 2;
        if (f->requisition < 0) {
            f->requisition = 0;
        }
        progression_add_xp(g, 3u);
        if (wah_rng_bounded(&g->rng, 100u) < 12u && f->relic_count < WAH_MAX_RELICS) {
            f->relic_ids[f->relic_count] =
                (uint16_t)(200u + (uint16_t)m->sector * 10u + (f->relic_count % 10u));
            f->relic_count++;
            m->finds_gained = (uint16_t)(m->finds_gained + 1u);
        }
        game_chronicle_add(g, WAH_CHRON_DOZOR, 1, 0);
        return 1;
    }
    m->empty_dozors++;
    game_chronicle_add(g, WAH_CHRON_DOZOR, 0, 0);
    return 0;
}

void radar_resolve_ambush(wah_game *g)
{
    wah_mission *m;
    uint32_t roll;
    int apply = 0;
    uint8_t sev = WAH_SEVERITY_LIGHT;

    if (g == NULL) {
        return;
    }
    m = &g->mission;
    if (m->status != WAH_MISSION_ACTIVE) {
        return;
    }
    roll = wah_rng_bounded(&g->rng, 100u);
    if (g->fighter.curse.thirst > 60u) {
        if (roll < 35u) {
            apply = 1;
            sev = WAH_SEVERITY_LIGHT;
        } else if (roll < 75u) {
            apply = 1;
            sev = WAH_SEVERITY_HEAVY;
        }
    } else {
        if (roll < 50u) {
            apply = 1;
            sev = WAH_SEVERITY_LIGHT;
        } else if (roll < 75u) {
            apply = 1;
            sev = WAH_SEVERITY_HEAVY;
        }
    }
    m->ambushes++;
    m->blips_missed++;
    if (m->ambush_pending < 255u) {
        m->ambush_pending++;
    }
    if (apply) {
        (void)progression_add_injury(g,
                                     (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                                     sev);
    }
}

static void radar_advance_loop(wah_game *g, uint32_t ms)
{
    wah_mission *m = &g->mission;
    uint64_t target64 = (uint64_t)m->elapsed_ms + (uint64_t)ms;
    uint32_t target = (target64 > 0xFFFFFFFFull) ? 0xFFFFFFFFu : (uint32_t)target64;

    while (m->status == WAH_MISSION_ACTIVE) {
        if (m->blip_active) {
            uint64_t expiry = (uint64_t)m->blip_born_ms + (uint64_t)m->blip_window_ms;
            if (expiry <= (uint64_t)m->elapsed_ms) {
                m->blip_active = 0;
                radar_resolve_ambush(g);
                continue;
            }
            if (expiry <= (uint64_t)target) {
                if (expiry >= (uint64_t)m->duration_ms) {
                    m->elapsed_ms = m->duration_ms;
                    radar_finish(g, 0);
                    break;
                }
                m->elapsed_ms = (uint32_t)expiry;
                m->blip_active = 0;
                radar_resolve_ambush(g);
                continue;
            }
            if (target > m->elapsed_ms) {
                m->elapsed_ms = (target > m->duration_ms) ? m->duration_ms : target;
            }
            if (m->elapsed_ms >= m->duration_ms) {
                radar_finish(g, 0);
            }
            break;
        }
        if ((uint64_t)m->next_blip_at_ms < (uint64_t)m->duration_ms &&
            (uint64_t)m->next_blip_at_ms <= (uint64_t)target) {
            if (m->next_blip_at_ms > m->elapsed_ms) {
                m->elapsed_ms = m->next_blip_at_ms;
            }
            if (m->elapsed_ms >= m->duration_ms) {
                radar_finish(g, 0);
                break;
            }
            radar_spawn_blip(g);
            continue;
        }
        if (target > m->elapsed_ms) {
            m->elapsed_ms = (target > m->duration_ms) ? m->duration_ms : target;
        }
        if (m->elapsed_ms >= m->duration_ms) {
            radar_finish(g, 0);
        }
        break;
    }
}

void radar_advance(wah_game *g, uint32_t ms)
{
    if (g == NULL || ms == 0u) {
        return;
    }
    if (g->mission.status != WAH_MISSION_ACTIVE) {
        return;
    }
    radar_advance_loop(g, ms);
}

void radar_retreat(wah_game *g)
{
    wah_fighter *f;

    if (g == NULL || g->mission.status != WAH_MISSION_ACTIVE) {
        return;
    }
    f = &g->fighter;
    f->requisition -= 20;
    if (f->requisition < 0) {
        f->requisition = 0;
    }
    if (wah_rng_bounded(&g->rng, 100u) < 25u) {
        (void)progression_add_injury(g,
                                     (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                                     WAH_SEVERITY_LIGHT);
    }
    radar_finish(g, 1);
}
