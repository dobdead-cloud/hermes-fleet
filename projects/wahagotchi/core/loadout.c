#include "loadout.h"

#include <stdio.h>
#include <string.h>

#include "content.h"

/* T-0085: таблица характеристик оружия (черновик, TZ_V6 §T-0085).
 * урон / очередь / дальность (тайлы) / нагрев за выстрел / задержка после
 * удара ближнего боя (мс). Двуручное — hands = 2. */
static const wah_weapon_def g_weapons[WAH_W_COUNT] = {
    { "shotgun", "ДРОБОВИК", WAH_LSLOT_MAIN, 1u, 16u, 1u, 4u, 6u, 0u },
    { "bolter", "БОЛТЕР", WAH_LSLOT_MAIN, 1u, 22u, 1u, 8u, 9u, 0u },
    { "storm_bolter", "ШТУРМБОЛТЕР", WAH_LSLOT_MAIN, 1u, 18u, 2u, 8u, 5u, 0u },
    { "heavy_bolter", "ТЯЖ. БОЛТЕР", WAH_LSLOT_MAIN, 1u, 26u, 2u, 10u, 20u, 0u }, /* T-0115: heat 11→20 */
    { "flamer", "ОГНЕМЕТ", WAH_LSLOT_MAIN, 1u, 14u, 1u, 4u, 7u, 0u },
    { "missile_launcher", "РАКЕТНИЦА", WAH_LSLOT_MAIN, 2u, 40u, 1u, 12u, 14u, 0u },
    { "assault_cannon", "ШТУРМ-ПУШКА", WAH_LSLOT_MAIN, 2u, 20u, 3u, 9u, 8u, 0u },
    { "heavy_flamer", "ТЯЖ. ОГНЕМЕТ", WAH_LSLOT_MAIN, 2u, 18u, 1u, 5u, 8u, 0u },
    { "bolt_pistol", "БОЛТ-ПИСТОЛЕТ", WAH_LSLOT_PISTOL, 1u, 20u, 1u, 6u, 8u, 0u },
    { "plasma_pistol", "ПЛАЗМО-ПИСТОЛЕТ", WAH_LSLOT_PISTOL, 1u, 26u, 1u, 6u, 12u, 0u },
    { "knife", "НОЖ", WAH_LSLOT_MELEE, 1u, 18u, 1u, 0u, 0u, 300u },
    { "chainsword", "ЦЕПНОЙ МЕЧ", WAH_LSLOT_MELEE, 1u, 24u, 1u, 0u, 0u, 350u },
    { "power_sword", "СИЛОВОЙ МЕЧ", WAH_LSLOT_MELEE, 1u, 30u, 1u, 0u, 0u, 400u },
    { "thunder_hammer", "ГРОМ. МОЛОТ + ЩИТ", WAH_LSLOT_MELEE, 2u, 34u, 1u, 0u, 0u, 500u },
    { "power_fist", "СИЛОВОЙ КУЛАК", WAH_LSLOT_MELEE, 1u, 32u, 1u, 0u, 0u, 450u },
    { "chainfist", "CHAINFIST", WAH_LSLOT_MELEE, 1u, 36u, 1u, 0u, 0u, 500u },
    { "encarmine_glaive", "ГЛЕФА ЭНКАРМИН", WAH_LSLOT_MELEE, 2u, 38u, 1u, 0u, 0u, 420u }
};

/* Пулы оружия по рангу (TZ_V6 §T-0085, таблица; Рота Смерти 7 и Дредноуты
 * 8/9 — допущение, см. reports/T-0085.md). */
static const int8_t g_pool_scout_main[] = { WAH_W_SHOTGUN };
static const int8_t g_pool_scout_pistol[] = { WAH_W_BOLT_PISTOL };
static const int8_t g_pool_scout_melee[] = { WAH_W_KNIFE };

static const int8_t g_pool_dev_main[] = { WAH_W_HEAVY_BOLTER, WAH_W_FLAMER,
                                          WAH_W_MISSILE_LAUNCHER };

static const int8_t g_pool_storm_pistol[] = { WAH_W_BOLT_PISTOL, WAH_W_PLASMA_PISTOL };
static const int8_t g_pool_storm_melee[] = { WAH_W_CHAINSWORD, WAH_W_POWER_SWORD };

static const int8_t g_pool_tactical_main[] = { WAH_W_BOLTER, WAH_W_STORM_BOLTER };
static const int8_t g_pool_tactical_pistol[] = { WAH_W_BOLT_PISTOL };
static const int8_t g_pool_tactical_melee[] = { WAH_W_CHAINSWORD };

static const int8_t g_pool_sergeant_main[] = { WAH_W_STORM_BOLTER };
static const int8_t g_pool_sergeant_pistol[] = { WAH_W_PLASMA_PISTOL };
static const int8_t g_pool_sergeant_melee[] = { WAH_W_POWER_SWORD, WAH_W_THUNDER_HAMMER };

static const int8_t g_pool_term_main[] = { WAH_W_STORM_BOLTER, WAH_W_ASSAULT_CANNON,
                                           WAH_W_HEAVY_FLAMER };
static const int8_t g_pool_term_melee[] = { WAH_W_POWER_FIST, WAH_W_CHAINFIST };

static const int8_t g_pool_guard_melee[] = { WAH_W_ENCARMINE_GLAIVE };

static const int8_t g_pool_dc_main[] = { WAH_W_BOLTER, WAH_W_STORM_BOLTER };
static const int8_t g_pool_dc_pistol[] = { WAH_W_BOLT_PISTOL, WAH_W_PLASMA_PISTOL };
static const int8_t g_pool_dc_melee[] = { WAH_W_CHAINSWORD, WAH_W_POWER_SWORD };

static const int8_t g_pool_dread_main[] = { WAH_W_ASSAULT_CANNON };
static const int8_t g_pool_dread_melee[] = { WAH_W_POWER_FIST };

/* T-0089 (§T-0085b): готовые наборы по рангу — таблица ТЗ (черновик,
 * сверен с пулами ранга). Каждый набор — до 2 стволов: огнестрел + ближний
 * бой; двуручное — один ствол. Слот берётся из самого оружия. */
static const int8_t g_kits[WAH_RANK_COUNT][WAH_LOADOUT_KIT_MAX][WAH_LOADOUT_KIT_WEAPONS] = {
    [WAH_RANK_SCOUT] = {
        { WAH_W_SHOTGUN, WAH_W_KNIFE },
        { WAH_W_BOLT_PISTOL, WAH_W_KNIFE },
    },
    [WAH_RANK_DEVASTATOR] = {
        { WAH_W_HEAVY_BOLTER, WAH_LOADOUT_NONE },
        { WAH_W_FLAMER, WAH_LOADOUT_NONE },
    },
    [WAH_RANK_STORMTROOPER] = {
        { WAH_W_BOLT_PISTOL, WAH_W_CHAINSWORD },
        { WAH_W_PLASMA_PISTOL, WAH_W_POWER_SWORD },
    },
    [WAH_RANK_TACTICAL] = {
        { WAH_W_BOLTER, WAH_W_CHAINSWORD },
        { WAH_W_STORM_BOLTER, WAH_W_CHAINSWORD },
    },
    [WAH_RANK_SERGEANT] = {
        { WAH_W_STORM_BOLTER, WAH_W_POWER_SWORD },
        { WAH_W_THUNDER_HAMMER, WAH_LOADOUT_NONE },
    },
    [WAH_RANK_TERMINATOR] = {
        { WAH_W_STORM_BOLTER, WAH_W_POWER_FIST },
        { WAH_W_ASSAULT_CANNON, WAH_LOADOUT_NONE },
    },
    [WAH_RANK_SANGUINARY_GUARD] = {
        { WAH_W_ENCARMINE_GLAIVE, WAH_LOADOUT_NONE },
        { WAH_LOADOUT_NONE, WAH_LOADOUT_NONE },
    },
    [WAH_RANK_DEATH_COMPANY] = {
        { WAH_W_BOLTER, WAH_W_CHAINSWORD },
        { WAH_W_STORM_BOLTER, WAH_W_POWER_SWORD },
    },
    [WAH_RANK_DREADNOUGHT_FURIOSO] = {
        { WAH_W_ASSAULT_CANNON, WAH_W_POWER_FIST },
        { WAH_LOADOUT_NONE, WAH_LOADOUT_NONE },
    },
    [WAH_RANK_DREADNOUGHT_LIB] = {
        { WAH_W_ASSAULT_CANNON, WAH_W_POWER_FIST },
        { WAH_LOADOUT_NONE, WAH_LOADOUT_NONE },
    },
};

typedef struct {
    const int8_t *ids;
    int count;
} pool_ref;

static pool_ref pool_of(int rank, int slot)
{
    pool_ref r = { NULL, 0 };

    switch (rank) {
    case WAH_RANK_SCOUT:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_scout_main;
            r.count = (int)(sizeof(g_pool_scout_main) / sizeof(g_pool_scout_main[0]));
        } else if (slot == WAH_LSLOT_PISTOL) {
            r.ids = g_pool_scout_pistol;
            r.count = (int)(sizeof(g_pool_scout_pistol) / sizeof(g_pool_scout_pistol[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_scout_melee;
            r.count = (int)(sizeof(g_pool_scout_melee) / sizeof(g_pool_scout_melee[0]));
        }
        break;
    case WAH_RANK_DEVASTATOR:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_dev_main;
            r.count = (int)(sizeof(g_pool_dev_main) / sizeof(g_pool_dev_main[0]));
        }
        break;
    case WAH_RANK_STORMTROOPER:
        if (slot == WAH_LSLOT_PISTOL) {
            r.ids = g_pool_storm_pistol;
            r.count = (int)(sizeof(g_pool_storm_pistol) / sizeof(g_pool_storm_pistol[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_storm_melee;
            r.count = (int)(sizeof(g_pool_storm_melee) / sizeof(g_pool_storm_melee[0]));
        }
        break;
    case WAH_RANK_TACTICAL:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_tactical_main;
            r.count = (int)(sizeof(g_pool_tactical_main) / sizeof(g_pool_tactical_main[0]));
        } else if (slot == WAH_LSLOT_PISTOL) {
            r.ids = g_pool_tactical_pistol;
            r.count = (int)(sizeof(g_pool_tactical_pistol) / sizeof(g_pool_tactical_pistol[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_tactical_melee;
            r.count = (int)(sizeof(g_pool_tactical_melee) / sizeof(g_pool_tactical_melee[0]));
        }
        break;
    case WAH_RANK_SERGEANT:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_sergeant_main;
            r.count = (int)(sizeof(g_pool_sergeant_main) / sizeof(g_pool_sergeant_main[0]));
        } else if (slot == WAH_LSLOT_PISTOL) {
            r.ids = g_pool_sergeant_pistol;
            r.count = (int)(sizeof(g_pool_sergeant_pistol) / sizeof(g_pool_sergeant_pistol[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_sergeant_melee;
            r.count = (int)(sizeof(g_pool_sergeant_melee) / sizeof(g_pool_sergeant_melee[0]));
        }
        break;
    case WAH_RANK_TERMINATOR:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_term_main;
            r.count = (int)(sizeof(g_pool_term_main) / sizeof(g_pool_term_main[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_term_melee;
            r.count = (int)(sizeof(g_pool_term_melee) / sizeof(g_pool_term_melee[0]));
        }
        break;
    case WAH_RANK_SANGUINARY_GUARD:
        if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_guard_melee;
            r.count = (int)(sizeof(g_pool_guard_melee) / sizeof(g_pool_guard_melee[0]));
        }
        break;
    case WAH_RANK_DEATH_COMPANY:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_dc_main;
            r.count = (int)(sizeof(g_pool_dc_main) / sizeof(g_pool_dc_main[0]));
        } else if (slot == WAH_LSLOT_PISTOL) {
            r.ids = g_pool_dc_pistol;
            r.count = (int)(sizeof(g_pool_dc_pistol) / sizeof(g_pool_dc_pistol[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_dc_melee;
            r.count = (int)(sizeof(g_pool_dc_melee) / sizeof(g_pool_dc_melee[0]));
        }
        break;
    case WAH_RANK_DREADNOUGHT_FURIOSO:
    case WAH_RANK_DREADNOUGHT_LIB:
        if (slot == WAH_LSLOT_MAIN) {
            r.ids = g_pool_dread_main;
            r.count = (int)(sizeof(g_pool_dread_main) / sizeof(g_pool_dread_main[0]));
        } else if (slot == WAH_LSLOT_MELEE) {
            r.ids = g_pool_dread_melee;
            r.count = (int)(sizeof(g_pool_dread_melee) / sizeof(g_pool_dread_melee[0]));
        }
        break;
    default:
        break;
    }
    return r;
}

int wah_loadout_weapon_count(void)
{
    return (int)WAH_W_COUNT;
}

const wah_weapon_def *wah_loadout_weapon_at(int idx)
{
    if (idx < 0 || idx >= (int)WAH_W_COUNT) {
        return NULL;
    }
    return &g_weapons[idx];
}

int wah_loadout_weapon_find(const char *id)
{
    int i;

    if (id == NULL) {
        return -1;
    }
    for (i = 0; i < (int)WAH_W_COUNT; i++) {
        if (strcmp(g_weapons[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

int wah_loadout_pool(int rank, int slot, int *out, int max)
{
    pool_ref p;
    int n = 0;
    int i;

    if (slot < 0 || slot >= WAH_LOADOUT_SLOTS || max <= 0) {
        return 0;
    }
    p = pool_of(rank, slot);
    for (i = 0; i < p.count && n < max; i++) {
        if (out != NULL) {
            out[n] = (int)p.ids[i];
        }
        n++;
    }
    return n;
}

int wah_loadout_available(int rank, int wid)
{
    const wah_weapon_def *w = wah_loadout_weapon_at(wid);
    int ids[8];
    int n;
    int i;

    if (w == NULL) {
        return 0;
    }
    n = wah_loadout_pool(rank, (int)w->slot, ids, 8);
    for (i = 0; i < n; i++) {
        if (ids[i] == wid) {
            return 1;
        }
    }
    return 0;
}

int wah_loadout_rank_fixed(int rank)
{
    return (rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
            rank == WAH_RANK_DREADNOUGHT_LIB)
               ? 1
               : 0;
}

int wah_loadout_kit_count(int rank)
{
    if (rank < 0 || rank >= (int)WAH_RANK_COUNT) {
        return 0;
    }
    return (rank == WAH_RANK_SANGUINARY_GUARD ||
            rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
            rank == WAH_RANK_DREADNOUGHT_LIB)
               ? 1
               : WAH_LOADOUT_KIT_MAX;
}

const wah_loadout_kit *wah_loadout_kit_at(int rank, int idx)
{
    static wah_loadout_kit k;

    if (rank < 0 || rank >= (int)WAH_RANK_COUNT || idx < 0 ||
        idx >= wah_loadout_kit_count(rank)) {
        return NULL;
    }
    k.w[0] = g_kits[rank][idx][0];
    k.w[1] = g_kits[rank][idx][1];
    return &k;
}

int wah_loadout_kit_apply(wah_loadout *lo, int kit)
{
    const wah_loadout_kit *k;
    int i;
    int s;

    if (lo == NULL) {
        return 0;
    }
    k = wah_loadout_kit_at((int)lo->rank, kit);
    if (k == NULL) {
        return 0;
    }
    for (s = 0; s < WAH_LOADOUT_SLOTS; s++) {
        lo->w[s] = (int8_t)WAH_LOADOUT_NONE;
    }
    for (i = 0; i < WAH_LOADOUT_KIT_WEAPONS; i++) {
        int id = (int)k->w[i];
        const wah_weapon_def *w;
        if (id < 0) {
            continue;
        }
        w = wah_loadout_weapon_at(id);
        if (w == NULL) {
            return 0;
        }
        lo->w[(int)w->slot] = (int8_t)id;
    }
    lo->kit = (int8_t)kit;
    return 1;
}

void wah_loadout_default(wah_loadout *lo, int rank)
{
    if (lo == NULL) {
        return;
    }
    memset(lo, 0, sizeof(*lo));
    lo->relic = -1;
    lo->rank = (uint8_t)((rank < 0) ? 0 : (rank > 9 ? 9 : rank));
    lo->kit = 0;
    (void)wah_loadout_kit_apply(lo, 0);
}

int wah_loadout_hands_ok(const wah_loadout *lo)
{
    int i;
    int two = 0;

    if (lo == NULL) {
        return 0;
    }
    if (lo->rank <= 9 && wah_loadout_rank_fixed((int)lo->rank)) {
        return 1; /* у Дредноута две руки-орудия */
    }
    for (i = 0; i < WAH_LOADOUT_SLOTS; i++) {
        int id = (int)lo->w[i];
        if (id < 0) {
            continue;
        }
        if (id >= (int)WAH_W_COUNT) {
            return 0;
        }
        if (g_weapons[id].hands >= 2u) {
            two++;
        }
    }
    if (two > 1) {
        return 0;
    }
    if (two == 1) {
        /* Двуручное занимает обе руки — остальные слоты пусты. */
        for (i = 0; i < WAH_LOADOUT_SLOTS; i++) {
            int id = (int)lo->w[i];
            if (id >= 0 && g_weapons[id].hands >= 2u) {
                int j;
                for (j = 0; j < WAH_LOADOUT_SLOTS; j++) {
                    if (j != i && lo->w[j] >= 0) {
                        return 0;
                    }
                }
            }
        }
    }
    return 1;
}

int wah_loadout_equip(wah_loadout *lo, int slot, int wid)
{
    const wah_weapon_def *w;
    int i;

    if (lo == NULL || slot < 0 || slot >= WAH_LOADOUT_SLOTS) {
        return 0;
    }
    if (wah_loadout_rank_fixed((int)lo->rank)) {
        return 0; /* Дредноут — фикс, выбор не меняется */
    }
    if (wid == WAH_LOADOUT_NONE) {
        if (lo->w[slot] < 0) {
            return 0;
        }
        lo->w[slot] = (int8_t)WAH_LOADOUT_NONE;
        return 1;
    }
    if (!wah_loadout_available((int)lo->rank, wid)) {
        return 0;
    }
    w = &g_weapons[wid];
    if ((int)w->slot != slot) {
        return 0;
    }
    if (lo->w[slot] == (int8_t)wid) {
        return 0;
    }
    lo->w[slot] = (int8_t)wid;
    if (w->hands >= 2u) {
        /* Занял обе руки — остальные слоты пусты. */
        for (i = 0; i < WAH_LOADOUT_SLOTS; i++) {
            if (i != slot) {
                lo->w[i] = (int8_t)WAH_LOADOUT_NONE;
            }
        }
    } else {
        /* Одноручное: если в другом слоте двуручное — снимаем его. */
        for (i = 0; i < WAH_LOADOUT_SLOTS; i++) {
            int id = (int)lo->w[i];
            if (i != slot && id >= 0 && id < (int)WAH_W_COUNT &&
                g_weapons[id].hands >= 2u) {
                lo->w[i] = (int8_t)WAH_LOADOUT_NONE;
            }
        }
    }
    return 1;
}

int wah_loadout_cycle(wah_loadout *lo, int slot, int delta)
{
    int ids[8];
    int n;
    int cur = -1;
    int idx = 0;
    int i;
    int step = (delta < 0) ? -1 : 1;

    if (lo == NULL || slot < 0 || slot >= WAH_LOADOUT_SLOTS) {
        return 0;
    }
    if (wah_loadout_rank_fixed((int)lo->rank)) {
        return 0;
    }
    n = wah_loadout_pool((int)lo->rank, slot, ids, 8);
    if (n <= 0) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (ids[i] == (int)lo->w[slot]) {
            cur = i;
            break;
        }
    }
    /* Включая пустой слот как вариант? Нет: цикл по пулу + «пусто» в конце
     * только для слотов, где пул не единственный. Для простоты — по пулу. */
    idx = (cur < 0) ? (step > 0 ? 0 : n - 1) : (cur + step + n) % n;
    return wah_loadout_equip(lo, slot, ids[idx]);
}

int wah_loadout_default_relic(const wah_progress *p)
{
    int best = -1;
    int best_tier = -1;
    int i;

    if (p == NULL) {
        return -1;
    }
    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        if (!wah_relic_has(p, (uint8_t)i)) {
            continue;
        }
        if ((int)wch_relics[i].tier >= best_tier) {
            best_tier = (int)wch_relics[i].tier;
            best = i;
        }
    }
    return best;
}

static int param_of(const wah_content_relic *r, uint8_t key)
{
    int i;

    if (r == NULL || r->params == NULL) {
        return 0;
    }
    for (i = 0; i < (int)r->param_count; i++) {
        if (r->params[i].key == key) {
            return (int)r->params[i].value;
        }
    }
    return 0;
}

void wah_loadout_relic_effect(const wah_progress *p, int relic, wah_relic_effect *out)
{
    const wah_content_relic *r;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (p == NULL || relic < 0 || relic >= (int)WCH_RELICS_COUNT) {
        return;
    }
    if (!wah_relic_has(p, (uint8_t)relic)) {
        return;
    }
    r = &wch_relics[relic];
    out->damage_pct = param_of(r, (uint8_t)WCH_RP_DAMAGE_BONUS_PCT);
    out->crit_pct = param_of(r, (uint8_t)WCH_RP_CRIT_WINDOW_BONUS_PCT);
    out->cooling_pct = param_of(r, (uint8_t)WCH_RP_COOLING_BONUS_PCT);
    out->heat_pct = param_of(r, (uint8_t)WCH_RP_HEAT_GAIN_PCT);
    out->hp_bonus = param_of(r, (uint8_t)WCH_RP_HP_MAX_BONUS);
    out->ar_bonus = param_of(r, (uint8_t)WCH_RP_ARMOR_MAX_BONUS);
    out->hp_pct = param_of(r, (uint8_t)WCH_RP_HP_MAX_PCT);
    out->ar_pct = param_of(r, (uint8_t)WCH_RP_ARMOR_MAX_PCT);
    out->swarm_pct = param_of(r, (uint8_t)WCH_RP_SWARM_DAMAGE_PCT);
    out->armor_taken_pct = param_of(r, (uint8_t)WCH_RP_ARMOR_DAMAGE_TAKEN_PCT);
    out->parry_ar_pct = param_of(r, (uint8_t)WCH_RP_PARRY_AR_RESTORE_PCT);
    out->parry_no_thirst =
        (uint8_t)(param_of(r, (uint8_t)WCH_RP_PARRY_NO_THIRST) != 0 ? 1 : 0);
    out->every3rd_crit_double = (uint8_t)(
        param_of(r, (uint8_t)WCH_RP_EVERY_3RD_CRIT_DOUBLE) != 0 ? 1 : 0);
}

int wah_loadout_relic_mission_params(int relic)
{
    const wah_content_relic *r;
    int i;
    int n = 0;

    if (relic < 0 || relic >= (int)WCH_RELICS_COUNT) {
        return 0;
    }
    r = &wch_relics[relic];
    for (i = 0; i < (int)r->param_count; i++) {
        switch (r->params[i].key) {
        case WCH_RP_DAMAGE_BONUS_PCT:
        case WCH_RP_CRIT_WINDOW_BONUS_PCT:
        case WCH_RP_COOLING_BONUS_PCT:
        case WCH_RP_HEAT_GAIN_PCT:
        case WCH_RP_HP_MAX_BONUS:
        case WCH_RP_ARMOR_MAX_BONUS:
        case WCH_RP_HP_MAX_PCT:
        case WCH_RP_ARMOR_MAX_PCT:
        case WCH_RP_SWARM_DAMAGE_PCT:
        case WCH_RP_ARMOR_DAMAGE_TAKEN_PCT:
        case WCH_RP_PARRY_AR_RESTORE_PCT:
        case WCH_RP_PARRY_NO_THIRST:
        case WCH_RP_EVERY_3RD_CRIT_DOUBLE:
            n++;
            break;
        default:
            break;
        }
    }
    return n;
}

void wah_loadout_effect_text(const wah_relic_effect *re, char *out, size_t cap)
{
    char buf[120];
    size_t n = 0;

    if (out == NULL || cap == 0) {
        return;
    }
    out[0] = '\0';
    if (re == NULL) {
        return;
    }
    buf[0] = '\0';
#define APPEND_FMT(...)                                                        \
    do {                                                                       \
        int w_ = snprintf(buf + n, sizeof(buf) - n, __VA_ARGS__);              \
        if (w_ > 0) {                                                          \
            n += (size_t)w_;                                                   \
            if (n >= sizeof(buf)) {                                            \
                n = sizeof(buf) - 1;                                           \
            }                                                                  \
        }                                                                      \
    } while (0)
    if (re->damage_pct != 0) {
        APPEND_FMT("%s%d%% УРОН", n > 0 ? ", " : "", re->damage_pct);
    }
    if (re->crit_pct != 0) {
        APPEND_FMT("%sОКНО КРИТА +%d%%", n > 0 ? ", " : "", re->crit_pct);
    }
    if (re->cooling_pct != 0) {
        APPEND_FMT("%sОХЛАЖД. +%d%%", n > 0 ? ", " : "", re->cooling_pct);
    }
    if (re->heat_pct != 0) {
        APPEND_FMT("%sНАГРЕВ %d%%", n > 0 ? ", " : "", re->heat_pct);
    }
    if (re->hp_bonus != 0) {
        APPEND_FMT("%sHP +%d", n > 0 ? ", " : "", re->hp_bonus);
    }
    if (re->hp_pct != 0) {
        APPEND_FMT("%sHP +%d%%", n > 0 ? ", " : "", re->hp_pct);
    }
    if (re->ar_bonus != 0) {
        APPEND_FMT("%sБРОНЯ +%d", n > 0 ? ", " : "", re->ar_bonus);
    }
    if (re->ar_pct != 0) {
        APPEND_FMT("%sБРОНЯ +%d%%", n > 0 ? ", " : "", re->ar_pct);
    }
    if (re->armor_taken_pct != 0) {
        APPEND_FMT("%sБРОНЯ %d%%", n > 0 ? ", " : "", re->armor_taken_pct);
    }
    if (re->swarm_pct != 0) {
        APPEND_FMT("%sСТАЯ +%d%%", n > 0 ? ", " : "", re->swarm_pct);
    }
    if (re->parry_ar_pct != 0) {
        APPEND_FMT("%sПАРИР. +%d%% AR", n > 0 ? ", " : "", re->parry_ar_pct);
    }
    if (re->parry_no_thirst) {
        APPEND_FMT("%sПАРИР. БЕЗ ЖАЖДЫ", n > 0 ? ", " : "");
    }
    if (re->every3rd_crit_double) {
        APPEND_FMT("%s3-Й КРИТ X2", n > 0 ? ", " : "");
    }
#undef APPEND_FMT
    if (n == 0) {
        snprintf(buf, sizeof(buf), "ВНЕ МИССИЙ");
    }
    snprintf(out, cap, "%s", buf);
}
