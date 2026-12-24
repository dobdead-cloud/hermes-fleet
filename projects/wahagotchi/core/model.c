#include "model.h"

#include <stdio.h>
#include <string.h>

#include "content.h"

const uint32_t wah_level_xp[WAH_LEVEL_MAX] = {
    0u,     150u,   300u,   450u,   650u,   850u,   1050u,  1250u,  1500u,  1750u,
    2050u,  2350u,  2650u,  3000u,  3400u,  3800u,  4250u,  4700u,  5200u,  5700u,
    6250u,  6850u,  7500u,  8200u,  8900u,  9600u,  10400u, 11300u, 12200u, 13200u,
    14200u, 15300u, 16400u, 17600u, 18800u
};

static uint8_t clamp_u8(int v, int lo, int hi)
{
    if (v < lo) {
        return (uint8_t)lo;
    }
    if (v > hi) {
        return (uint8_t)hi;
    }
    return (uint8_t)v;
}

void wah_progress_init(wah_progress *p)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
    p->saveVersion = (uint8_t)WAH_SAVE_VERSION;
    p->lastNameIndex = 0xFFu;
    p->timeScale = 1u;
    p->requisitionPoints = 0u;
}

const char *wah_rank_name(uint8_t rank)
{
    switch (rank) {
    case WAH_RANK_SCOUT:
        return "Скаут";
    case WAH_RANK_DEVASTATOR:
        return "Опустошитель";
    case WAH_RANK_STORMTROOPER:
        return "Штурмовик";
    case WAH_RANK_TACTICAL:
        return "Тактик";
    case WAH_RANK_SERGEANT:
        return "Сержант";
    case WAH_RANK_TERMINATOR:
        return "Терминатор";
    case WAH_RANK_SANGUINARY_GUARD:
        return "Сангвинарная гвардия";
    case WAH_RANK_DEATH_COMPANY:
        return "Рота Смерти";
    case WAH_RANK_DREADNOUGHT_FURIOSO:
        return "Дредноут Фуриозо";
    case WAH_RANK_DREADNOUGHT_LIB:
        return "Библиарий-дредноут";
    default:
        return "?";
    }
}

uint32_t wah_level_xp_for(uint8_t level)
{
    if (level < 1u) {
        level = 1u;
    }
    if (level > (uint8_t)WAH_LEVEL_MAX) {
        level = (uint8_t)WAH_LEVEL_MAX;
    }
    return wah_level_xp[level - 1u];
}

uint8_t wah_level_for_xp(uint32_t xp)
{
    uint8_t i;
    uint8_t lvl = 1u;

    for (i = 1u; i < (uint8_t)WAH_LEVEL_MAX; i++) {
        if (xp >= wah_level_xp[i]) {
            lvl = (uint8_t)(i + 1u);
        } else {
            break;
        }
    }
    return lvl;
}

uint8_t wah_rank_for_level(uint8_t level)
{
    /* T-0097: ранги каждые 5 уровней (1..35). */
    if (level <= 5u) {
        return WAH_RANK_SCOUT;
    }
    if (level <= 10u) {
        return WAH_RANK_DEVASTATOR;
    }
    if (level <= 15u) {
        return WAH_RANK_STORMTROOPER;
    }
    if (level <= 20u) {
        return WAH_RANK_TACTICAL;
    }
    if (level <= 25u) {
        return WAH_RANK_SERGEANT;
    }
    if (level <= 30u) {
        return WAH_RANK_TERMINATOR;
    }
    return WAH_RANK_SANGUINARY_GUARD;
}

uint8_t wah_marine_base_rank(const wah_marine *m)
{
    uint8_t lvl;

    if (m == NULL) {
        return 0u;
    }
    if (m->rank <= WAH_RANK_SANGUINARY_GUARD) {
        return m->rank;
    }
    if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO || m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        return WAH_RANK_SANGUINARY_GUARD;
    }
    lvl = m->level;
    if (lvl < 1u) {
        lvl = 1u;
    }
    return wah_rank_for_level(lvl);
}

uint32_t wah_min_rage(uint8_t level)
{
    /* T-0117: пол Ярости (уровень−1)·2 отменён — Ярость не уменьшается ничем. */
    (void)level;
    return 0u;
}

uint16_t wah_max_hp(const wah_progress *p, const wah_marine *m)
{
    int base = 100;
    int flat;
    int pct;
    int v;

    if (m != NULL) {
        if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
            return WAH_DREAD_FUR_HP;
        }
        if (m->rank == WAH_RANK_DREADNOUGHT_LIB) {
            return WAH_DREAD_LIB_HP;
        }
        /* T-0106: рост с уровнем — 100 + 2·(уровень−1); 35 ур. → 168. */
        if (m->level > 1u) {
            base += 2 * ((int)m->level - 1);
        }
    }
    if (p == NULL) {
        return (uint16_t)base;
    }
    flat = wah_relic_param_sum(p, WCH_RP_HP_MAX_BONUS);
    pct = wah_relic_param_sum(p, WCH_RP_HP_MAX_PCT);
    v = base + flat;
    if (pct > 0) {
        v = (v * (100 + pct) + 99) / 100;
    } else if (pct < 0) {
        v = v * (100 + pct) / 100;
    }
    if (v < 1) {
        v = 1;
    }
    if (v > 500) {
        v = 500;
    }
    return (uint16_t)v;
}

uint16_t wah_max_armor(const wah_progress *p, const wah_marine *m)
{
    int base;
    int flat = 0;
    int pct = 0;
    int v;

    if (m != NULL) {
        if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
            return WAH_DREAD_FUR_AR;
        }
        if (m->rank == WAH_RANK_DREADNOUGHT_LIB) {
            return WAH_DREAD_LIB_AR;
        }
    }
    base = 100;
    if (m != NULL && m->rank == WAH_RANK_SCOUT) {
        base = 40;
    }
    /* T-0106: рост с уровнем — +2 за уровень (скаут: 40 + 2·(уровень−1)). */
    if (m != NULL && m->level > 1u) {
        base += 2 * ((int)m->level - 1);
    }
    if (p != NULL) {
        flat = wah_relic_param_sum(p, WCH_RP_ARMOR_MAX_BONUS);
        pct = wah_relic_param_sum(p, WCH_RP_ARMOR_MAX_PCT);
    }
    v = base + flat;
    if (pct > 0) {
        v = (v * (100 + pct) + 99) / 100;
    } else if (pct < 0) {
        v = v * (100 + pct) / 100;
    }
    if (v < 1) {
        v = 1;
    }
    if (v > 500) {
        v = 500;
    }
    return (uint16_t)v;
}

int wah_relic_has(const wah_progress *p, uint8_t idx)
{
    if (p == NULL || idx >= (uint8_t)WAH_RELICS_MAX) {
        return 0;
    }
    return (p->relicsUnlocked[idx / 8u] & (uint8_t)(1u << (idx % 8u))) != 0u;
}

int wah_relic_unlock(wah_progress *p, uint8_t idx)
{
    if (p == NULL || idx >= (uint8_t)WAH_RELICS_MAX) {
        return 0;
    }
    if (wah_relic_has(p, idx)) {
        return 0;
    }
    p->relicsUnlocked[idx / 8u] |= (uint8_t)(1u << (idx % 8u));
    return 1;
}

uint8_t wah_relic_count(const wah_progress *p)
{
    uint8_t i;
    uint8_t n = 0u;

    for (i = 0u; i < (uint8_t)WAH_RELICS_MAX; i++) {
        if (wah_relic_has(p, i)) {
            n++;
        }
    }
    return n;
}

uint8_t wah_relic_count_tier(const wah_progress *p, uint8_t tier)
{
    uint8_t i;
    uint8_t lo;
    uint8_t hi;
    uint8_t n = 0u;

    if (tier < 1u || tier > 4u) {
        return 0u;
    }
    lo = (uint8_t)((tier - 1u) * 10u);
    hi = (uint8_t)(lo + 10u);
    for (i = lo; i < hi; i++) {
        if (wah_relic_has(p, i)) {
            n++;
        }
    }
    return n;
}

int16_t wah_relic_param_sum(const wah_progress *p, uint8_t key)
{
    int sum = 0;
    uint8_t i;
    uint8_t j;

    if (p == NULL) {
        return 0;
    }
    for (i = 0u; i < (uint8_t)WCH_RELICS_COUNT; i++) {
        if (!wah_relic_has(p, i)) {
            continue;
        }
        for (j = 0u; j < wch_relics[i].param_count; j++) {
            if (wch_relics[i].params[j].key == key) {
                sum += wch_relics[i].params[j].value;
            }
        }
    }
    if (sum > 30000) {
        sum = 30000;
    }
    if (sum < -30000) {
        sum = -30000;
    }
    return (int16_t)sum;
}

int wah_relic_param_has(const wah_progress *p, uint8_t key)
{
    int16_t v = wah_relic_param_sum(p, key);
    return v != 0;
}

/* T-0121: шансы от реликвий складываются, потолок 75%. */
int wah_relic_chance_cap(int sum)
{
    if (sum < 0) {
        return 0;
    }
    if (sum > WAH_RELIC_CHANCE_CAP) {
        return WAH_RELIC_CHANCE_CAP;
    }
    return sum;
}

int wah_relic_chance_sum(const wah_progress *p, uint8_t key)
{
    return wah_relic_chance_cap((int)wah_relic_param_sum(p, key));
}

/* T-0118: сводка баффов от реликвий — агрегат по всем носимым (открытым).
 * Порядок строк: сначала ключевые боевые параметры, флаги — в конце.
 * T-0121: таблица под реликвии v2 (боевые, шансы, таймеры, флаги);
 * kind 3 — снижение (печатается «−N» без знака плюс). */
typedef struct {
    uint8_t key;
    uint8_t kind; /* 0 — целое, 1 — процент, 2 — флаг (без числа), 3 — снижение */
    const char *label;
} wah_relic_sum_row;

static const wah_relic_sum_row g_relic_sum_rows[] = {
    { WCH_RP_HP_MAX_BONUS, 0, "МАКС HP" },
    { WCH_RP_HP_MAX_PCT, 1, "МАКС HP" },
    { WCH_RP_ARMOR_MAX_BONUS, 0, "МАКС AR" },
    { WCH_RP_ARMOR_MAX_PCT, 1, "МАКС AR" },
    { WCH_RP_DAMAGE_BONUS_PCT, 1, "УРОН" },
    { WCH_RP_XP_BONUS_PCT, 1, "ПОЛУЧАЕМЫЙ XP" },
    { WCH_RP_CRIT_WINDOW_BONUS_PCT, 1, "ОКНО КРИТА" },
    { WCH_RP_COOLING_BONUS_PCT, 1, "ОХЛАЖДЕНИЕ" },
    { WCH_RP_HEAT_GAIN_PCT, 1, "НАГРЕВ ОРУЖИЯ" },
    { WCH_RP_PARRY_WINDOW_PCT, 1, "ОКНО ПАРИРОВАНИЯ" },
    { WCH_RP_MELEE_BLOCK_PCT, 1, "БЛОК УДАРА ГЕНОКРАДА" },
    { WCH_RP_EVAC_CHANCE_PCT, 1, "ЭВАКУАЦИЯ ПРИ 0 HP" },
    { WCH_RP_TIMER_HEAL_PCT, 1, "ВРЕМЯ ЛЕЧЕНИЯ" },
    { WCH_RP_TIMER_REPAIR_PCT, 1, "ВРЕМЯ РЕМОНТА" },
    { WCH_RP_TIMER_PRAYER_PCT, 1, "ВРЕМЯ МОЛИТВЫ" },
    { WCH_RP_INSTANT_FINISH_PCT, 1, "МГНОВЕННО: РИТУАЛ" },
    { WCH_RP_PRAYER_RAGE_EXTRA, 3, "МОЛИТВА: ДОП. ЯРОСТЬ" },
    { WCH_RP_DAY_ORDER_REWARD_PCT, 1, "НАГРАДА ПРИКАЗА" },
    { WCH_RP_PATROL_LOOT_BONUS_PCT, 1, "РЕЛИКВИЯ В ПАТРУЛЕ" },
    { WCH_RP_RELIC_FIND_MISSION_PCT, 1, "РЕЛИКВИЯ В МИССИЯХ" },
    { WCH_RP_TIER4_LOOT_BONUS_PCT, 1, "ДРОП ТИРА IV" },
    { WCH_RP_PATROL_DURATION_PCT, 1, "ДЛИТЕЛЬНОСТЬ ПАТРУЛЯ" },
    { WCH_RP_PATROL_DAMAGE_REDUCE_PCT, 1, "УРОН В ПАТРУЛЕ" },
    { WCH_RP_PASSIVE_THIRST_PCT, 1, "ПАССИВНАЯ ЖАЖДА" },
    { WCH_RP_POST_BATTLE_THIRST_PCT, 1, "ЖАЖДА ПОСЛЕ БОЯ" },
    { WCH_RP_PASSIVE_RAGE_PCT, 1, "ПАССИВНАЯ ЯРОСТЬ" },
    { WCH_RP_COMBAT_RAGE_GROWTH_PCT, 1, "РОСТ ЯРОСТИ В БОЮ" },
    { WCH_RP_ARMOR_DAMAGE_TAKEN_PCT, 1, "ВХОДЯЩИЙ УРОН ПО AR" },
    { WCH_RP_FALL_RESIST_BONUS_PCT, 1, "РЕЗИСТ СРЫВУ" },
    { WCH_RP_DREAD_SAVE_BONUS_PCT, 1, "СПАСЕНИЕ В ДРЕДНОУТА" },
    { WCH_RP_AUSPEX_COOLDOWN_PCT, 1, "ПЕРЕЗАРЯДКА АУСПЕКС" },
    { WCH_RP_BEAM_SPEED_PCT, 1, "СКОРОСТЬ ЛУЧА РАДАРА" },
    { WCH_RP_BLIP_FADE_PCT, 1, "УГАСАНИЕ БЛИПОВ" },
    { WCH_RP_CENTER_AUTOKILL_SINGLE, 2, "АВТОКАЗНЬ ОДИНОЧНЫХ" },
    { WCH_RP_MISS_NO_RAGE, 2, "ПРОМАХ БЕЗ ЯРОСТИ" },
    { WCH_RP_DREAD_SAVE_GUARANTEE, 2, "СПАСЕНИЕ В ДРЕДНОУТА 100%" },
    { WCH_RP_GUARD_KEY, 2, "КЛЮЧ ГВАРДИИ (ПЕРО)" },
    { WCH_RP_DIM_NO_MISS, 2, "ИДЕАЛЬНЫЙ ПРИЦЕЛ (ТУСКЛАЯ 100%)" },
    { WCH_RP_COMBAT_RAGE_ALL_PCT, 1, "ЯРОСТЬ В БОЮ (ВСЯ)" },
    { WCH_RP_JAM_CLEAR_SINGLE, 2, "СБРОС КЛИНА 1 НАЖАТИЕМ" }
};

void wah_relic_summary_build(const wah_progress *p, wah_relic_summary *out)
{
    size_t i;
    uint8_t n = 0u;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (p == NULL) {
        return;
    }
    out->relic_count = wah_relic_count(p);
    for (i = 0u; i < sizeof(g_relic_sum_rows) / sizeof(g_relic_sum_rows[0]); i++) {
        const wah_relic_sum_row *row = &g_relic_sum_rows[i];
        int16_t v = wah_relic_param_sum(p, row->key);

        if (v == 0) {
            continue;
        }
        if (n >= (uint8_t)WAH_RELIC_SUMMARY_MAX) {
            break;
        }
        if (row->kind == 2u) {
            snprintf(out->lines[n], WAH_RELIC_SUMMARY_LINE, "%s", row->label);
        } else if (row->kind == 1u) {
            snprintf(out->lines[n], WAH_RELIC_SUMMARY_LINE, "%s %+d%%", row->label, (int)v);
        } else if (row->kind == 3u) {
            int av = (int)v < 0 ? -(int)v : (int)v;
            snprintf(out->lines[n], WAH_RELIC_SUMMARY_LINE, "%s −%d", row->label, av);
        } else {
            snprintf(out->lines[n], WAH_RELIC_SUMMARY_LINE, "%s %+d", row->label, (int)v);
        }
        n++;
    }
    out->line_count = n;
}

int wah_achievement_has(const wah_progress *p, uint8_t idx)
{
    if (p == NULL || idx >= (uint8_t)WAH_ACHIEVEMENTS_MAX) {
        return 0;
    }
    return (p->achievementsUnlocked & (uint16_t)(1u << idx)) != 0u;
}

int wah_achievement_unlock(wah_progress *p, uint8_t idx)
{
    if (p == NULL || idx >= (uint8_t)WAH_ACHIEVEMENTS_MAX) {
        return 0;
    }
    if (wah_achievement_has(p, idx)) {
        return 0;
    }
    p->achievementsUnlocked |= (uint16_t)(1u << idx);
    return 1;
}

void wah_marine_new_name(char out[WAH_NAME_MAX], wah_progress *p, wah_rng *rng)
{
    uint8_t idx;

    if (out == NULL) {
        return;
    }
    if (rng == NULL) {
        idx = 0u;
    } else {
        idx = (uint8_t)wah_rng_bounded(rng, WCH_NAMES_COUNT);
        if (p != NULL && p->lastNameIndex < WCH_NAMES_COUNT && WCH_NAMES_COUNT > 1u &&
            idx == p->lastNameIndex) {
            idx = (uint8_t)((idx + 1u + wah_rng_bounded(rng, WCH_NAMES_COUNT - 1u)) %
                            WCH_NAMES_COUNT);
            if (idx == p->lastNameIndex) {
                idx = (uint8_t)((idx + 1u) % WCH_NAMES_COUNT);
            }
        }
    }
    if (p != NULL) {
        p->lastNameIndex = idx;
    }
    snprintf(out, WAH_NAME_MAX, "%s%s", WCH_NAME_PREFIX, wch_names[idx]);
}

void wah_marine_init_scout(wah_marine *m, wah_progress *p, wah_rng *rng)
{
    if (m == NULL) {
        return;
    }
    memset(m, 0, sizeof(*m));
    m->rank = WAH_RANK_SCOUT;
    m->level = 1u;
    m->xp = 0u;
    m->thirst = 15u;
    m->rage = 0u;
    m->activeActionType = WAH_ACTION_NONE;
    if (p != NULL) {
        p->saveVersion = (uint8_t)WAH_SAVE_VERSION;
    }
    wah_marine_new_name(m->name, p, rng);
    m->hp = wah_max_hp(p, m);
    m->armor = wah_max_armor(p, m);
}

void wah_marine_clamp(wah_marine *m, const wah_progress *p)
{
    uint16_t mx;
    uint32_t floor_rage;

    if (m == NULL) {
        return;
    }
    m->name[WAH_NAME_MAX - 1] = '\0';
    if (m->rank >= WAH_RANK_COUNT) {
        m->rank = WAH_RANK_SCOUT;
    }
    m->level = clamp_u8((int)m->level, 1, WAH_LEVEL_MAX);
    if (m->xp > WAH_LEVEL_XP_CAP) {
        m->xp = WAH_LEVEL_XP_CAP;
    }
    mx = wah_max_hp(p, m);
    if (mx < 1u) {
        mx = 1u;
    }
    if (m->hp > mx) {
        m->hp = mx;
    }
    mx = wah_max_armor(p, m);
    if (mx < 1u) {
        mx = 1u;
    }
    if (m->armor > mx) {
        m->armor = mx;
    }
    m->thirst = clamp_u8((int)m->thirst, 0, 100);
    floor_rage = wah_min_rage(m->level); /* T-0117: всегда 0, пол отменён */
    m->rage = clamp_u8((int)m->rage, (int)floor_rage, 100);
    if (m->rank == WAH_RANK_DEATH_COMPANY) {
        m->rage = 100u;
        m->rageFrac = 0u;
    }
    m->thirstFrac = clamp_u8((int)m->thirstFrac, 0, 99);
    m->rageFrac = clamp_u8((int)m->rageFrac, 0, 99);
    if (m->activeActionType > WAH_ACTION_RESULT) {
        m->activeActionType = WAH_ACTION_NONE;
    }
}
