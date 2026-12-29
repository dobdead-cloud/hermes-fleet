#include "patrol.h"

#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "progression.h"

/* T-0071: базовая нагрузка автономного патруля (1/2/3 ч). */
static const uint8_t PATROL_LOAD_TH[4] = { 0u, 4u, 8u, 12u }; /* T-0117: было 8/15/22 */
static const uint8_t PATROL_LOAD_RG[4] = { 0u, 1u, 2u, 3u };  /* T-0117: было 3/6/10 */
static const uint16_t PATROL_LOAD_AR[4] = { 0u, 12u, 22u, 35u };

static uint32_t lerp_range_u(wah_rng *rng, uint32_t lo_pct, uint32_t hi_pct)
{
    return wah_rng_range(rng, lo_pct, hi_pct);
}

int wah_patrol_hours_allowed(const wah_game *g, uint8_t hours)
{
    uint8_t mask;

    if (g == NULL || hours < 1u || hours > 3u) {
        return 0;
    }
    mask = game_patrol_mask(g);
    return (mask & (uint8_t)(1u << (hours - 1u))) != 0u;
}

int wah_patrol_start(wah_game *g, uint8_t hours, uint32_t nowEpoch)
{
    uint32_t dur;

    if (g == NULL) {
        return -1;
    }
    if (!wah_patrol_hours_allowed(g, hours)) {
        return -1;
    }
    if (g->marine.activeActionType != WAH_ACTION_NONE) {
        return -2;
    }
    dur = game_patrol_duration_sec(g, hours);
    wah_curse_src_reset(g); /* T-0080: копилки источников — с чистого листа на патруль */
    g->marine.activeActionType = WAH_ACTION_PATROL;
    g->marine.actionParam = hours;
    g->marine.lastUpdateEpoch = nowEpoch;
    g->marine.actionEndEpoch = nowEpoch + dur;
    return 0;
}

void wah_patrol_complete_ex(wah_game *g, uint8_t offline)
{
    uint8_t r;
    uint8_t h;
    uint32_t rngv;
    uint32_t kills;
    uint32_t ar_dmg;
    uint32_t hp_dmg;
    uint32_t base_xp;
    uint32_t xp_awarded;
    uint32_t req;
    int relic_idx = -1;
    uint32_t chance_pct;
    uint32_t chance_bp;
    int loot_bonus;
    int dead = 0;
    uint8_t rank_before;
    uint8_t is_dc;

    if (g == NULL) {
        return;
    }
    h = g->marine.actionParam;
    if (h < 1u) {
        h = 1u;
    }
    if (h > 3u) {
        h = 3u;
    }
    r = wah_marine_base_rank(&g->marine);
    rank_before = g->marine.rank;
    is_dc = (rank_before == WAH_RANK_DEATH_COMPANY) ? 1u : 0u;

    /* Фраги: round(h × (1.5 + 0.4 × ранг) × U(0.8; 1.2)) */
    rngv = lerp_range_u(&g->rng, 80u, 120u);
    kills = ((uint32_t)h * (1500u + 400u * (uint32_t)r) * rngv + 50000u) / 100000u;
    /* Урон AR: round(h × 12 × (1 + 0.15 × ранг) × U(0.6; 1.3)) */
    rngv = lerp_range_u(&g->rng, 60u, 130u);
    ar_dmg = ((uint32_t)h * (1200u + 180u * (uint32_t)r) * rngv + 5000u) / 10000u;
    /* Урон HP: round(урон AR × 0.25) */
    hp_dmg = (ar_dmg * 30u + 50u) / 100u; /* T-0078: патруль бьёт по HP сильнее */
    if (is_dc) {
        ar_dmg = (ar_dmg * 130u + 50u) / 100u; /* T-0072: износ AR ×1.3 в Роте */
    }
    /* T-0121: «Компас Варп-навигатора» — −10% урон в патрулях (случайный
     * урон по AR и HP; фиксированный износ снаряжения не режется). */
    {
        int red = wah_relic_param_sum(&g->progress, WCH_RP_PATROL_DAMAGE_REDUCE_PCT);

        if (red < -90) {
            red = -90;
        }
        if (red > 0) {
            red = 0;
        }
        if (red != 0) {
            ar_dmg = (ar_dmg * (uint32_t)(100 + red) + 50u) / 100u;
            hp_dmg = (hp_dmg * (uint32_t)(100 + red) + 50u) / 100u;
        }
    }

    /* T-0097: XP: floor(фраги × (12 + 3 × ранг) × 0.5 + 40 × h) */
    base_xp = kills * (24u + 6u * (uint32_t)r) / 4u + 40u * (uint32_t)h;
    xp_awarded = wah_progression_award_xp(g, base_xp);
    req = kills + 10u * (uint32_t)h;
    g->progress.requisitionPoints += req;
    g->marine.killsTotal += kills;
    g->marine.sortiesDone++;

    /* T-0121: «шанс найти реликвию в патруле» — аддитивный бонус к базе
     * 10/12/15% (Сервочереп +3, Когитатор +8, Кровь +15), итог не выше 75%. */
    loot_bonus = wah_relic_chance_sum(&g->progress, WCH_RP_PATROL_LOOT_BONUS_PCT);
    chance_pct = (h == 1u) ? 10u : (h == 2u) ? 12u : 15u;
    chance_pct += (uint32_t)loot_bonus;
    if (chance_pct > 75u) {
        chance_pct = 75u;
    }
    chance_bp = chance_pct * 100u;
    if (wah_rng_bounded(&g->rng, 10000u) < chance_bp) {
        uint8_t weights[4] = {0u, 0u, 0u, 0u};
        uint8_t tier;
        if (h == 1u) {
            weights[0] = 100u;
        } else if (h == 2u) {
            weights[0] = 60u;
            weights[1] = 40u;
        } else {
            weights[0] = 40u;
            weights[1] = 40u;
            weights[2] = 20u;
        }
        if (weights[2] > 0u) {
            /* T-0150: параметр «вес тира III» (Кровь +15) — только если тир III
             * реально в пуле (часы 3, weights[2] > 0). */
            int16_t t3w = wah_relic_param_sum(&g->progress, WCH_RP_TIER3_LOOT_BONUS_PCT);
            if (t3w > 0) {
                uint16_t w2 = (uint16_t)weights[2] + (uint16_t)t3w;
                weights[2] = (w2 > 255u) ? 255u : (uint8_t)w2;
            }
        }
        tier = wah_progression_roll_tier(g, weights);
        if (tier >= 1u) {
            relic_idx = wah_progression_grant_relic_tier(g, tier);
        }
    }

    /* T-0071: базовая нагрузка патруля: TH/RG, затем износ AR. */
    wah_curse_add_thirst_src(g, (int)PATROL_LOAD_TH[h], WAH_CURSE_SRC_PATROL);
    wah_curse_add_rage_src(g, (int)PATROL_LOAD_RG[h], WAH_CURSE_SRC_PATROL);

    /* Урон AR/HP и смерть */
    {
        int armor_red = wah_relic_param_sum(&g->progress, WCH_RP_ARMOR_DAMAGE_TAKEN_PCT);
        uint32_t ar_eff = ar_dmg;
        if (armor_red < 0) {
            ar_eff = (ar_eff * (uint32_t)(100 + armor_red)) / 100u;
            if (ar_eff == 0u && ar_dmg > 0u) {
                ar_eff = 1u;
            }
        }
        if (ar_eff >= (uint32_t)g->marine.armor) {
            g->marine.armor = 0u;
        } else {
            g->marine.armor = (uint16_t)(g->marine.armor - (uint16_t)ar_eff);
        }
        /* T-0071: фиксированный износ AR патрулём (сверх случайного урона). */
        {
            uint32_t load_ar = PATROL_LOAD_AR[h];
            if (is_dc) {
                load_ar = (load_ar * 130u + 50u) / 100u; /* T-0072: базовый износ ×1.3 */
            }
            if (load_ar >= (uint32_t)g->marine.armor) {
                g->marine.armor = 0u;
            } else {
                g->marine.armor = (uint16_t)(g->marine.armor - (uint16_t)load_ar);
            }
            ar_dmg += load_ar;
        }
        if (hp_dmg >= (uint32_t)g->marine.hp) {
            g->marine.hp = 0u;
        } else {
            g->marine.hp = (uint16_t)(g->marine.hp - (uint16_t)hp_dmg);
        }
    }
    if (g->marine.hp == 0u) {
        int out = wah_progression_handle_zero_hp(g);
        if (out == 2) {
            dead = 1;
        }
    }
    /* T-0072: вампиризм патруля — каждые 10 фрагов +4 HP (не выше 100). */
    if (is_dc && !dead && g->marine.hp > 0u) {
        uint32_t heal = (kills / 10u) * 4u;
        uint32_t nv = (uint32_t)g->marine.hp + heal;
        if (nv > 100u) {
            nv = 100u;
        }
        g->marine.hp = (uint16_t)nv;
    }
    if (!dead && rank_before == WAH_RANK_DEATH_COMPANY &&
        g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        /* T-0072: в Роте Смерти нет лимита 3 выходов; считаем пережитые. */
        wah_progression_dc_survived_sortie(g);
    }
    /* T-0071: завершение патруля — онлайн-событие для RG=100; оффлайн-кап 99. */
    if (!offline) {
        int out = wah_curse_check_rage_online(g);
        if (out == WAH_RAGE_DEATH) {
            dead = 1;
        }
    } /* T-0117: оффлайн-кап RG 99 снят */

    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_PATROL;
    g->report.sector = game_pick_sector(g);
    g->report.evac = 0u;
    g->report.died = dead;
    g->report.duration_h = h;
    g->report.kills = (uint16_t)kills;
    g->report.missed = 0u;
    g->report.ar_dmg = (uint16_t)ar_dmg;
    g->report.hp_dmg = (uint16_t)hp_dmg;
    g->report.xp = xp_awarded;
    g->report.req = req;
    g->report.relic = (int16_t)relic_idx;
    g->marine.activeActionType = WAH_ACTION_RESULT;
    g->marine.actionParam = 0u;
    g->marine.actionEndEpoch = g->marine.lastUpdateEpoch;
    wah_progression_achievements_sync(g);
}

/* T-0131: досрочный отзыв автономного патруля (1–3 ч). Награды — ноль
 * (XP, рекв., фраги, реликвии), штрафы как при эвакуации: TH +5 (источник
 * ЭВАК), RG +3 (как эвакуация), HP = min(текущее, 20% maxHP); таймер
 * остановлен, отчёт — сводка с «ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН». */
int wah_patrol_cancel(wah_game *g)
{
    uint32_t maxhp;
    uint32_t cap;
    uint8_t h;

    if (g == NULL || g->marine.activeActionType != WAH_ACTION_PATROL) {
        return -1;
    }
    h = g->marine.actionParam;
    if (h < 1u) {
        h = 1u;
    }
    if (h > 3u) {
        h = 3u;
    }
    /* Штрафы эвакуации: Жажда +5, Ярость +3 (источник — эвакуация). */
    wah_curse_add_thirst_src(g, WAH_PATROL_CANCEL_TH, WAH_CURSE_SRC_EVAC);
    wah_curse_add_rage_src(g, WAH_PATROL_CANCEL_RG, WAH_CURSE_SRC_EVAC);
    /* Тяжёлое ранение: HP не выше 20% maxHP, не ниже 1. */
    maxhp = (uint32_t)wah_max_hp(&g->progress, &g->marine);
    cap = maxhp * WAH_PATROL_CANCEL_HP_PCT / 100u;
    if (maxhp > 0u && cap < 1u) {
        cap = 1u;
    }
    if ((uint32_t)g->marine.hp > cap) {
        g->marine.hp = (uint16_t)cap;
    }
    /* Сводка: награды обнулены, как при эвакуации. */
    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_PATROL_CANCEL;
    g->report.sector = game_pick_sector(g);
    g->report.evac = 1u;
    g->report.died = 0u;
    g->report.duration_h = h;
    g->report.kills = 0u;
    g->report.missed = 0u;
    g->report.ar_dmg = 0u;
    g->report.hp_dmg = 0u;
    g->report.xp = 0u;
    g->report.req = 0u;
    g->report.relic = -1;
    g->marine.activeActionType = WAH_ACTION_RESULT;
    g->marine.actionParam = 0u;
    g->marine.actionEndEpoch = g->marine.lastUpdateEpoch;
    return 0;
}

void wah_patrol_complete(wah_game *g)
{
    wah_patrol_complete_ex(g, 0u);
}
