#include "progression.h"

#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "radar.h"

uint32_t wah_progression_xp_bonus_pct(const wah_game *g)
{
    int pct;

    if (g == NULL) {
        return 0u;
    }
    pct = wah_relic_param_sum(&g->progress, WCH_RP_XP_BONUS_PCT);
    if (pct < 0) {
        pct = 0;
    }
    return (uint32_t)pct;
}

int wah_progression_guard_path_open(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    return g->marine.hadBlackRage == 0u;
}

int wah_progression_guard_eligible(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    if (g->marine.hadBlackRage) {
        return 0;
    }
    /* T-0071: достаточно 2 реликвий IV тира, одна из них — «Перо» (guard key). */
    if (wah_relic_count_tier(&g->progress, 4u) < 2u) {
        return 0;
    }
    if (!wah_relic_param_has(&g->progress, WCH_RP_GUARD_KEY)) {
        return 0;
    }
    return 1;
}

void wah_progression_update_rank(wah_game *g)
{
    wah_marine *m;
    uint8_t old_rank;
    uint8_t old_level;
    uint8_t lvl;
    uint8_t cand;

    if (g == NULL) {
        return;
    }
    m = &g->marine;
    if (m->rank >= WAH_RANK_DEATH_COMPANY) {
        return; /* Рота Смерти и Дредноут: ранг и уровень заморожены */
    }
    old_rank = m->rank;
    old_level = m->level;
    lvl = wah_level_for_xp(m->xp);
    if (lvl < 1u) {
        lvl = 1u;
    }
    m->level = lvl;
    /* T-0106: новый уровень (в т.ч. в миссии/вылазке) — HP и AR в полный максимум. */
    if (lvl > old_level) {
        m->hp = wah_max_hp(&g->progress, m);
        m->armor = wah_max_armor(&g->progress, m);
    }
    cand = wah_rank_for_level(lvl);
    if (cand == WAH_RANK_SANGUINARY_GUARD && !wah_progression_guard_eligible(g)) {
        cand = WAH_RANK_TERMINATOR;
    }
    if (cand > m->rank) {
        m->rank = cand;
    }
    if (old_rank == WAH_RANK_SCOUT && m->rank >= WAH_RANK_DEVASTATOR) {
        /* Силовой доспех: полная шкала AR и полный запас. */
        m->armor = wah_max_armor(&g->progress, m);
    }
    if (m->rank != old_rank) {
        game_chronicle_add(g, WAH_CHRON_PROMOTION, (int16_t)m->rank, (int16_t)m->level);
    }
    wah_progression_achievements_sync(g);
}

void wah_progression_add_xp(wah_game *g, uint32_t xp)
{
    uint32_t pool;

    if (g == NULL) {
        return;
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
        g->marine.xp += xp;
        if (g->marine.xp >= WAH_DREAD_LIB_XP) {
            g->marine.rank = WAH_RANK_DREADNOUGHT_LIB;
            g->marine.xp = 0u;
            g->marine.hp = WAH_DREAD_LIB_HP;
            g->marine.armor = WAH_DREAD_LIB_AR;
            g->marine.rage = 50u;
            g->marine.rageFrac = 0u;
            game_chronicle_add(g, WAH_CHRON_PROMOTION, (int16_t)WAH_RANK_DREADNOUGHT_LIB, 0);
        }
        return;
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        return;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        /* T-0072: в Роте Смерти уровни стоят; 10 XP = 1 реквизиция, остаток копится. */
        pool = (uint32_t)g->marine.dcXpRemainder + xp;
        g->progress.requisitionPoints += pool / 10u;
        g->marine.dcXpRemainder = (uint8_t)(pool % 10u);
        return;
    }
    g->marine.xp += xp;
    if (g->marine.xp > WAH_LEVEL_XP_CAP) {
        g->marine.xp = WAH_LEVEL_XP_CAP;
    }
    if (g->marine.rank >= WAH_RANK_DEATH_COMPANY) {
        return; /* повышение уровня/ранга заблокировано */
    }
    wah_progression_update_rank(g);
}

uint32_t wah_progression_award_xp(wah_game *g, uint32_t base)
{
    uint32_t v;
    uint32_t pct;

    if (g == NULL) {
        return 0u;
    }
    v = base * game_xp_mult(g);
    pct = wah_progression_xp_bonus_pct(g);
    if (pct > 0u) {
        v = (v * (100u + pct) + 99u) / 100u;
    } else {
        v = (v * (100u + pct)) / 100u;
    }
    wah_progression_add_xp(g, v);
    return v;
}

int wah_progression_try_dread(wah_game *g)
{
    int chance;
    int roll;
    uint8_t subtype;
    wah_marine *m;

    if (g == NULL) {
        return 0;
    }
    m = &g->marine;
    if (m->rank == WAH_RANK_DEATH_COMPANY ||
        m->rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        return 0;
    }
    chance = 75 + (int)wah_relic_param_sum(&g->progress, WCH_RP_DREAD_SAVE_BONUS_PCT);
    if (wah_relic_param_has(&g->progress, WCH_RP_DREAD_SAVE_GUARANTEE)) {
        chance = 100;
    }
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 100) {
        chance = 100;
    }
    roll = (chance >= 100) ? 0 : (int)wah_rng_bounded(&g->rng, 100u);
    if (roll >= chance) {
        return 0;
    }
    subtype = WAH_RANK_DREADNOUGHT_FURIOSO; /* T-0079: только Фуриозо; Библиарий — через XP */
    m->rank = subtype;
    /* T-0079: саркофаг задаёт свои бары, а не наследует смертные.
     * T-0108: перерождение — сразу полные HP и AR новой формы. */
    m->hp = wah_max_hp(&g->progress, m);
    m->armor = wah_max_armor(&g->progress, m);
    m->thirst = 0u;
    m->thirstFrac = 0u;
    m->xp = 0u; /* T-0079: XP Фуриозо копит заново до 1500 */
    {
        uint32_t mr = wah_min_rage(m->level);
        m->rage = (uint8_t)((mr > 50u) ? mr : 50u);
        m->rageFrac = 0u;
    }
    game_chronicle_add(g, WAH_CHRON_DREAD, (int16_t)subtype, (int16_t)m->rage);
    (void)wah_progression_unlock_trigger(g, WCH_ACH_DREADNOUGHT);
    wah_progression_achievements_sync(g);
    g->pendingBurial = 1u; /* T-0071: экран погребения до сводки */
    return 1;
}

void wah_progression_new_scout(wah_game *g)
{
    uint32_t now;

    if (g == NULL) {
        return;
    }
    now = g->marine.lastUpdateEpoch;
    wah_marine_init_scout(&g->marine, &g->progress, &g->rng);
    g->marine.lastUpdateEpoch = now;
    g->marine.actionEndEpoch = now;
    g->marine.activeActionType = WAH_ACTION_NONE;
    g->newRecruit = 1u;
}

void wah_progression_kill_marine(wah_game *g, uint8_t cause)
{
    uint32_t now;

    if (g == NULL) {
        return;
    }
    now = g->marine.lastUpdateEpoch;
    if (g->memorialCount < (uint8_t)WAH_MEMORIAL_MAX) {
        wah_memorial_entry *e = &g->memorial[g->memorialCount];
        memset(e, 0, sizeof(*e));
        strncpy(e->name, g->marine.name, WAH_NAME_MAX - 1u);
        e->kills = g->marine.killsTotal;
        e->rank = g->marine.rank;
        e->cause = cause;
        e->dcDaysSurvived = g->marine.dcDaysSurvived;
        e->dcSortiesSurvived = g->marine.dcSortiesSurvived;
        g->memorialCount++;
    }
    g->progress.deadMarinesCount++;
    game_chronicle_add(g, WAH_CHRON_DEATH, (int16_t)g->marine.rank, (int16_t)cause);
    g->pendingDeath = 1u;
    g->deathCause = cause;
    wah_progression_new_scout(g);
    g->marine.lastUpdateEpoch = now;
    g->marine.actionEndEpoch = now;
}

int wah_progression_handle_zero_hp(wah_game *g)
{
    uint8_t rank;
    uint8_t band;

    if (g == NULL || g->marine.hp > 0u) {
        return 0;
    }
    rank = g->marine.rank;
    band = (g->marine.rage >= 100u) ? 2u : (g->marine.rage >= 50u) ? 1u : 0u;
    g->deathScreenRank = rank;
    g->deathScreenBand = band;
    if (rank == WAH_RANK_DEATH_COMPANY) {
        wah_progression_kill_marine(g, WAH_DEATH_DEATH_COMPANY);
        return 2;
    }
    if (rank == WAH_RANK_DREADNOUGHT_FURIOSO || rank == WAH_RANK_DREADNOUGHT_LIB) {
        wah_progression_kill_marine(g, WAH_DEATH_DREAD);
        return 2;
    }
    /* Дредноут доступен с любой ступени, включая Скаута (владелец 2026-12-19):
     * базовый шанс спасения 75% (+15% Череп Литониуса, 100% Саркофаг Фуриозо).
     * T-0071: при успехе вылазка сразу завершается (сводка -> Мостик), в бой не возвращаем. */
    if (wah_progression_try_dread(g)) {
        if (g->radar.status == WAH_RADAR_ACTIVE) {
            wah_radar_finish(g, 0u, 0u);
        }
        return 1;
    }
    /* T-0121: «Медальон Апотекария» — шанс эвакуации при 0 HP в бою (радар):
     * боец выживает с 1 HP, вылазка кончается эвакуацией («тяжёлое ранение»).
     * Ролл после Дредноута: сначала шанс саркофага, потом эвакуация. */
    if (g->radar.status == WAH_RADAR_ACTIVE) {
        int evac = wah_relic_chance_sum(&g->progress, WCH_RP_EVAC_CHANCE_PCT);
        if (evac > 0 && wah_rng_bounded(&g->rng, 100u) < (uint32_t)evac) {
            g->marine.hp = 1u;
            wah_radar_finish(g, 1u, 0u);
            return 1;
        }
    }
    if (g->marine.activeActionType == WAH_ACTION_PATROL) {
        wah_progression_kill_marine(g, WAH_DEATH_PATROL);
    } else {
        wah_progression_kill_marine(g, WAH_DEATH_SORTIE);
    }
    return 2;
}

void wah_progression_dc_survived_sortie(wah_game *g)
{
    if (g == NULL || g->marine.rank != WAH_RANK_DEATH_COMPANY) {
        return;
    }
    if (g->marine.dcSortiesSurvived < 65535u) {
        g->marine.dcSortiesSurvived++;
    }
    (void)wah_progression_unlock_trigger(g, WCH_ACH_DEATH_COMPANY_RUNS);
}

static uint8_t tier_open_count(uint8_t level)
{
    if (level >= 15u) {
        return 4u;
    }
    if (level >= 9u) {
        return 3u;
    }
    if (level >= 3u) {
        return 2u;
    }
    return 1u;
}

uint8_t wah_progression_relic_tier_open_level(uint8_t level)
{
    return tier_open_count(level);
}

uint8_t wah_progression_roll_tier(wah_game *g, const uint8_t weights[4])
{
    int total = 0;
    int r;
    int acc = 0;
    int i;

    if (g == NULL || weights == NULL) {
        return 0u;
    }
    for (i = 0; i < 4; i++) {
        total += (int)weights[i];
    }
    if (total <= 0) {
        return 0u;
    }
    r = (int)wah_rng_bounded(&g->rng, (uint32_t)total);
    for (i = 0; i < 4; i++) {
        acc += (int)weights[i];
        if (r < acc) {
            return (uint8_t)(i + 1);
        }
    }
    return 4u;
}

int wah_progression_grant_relic_tier(wah_game *g, uint8_t tier)
{
    uint8_t t;
    uint8_t pool;
    uint8_t pass;
    uint8_t lo;
    uint8_t hi;
    uint8_t i;
    uint8_t count;
    uint8_t pick;
    uint8_t try_tier;

    if (g == NULL) {
        return -1;
    }
    if (tier >= 1u && tier <= 4u) {
        t = tier;
    } else {
        t = 1u;
    }
    /* T-0146: тир 4 падает только в миссиях 11..20 (и Перо с Патриарха),
     * поэтому запасной выбор среди тиров 1..3 не уходит в тир 4. */
    pool = (t == 4u) ? 4u : 3u;
    for (pass = 0u; pass < pool; pass++) {
        uint8_t open = tier_open_count(g->marine.level);
        if (pass == 0u) {
            try_tier = t;
        } else {
            try_tier = (uint8_t)(((t - 1u + pass) % pool) + 1u);
        }
        if (try_tier > open) {
            continue;
        }
        lo = (uint8_t)((try_tier - 1u) * 10u);
        hi = (uint8_t)(lo + 10u);
        count = 0u;
        for (i = lo; i < hi; i++) {
            if (!wah_relic_has(&g->progress, i)) {
                uint8_t w = (try_tier == 4u && i == (uint8_t)WCH_RELIC_FEATHER_IDX) ? 2u : 1u;
                count = (uint8_t)(count + w); /* вес пула (T-0071: Перо ×2) */
            }
        }
        if (count == 0u) {
            continue;
        }
        pick = (uint8_t)wah_rng_bounded(&g->rng, count);
        for (i = lo; i < hi; i++) {
            uint8_t w;
            if (wah_relic_has(&g->progress, i)) {
                continue;
            }
            w = (try_tier == 4u && i == (uint8_t)WCH_RELIC_FEATHER_IDX) ? 2u : 1u;
            if (pick < w) {
                wah_progression_add_relic(g, i);
                return (int)i;
            }
            pick = (uint8_t)(pick - w);
        }
    }
    return -1;
}

void wah_progression_add_relic(wah_game *g, uint8_t idx)
{
    if (g == NULL) {
        return;
    }
    if (!wah_relic_unlock(&g->progress, idx)) {
        return;
    }
    game_chronicle_add(g, WAH_CHRON_RELIC, (int16_t)idx, 0);
    wah_progression_achievements_sync(g);
    if (g->marine.rank <= WAH_RANK_SANGUINARY_GUARD) {
        wah_progression_update_rank(g);
    }
}

int wah_progression_unlock_trigger(wah_game *g, uint8_t ach_trigger)
{
    int unlocked = 0;
    size_t i;

    if (g == NULL) {
        return 0;
    }
    for (i = 0; i < WCH_ACHIEVEMENTS_COUNT; i++) {
        if (wch_achievements[i].trigger == ach_trigger &&
            !wah_achievement_has(&g->progress, (uint8_t)i)) {
            if (wah_achievement_unlock(&g->progress, (uint8_t)i)) {
                unlocked = 1;
            }
        }
    }
    return unlocked;
}

void wah_progression_achievements_sync(wah_game *g)
{
    size_t i;

    if (g == NULL) {
        return;
    }
    for (i = 0; i < WCH_ACHIEVEMENTS_COUNT; i++) {
        const wah_content_achievement *a = &wch_achievements[i];
        int hit = 0;

        switch (a->trigger) {
        case WCH_ACH_KILL_COUNT:
            hit = g->marine.killsTotal >= a->value;
            break;
        case WCH_ACH_RELIC_COUNT:
            hit = wah_relic_count(&g->progress) >= a->value;
            break;
        case WCH_ACH_RANK_REACHED:
            hit = (g->marine.rank <= WAH_RANK_SANGUINARY_GUARD &&
                   (uint16_t)(g->marine.rank + 1u) >= a->value);
            break;
        case WCH_ACH_DREADNOUGHT:
            hit = (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                   g->marine.rank == WAH_RANK_DREADNOUGHT_LIB);
            break;
        case WCH_ACH_RITUAL_ART_COUNT:
            hit = g->progress.ritualArtCount >= a->value;
            break;
        case WCH_ACH_DAY_ORDERS_DONE:
            hit = g->progress.dayOrdersDone >= a->value;
            break;
        default:
            hit = 0;
            break;
        }
        if (hit && !wah_achievement_has(&g->progress, (uint8_t)i)) {
            (void)wah_achievement_unlock(&g->progress, (uint8_t)i);
        }
    }
}
