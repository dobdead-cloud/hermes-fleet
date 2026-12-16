#include "combat.h"

#include <string.h>

#include "curse.h"
#include "game.h"
#include "progression.h"

static const char *const WAH_SECTORS[6] = {
    "Реакторный",
    "Ксено-улей",
    "Древний собор-храм",
    "Затопленный трюм",
    "Капитанский мостик",
    "Варп-разлом"
};

static const uint8_t WAH_SECTOR_DANGER[6] = { 1, 2, 1, 1, 2, 2 };
static const float WAH_SECTOR_INJURY[6] = { 1.00f, 1.10f, 1.00f, 1.00f, 1.35f, 1.15f };

static const char *const WAH_EQUIPMENT[3] = {
    "Штурмболтер и силовой кулак",
    "Тяжёлый огнемёт",
    "Громовой молот и буря щита"
};

static const uint8_t WAH_EQUIP_ARMOR[3] = { 45, 40, 80 };
static const uint8_t WAH_EQUIP_MOBILITY[3] = { 55, 45, 25 };
static const uint8_t WAH_EQUIP_MELEE[3] = { 50, 25, 85 };
static const uint8_t WAH_EQUIP_RANGED[3] = { 55, 80, 20 };
static const uint8_t WAH_EQUIP_BLOCK[3] = { 0, 0, 70 };

const char *combat_sector_name(uint8_t sector)
{
    if (sector >= 6) {
        return "?";
    }
    return WAH_SECTORS[sector];
}

const char *combat_equipment_name(uint8_t equipment)
{
    if (equipment >= 3) {
        return "?";
    }
    return WAH_EQUIPMENT[equipment];
}

uint8_t combat_sector_danger(uint8_t sector)
{
    if (sector >= 6) {
        return 1;
    }
    return WAH_SECTOR_DANGER[sector];
}

const char *combat_boss_name(uint8_t boss_id)
{
    if (boss_id == 0) {
        return "Магус культа";
    }
    return "Патриарх";
}

void combat_apply_mission_result(wah_game *g, int retreated)
{
    wah_fighter *f;
    wah_mission *m;
    wah_order_modifiers mods;
    uint32_t gained_xp = 0;
    int32_t gained_req = 0;
    uint16_t found = 0;

    if (g == NULL) {
        return;
    }
    m = &g->mission;
    if (m->result_applied || m->status == WAH_MISSION_NONE) {
        return;
    }
    m->result_applied = 1;
    f = &g->fighter;
    f->missions++;
    events_get_current_modifiers(g, &mods);

    if (!retreated && m->status != WAH_MISSION_RETREAT) {
        uint8_t sector = (m->sector < 6) ? m->sector : 0;
        uint8_t equip = (m->equipment < 3) ? m->equipment : 0;
        int factor = (int)m->duration_min / 5;
        int danger = (int)WAH_SECTOR_DANGER[sector];
        float xp_f;
        float req_f;
        float chance;
        uint32_t kills;
        int loot_chance;

        if (factor < 1) {
            factor = 1;
        }
        xp_f = (float)(6 * factor * danger);
        xp_f *= 1.0f + ((float)WAH_EQUIP_MELEE[equip] - 50.0f) / 250.0f;
        xp_f *= 1.0f + ((float)WAH_EQUIP_RANGED[equip] - 50.0f) / 250.0f;
        xp_f *= mods.xp_multiplier;
        if (f->dreadnought != WAH_DREAD_NONE) {
            xp_f *= 1.15f;
        }
        if (f->care.energy < 20u) {
            xp_f *= 0.85f; /* усталость */
        }
        if (xp_f < 0.0f) {
            xp_f = 0.0f;
        }
        req_f = (float)(5 * factor * danger) * mods.requisition_multiplier;
        if (req_f < 0.0f) {
            req_f = 0.0f;
        }
        gained_xp = (uint32_t)(xp_f + 0.5f);
        gained_req = (int32_t)(req_f + 0.5f);

        chance = (float)(4 + factor) * WAH_SECTOR_INJURY[sector] *
                 mods.injury_risk_multiplier;
        chance *= 1.0f - (float)(WAH_EQUIP_ARMOR[equip] + WAH_EQUIP_MOBILITY[equip]) / 500.0f;
        if (f->care.equipment < 30u) {
            chance *= 1.25f; /* изношенное снаряжение */
        }
        if (chance < 0.0f) {
            chance = 0.0f;
        }
        if (chance > 95.0f) {
            chance = 95.0f;
        }
        if (wah_rng_bounded(&g->rng, 100u) < (uint32_t)(chance + 0.5f)) {
            uint8_t sev = (wah_rng_bounded(&g->rng, 100u) < 30u) ? WAH_SEVERITY_HEAVY
                                                                   : WAH_SEVERITY_LIGHT;
            (void)progression_add_injury(g,
                                         (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                                         sev);
        }

        kills = (uint32_t)factor * (1u + wah_rng_bounded(&g->rng, 2u));
        if (f->flag_black_rage) {
            kills += (uint32_t)factor;
        }
        f->kills += kills;

        loot_chance = 20 + (int)(mods.loot_chance_delta * 100.0f) + danger * 5;
        if (loot_chance < 5) {
            loot_chance = 5;
        }
        if (loot_chance > 90) {
            loot_chance = 90;
        }
        if (wah_rng_bounded(&g->rng, 100u) < (uint32_t)loot_chance &&
            f->relic_count < WAH_MAX_RELICS) {
            f->relic_ids[f->relic_count] =
                (uint16_t)(100u + (uint16_t)sector * 10u + (f->relic_count % 10u));
            f->relic_count++;
            found = 1;
        }

        curse_after_combat(g, factor);
        progression_add_xp(g, gained_xp);
        f->requisition += gained_req;
        if (f->requisition < 0) {
            f->requisition = 0;
        }
        m->xp_gained += gained_xp;
        m->req_gained += gained_req;
        m->finds_gained = (uint16_t)(m->finds_gained + found);
        game_chronicle_add(g, WAH_CHRON_MISSION, (int16_t)gained_xp, (int16_t)gained_req);
    } else {
        game_chronicle_add(g, WAH_CHRON_MISSION, 0, 0);
    }

    if (m->started_dc) {
        (void)curse_mission_finished(g);
    }
}

void combat_boss_fight(wah_game *g, uint8_t boss_id, wah_boss_result *out)
{
    wah_fighter *f;
    int boss_hp;
    int boss_dmg_base;
    int integrity;
    int win = 0;
    int turns = 0;
    int i;
    uint32_t total_damage = 0;
    uint8_t equip;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (g == NULL) {
        return;
    }
    if (boss_id > 1) {
        boss_id = 1;
    }
    out->boss_id = boss_id;
    if (g->state != ST_BOSS) {
        g->state = ST_BOSS;
    }
    f = &g->fighter;
    equip = (g->selected_equipment < 3) ? g->selected_equipment : 0;
    boss_hp = (boss_id == 0) ? 60 : 100;
    boss_dmg_base = (boss_id == 0) ? 8 : 11;
    integrity = 50 + (int)f->stats.endurance + (int)WAH_EQUIP_ARMOR[equip] / 5 +
                (int)WAH_EQUIP_BLOCK[equip] / 10;

    for (i = 1; i <= 10; i++) {
        int dmg;
        int bd;

        turns = i;
        dmg = 6 + (int)(f->stats.strength / 12u) + (int)wah_rng_bounded(&g->rng, 4u);
        if (f->flag_black_rage) {
            dmg = dmg * 3 / 2;
        }
        if (i < 5 && dmg >= boss_hp) {
            dmg = boss_hp - 1; /* бой 5–10 ходов */
        }
        if (dmg < 1) {
            dmg = 1;
        }
        boss_hp -= dmg;
        total_damage += (uint32_t)dmg;
        if (boss_hp <= 0) {
            win = 1;
            break;
        }
        bd = boss_dmg_base + (int)wah_rng_bounded(&g->rng, 4u);
        bd = bd * (100 - (int)WAH_EQUIP_BLOCK[equip] / 4) / 100;
        if (bd < 1) {
            bd = 1;
        }
        integrity -= bd;
        if (integrity <= 0) {
            win = 0;
            break;
        }
    }
    if (turns < 5) {
        turns = 5;
    }
    if (turns > 10) {
        turns = 10;
    }
    out->turns = (uint8_t)turns;
    out->damage_dealt = (uint16_t)total_damage;
    out->win = (uint8_t)(win ? 1 : 0);

    if (win) {
        uint32_t xp = (boss_id == 0) ? 80u : 180u;
        int32_t req = (boss_id == 0) ? 100 : 220;
        progression_add_xp(g, xp);
        f->requisition += req;
        game_chronicle_add(g, WAH_CHRON_MISSION, (int16_t)xp, (int16_t)req);
        g->state = ST_RESULT;
    } else {
        int roll = (int)wah_rng_bounded(&g->rng, 100u) + (int)(f->stats.will / 2u);
        if (roll < 55) {
            out->died = 1;
            progression_die(g, WAH_DEATH_CAUSE_BOSS);
        } else {
            out->heavy_injury = 1;
            (void)progression_add_injury(g,
                                         (uint8_t)wah_rng_bounded(&g->rng, WAH_INJURY_KIND_COUNT),
                                         WAH_SEVERITY_HEAVY);
            f->pending_rubicon = 1;
            g->state = ST_RUBICON;
        }
    }
}
