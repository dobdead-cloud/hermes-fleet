#include "combat.h"

#include <string.h>

#include "content.h"
#include "curse.h"
#include "game.h"
#include "loadout.h"
#include "progression.h"
#include "radar.h"

static const wah_weapon g_weapons[WAH_RANKS_COUNT] = {
    { 20u, 1u, 8u, 12u, 225u, 3u }, /* Скаут: болт-пистолет + нож */
    { 20u, 2u, 14u, 8u, 250u, 3u }, /* Опустошитель: тяжёлое оружие, очередь 2 */
    { 22u, 1u, 8u, 11u, 260u, 3u }, /* Штурмовик: цепной меч + пистолет */
    { 22u, 1u, 9u, 10u, 350u, 3u }, /* Тактик: болтер */
    { 24u, 1u, 10u, 10u, 280u, 3u }, /* Сержант: штурмболтер + силовой меч */
    { 30u, 1u, 12u, 6u, 240u, 5u }, /* Терминатор */
    { 28u, 1u, 8u, 12u, 300u, 3u }  /* Сангвинарная гвардия: глефа Энкармин */
};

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

static uint8_t base_rank(const wah_game *g)
{
    uint8_t r = wah_marine_base_rank(&g->marine);
    if (r > (uint8_t)WAH_RANK_SANGUINARY_GUARD) {
        r = (uint8_t)WAH_RANK_SANGUINARY_GUARD;
    }
    return r;
}

const wah_weapon *wah_combat_weapon(uint8_t rank)
{
    if (rank > (uint8_t)WAH_RANK_SANGUINARY_GUARD) {
        rank = (uint8_t)WAH_RANK_SANGUINARY_GUARD;
    }
    return &g_weapons[rank];
}

uint8_t wah_combat_jam_clear(const wah_game *g)
{
    if (g == NULL) {
        return 3u;
    }
    return g_weapons[base_rank(g)].jam_clear;
}

/* T-0104: магазин по стволу (TZ_V7 §T-0104; «из СБОРа»). В каталоге T-0085
 * оружия «мелта» нет — её 8 патронов некуда вешать; дробовик/ракетница взяты
 * по 8, огнемёт 20, тяж. огнемёт 40, штурм-пушка 60 (как тяжёлый болтер).
 * Ближний бой и «ствола нет» — 0 (стрелять нечем, melee-only). */
uint16_t wah_combat_ammo_max(int weapon_id)
{
    switch (weapon_id) {
    case WAH_W_BOLTER:
        return 30u;
    case WAH_W_STORM_BOLTER:
        return 40u;
    case WAH_W_HEAVY_BOLTER:
        return 60u;
    case WAH_W_PLASMA_PISTOL:
        return 20u; /* «плазма 20» */
    case WAH_W_BOLT_PISTOL:
        return 12u; /* «пистолет 12» */
    case WAH_W_SHOTGUN:
        return 8u;
    case WAH_W_FLAMER:
        return 20u;
    case WAH_W_HEAVY_FLAMER:
        return 40u;
    case WAH_W_MISSILE_LAUNCHER:
        return 8u;
    case WAH_W_ASSAULT_CANNON:
        return 60u;
    default:
        return 0u;
    }
}

/* T-0104: перезарядка — 2 с, тяжёлое (тяж. болтер, штурм-пушка, ракетница) 3 с. */
uint32_t wah_combat_reload_ms(int weapon_id)
{
    switch (weapon_id) {
    case WAH_W_HEAVY_BOLTER:
    case WAH_W_ASSAULT_CANNON:
    case WAH_W_MISSILE_LAUNCHER:
        return WAH_RADAR_RELOAD_HEAVY_MS;
    default:
        return WAH_RADAR_RELOAD_MS;
    }
}

void wah_combat_radar_loadout(wah_game *g, int weapon_id)
{
    wah_radar *r;
    uint16_t amax;

    if (g == NULL) {
        return;
    }
    r = &g->radar;
    amax = (weapon_id < 0) ? 0u : wah_combat_ammo_max(weapon_id);
    r->reload_until_ms = 0u;
    if (amax == 0u) {
        r->weapon_id = -1;
        r->melee_only = 1u;
        r->ammo_max = 0u;
        r->ammo = 0u;
        r->reload_ms = 0u;
        return;
    }
    r->weapon_id = (int8_t)weapon_id;
    r->melee_only = 0u;
    r->ammo_max = amax;
    r->ammo = amax;
    r->reload_ms = (uint16_t)wah_combat_reload_ms(weapon_id);
}

/* T-0104: ствол по умолчанию от ранга — если СБОР не передал свой (ядерные
 * тесты, старые сценарии). Сангвинарная гвардия — только ближний бой. */
void wah_combat_radar_default_loadout(wah_game *g)
{
    uint8_t br;
    int wid;

    if (g == NULL) {
        return;
    }
    br = base_rank(g);
    switch (br) {
    case WAH_RANK_SCOUT:
        wid = WAH_W_BOLT_PISTOL;
        break;
    case WAH_RANK_DEVASTATOR:
        wid = WAH_W_HEAVY_BOLTER;
        break;
    case WAH_RANK_STORMTROOPER:
        wid = WAH_W_BOLT_PISTOL;
        break;
    case WAH_RANK_TACTICAL:
        wid = WAH_W_BOLTER;
        break;
    case WAH_RANK_SERGEANT:
        wid = WAH_W_STORM_BOLTER;
        break;
    case WAH_RANK_TERMINATOR:
        wid = WAH_W_STORM_BOLTER;
        break;
    case WAH_RANK_SANGUINARY_GUARD:
    default:
        wid = -1;
        break;
    }
    wah_combat_radar_loadout(g, wid);
}

/* T-0104: блип накрыт лучом — угол в секторе beam_angle ± половина сектора. */
int wah_combat_blip_in_beam(const wah_game *g, const wah_blip *b)
{
    int d;

    if (g == NULL || b == NULL) {
        return 0;
    }
    d = (int)((uint32_t)b->angle % 360u) - (int)((uint32_t)g->radar.beam_angle % 360u);
    while (d < -180) {
        d += 360;
    }
    while (d > 180) {
        d -= 360;
    }
    if (d < 0) {
        d = -d;
    }
    return (d <= (int)WAH_BEAM_SECTOR_HALF_DEG) ? 1 : 0;
}

/* T-0104: яркая цель — в окне яркости (или вплотную, T-0098); шанс попадания 100%.
 * T-0111: тусклая (вторая половина затухания или ауспекс) — 50%, «еле видно» — 0%. */
uint8_t wah_combat_blip_bright(const wah_game *g, const wah_blip *b)
{
    if (g == NULL || b == NULL) {
        return 0u;
    }
    return (uint8_t)(wah_radar_blip_state(&g->radar, b) >= 2u ? 1u : 0u);
}

uint8_t wah_combat_radar_reloading(const wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return (uint8_t)((g->radar.reload_until_ms != 0u &&
                      g->radar.elapsed_ms < g->radar.reload_until_ms) ? 1u : 0u);
}

/* T-0104: перезарядка дошла до конца — полный магазин. */
void wah_combat_radar_reload_step(wah_game *g)
{
    wah_radar *r;

    if (g == NULL) {
        return;
    }
    r = &g->radar;
    if (r->reload_until_ms != 0u && r->elapsed_ms >= r->reload_until_ms) {
        r->reload_until_ms = 0u;
        r->ammo = r->ammo_max;
    }
}

uint16_t wah_combat_crit_window_ms(const wah_game *g)
{
    int base;
    int pct;
    uint32_t v;

    if (g == NULL) {
        return WAH_CRIT_BASE_MS;
    }
    base = (int)g_weapons[base_rank(g)].crit_ms;
    pct = wah_relic_param_sum(&g->progress, WCH_RP_CRIT_WINDOW_BONUS_PCT);
    if (pct < -90) {
        pct = -90;
    }
    v = (uint32_t)(base * (100 + pct) / 100);
    if (pct > 0) {
        v = (uint32_t)((base * (100 + pct) + 99) / 100);
    }
    if (v < 1u) {
        v = 1u;
    }
    return (uint16_t)v;
}

uint32_t wah_combat_beam_period_ms(const wah_game *g)
{
    int speed = 0;
    uint32_t v;

    if (g != NULL) {
        speed = wah_relic_param_sum(&g->progress, WCH_RP_BEAM_SPEED_PCT);
    }
    if (speed < 0) {
        speed = 0;
    }
    if (speed > 100) {
        speed = 100;
    }
    v = WAH_RADAR_BEAM_MS * 100u / (uint32_t)(100 + speed);
    if (v < 500u) {
        v = 500u;
    }
    return v;
}

uint32_t wah_combat_fade_ms(const wah_game *g)
{
    int pct = 0;
    uint32_t v;

    if (g != NULL) {
        pct = wah_relic_param_sum(&g->progress, WCH_RP_BLIP_FADE_PCT);
    }
    v = 1000u * (uint32_t)(100 + pct) / 100u;
    if (v < 200u) {
        v = 200u;
    }
    if (v > 10000u) {
        v = 10000u;
    }
    return v;
}

uint32_t wah_combat_cooling_pct(const wah_game *g)
{
    int base;
    int pct;
    uint32_t v;

    if (g == NULL) {
        return 0u;
    }
    base = (int)g_weapons[base_rank(g)].cooling;
    pct = wah_relic_param_sum(&g->progress, WCH_RP_COOLING_BONUS_PCT);
    if (pct < -90) {
        pct = -90;
    }
    v = (uint32_t)(base * (100 + pct) / 100);
    if (pct > 0) {
        v = (uint32_t)((base * (100 + pct) + 99) / 100);
    }
    if (v > 100u) {
        v = 100u;
    }
    return v;
}

uint32_t wah_combat_th_gain(const wah_game *g, uint32_t base)
{
    uint32_t v = base;
    int post;

    if (g == NULL) {
        return base;
    }
    if (base_rank(g) == WAH_RANK_STORMTROOPER) {
        v = (v * 120u + 99u) / 100u; /* ×1.2, округление вверх */
    }
    post = wah_relic_param_sum(&g->progress, WCH_RP_POST_BATTLE_THIRST_PCT);
    if (post != 0) {
        int nv = ((int)v * (100 + post)) / 100;
        if (nv < 0) {
            nv = 0;
        }
        v = (uint32_t)nv;
    }
    return v;
}

/* T-0071: сотые доли TH для +0.5 TH за промах. */
uint32_t wah_combat_th_gain_centi(const wah_game *g, uint32_t base_centi)
{
    uint32_t v = base_centi;
    int post;

    if (g == NULL) {
        return base_centi;
    }
    if (base_rank(g) == WAH_RANK_STORMTROOPER) {
        v = (v * 120u + 99u) / 100u;
    }
    post = wah_relic_param_sum(&g->progress, WCH_RP_POST_BATTLE_THIRST_PCT);
    if (post != 0) {
        int nv = ((int)v * (100 + post)) / 100;
        if (nv < 0) {
            nv = 0;
        }
        v = (uint32_t)nv;
    }
    return v;
}

void wah_combat_add_heat(wah_game *g, int delta)
{
    int pct;
    int d;
    int h;

    if (g == NULL || delta <= 0 || g->radar.jammed) {
        return;
    }
    pct = wah_relic_param_sum(&g->progress, WCH_RP_HEAT_GAIN_PCT);
    if (pct < -90) {
        pct = -90;
    }
    d = delta * (100 + pct) / 100;
    if (d < 1) {
        d = 1;
    }
    h = (int)g->radar.heat + d;
    if (h >= 100) {
        h = 100;
        g->radar.jammed = 1u;
        g->radar.jam_clicks = 0u;
        g->radar.jammed_any = 1u;
    }
    g->radar.heat = (uint16_t)h;
}

static void reward_kill(wah_game *g, uint8_t mode)
{
    uint32_t base_xp = WAH_SORTIE_XP_FRAG; /* T-0097: плоский XP зачистки, не растёт с рангом */
    uint32_t mult = game_xp_mult(g);
    uint32_t pct = wah_progression_xp_bonus_pct(g);
    uint32_t v;

    v = base_xp * mult;
    if (pct > 0u) {
        v = (v * (100u + pct) + 99u) / 100u;
    } else {
        v = (v * (100u + pct)) / 100u;
    }
    g->radar.xp_frag += v;
    g->radar.req_frag += 1u;
    g->marine.killsTotal++;
    if (mode == 0u) {
        wah_curse_add_thirst_centi_src(g, (int)wah_combat_th_gain_centi(g, 5u),
                                       WAH_CURSE_SRC_FRAG); /* T-0112: +0.05 TH за фраг */
    } else {
        /* T-0117: парирование +1 TH (было +4) */
        if (!wah_relic_param_has(&g->progress, WCH_RP_PARRY_NO_THIRST)) {
            wah_curse_add_thirst_src(g, (int)wah_combat_th_gain(g, 1u), WAH_CURSE_SRC_PARRY);
        }
        {
            int apct = wah_relic_param_sum(&g->progress, WCH_RP_PARRY_AR_RESTORE_PCT);
            if (apct > 0) {
                uint16_t maxar = wah_max_armor(&g->progress, &g->marine);
                uint32_t add = (uint32_t)maxar * (uint32_t)apct / 100u;
                uint32_t na = (uint32_t)g->marine.armor + add;
                if (na > maxar) {
                    na = maxar;
                }
                g->marine.armor = (uint16_t)na;
            }
        }
    }
    wah_progression_achievements_sync(g);
}

static int autokill_allowed(const wah_game *g, uint8_t kind)
{
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
        return 1;
    }
    if (kind == WAH_BLIP_SINGLE &&
        wah_relic_param_has(&g->progress, WCH_RP_CENTER_AUTOKILL_SINGLE)) {
        return 1;
    }
    return 0;
}

/* T-0072: вампиризм Роты Смерти — +1 HP за крит/парирование, не выше 100. */
static void dc_heal(wah_game *g, uint32_t hp)
{
    uint32_t v;

    if (g == NULL || g->marine.rank != WAH_RANK_DEATH_COMPANY || hp == 0u) {
        return;
    }
    v = (uint32_t)g->marine.hp + hp;
    if (v > 100u) {
        v = 100u;
    }
    g->marine.hp = (uint16_t)v;
}

static void add_center_rage(wah_game *g)
{
    int pct;
    int v;

    pct = wah_relic_param_sum(&g->progress, WCH_RP_COMBAT_RAGE_GROWTH_PCT);
    pct += wah_relic_param_sum(&g->progress, WCH_RP_CENTER_RAGE_GROWTH_PCT);
    if (pct < -90) {
        pct = -90;
    }
    v = (2 * (100 + pct) + 50) / 100; /* T-0117: +2 RG за прорыв к центру (было +4) */
    if (v < 0) {
        v = 0;
    }
    wah_curse_add_rage_src(g, v, WAH_CURSE_SRC_BREACH);
    (void)wah_curse_on_rage(g);
}

void wah_combat_damage_apply(wah_game *g, uint32_t dmg)
{
    uint16_t old_armor;
    uint16_t old_hp;
    uint16_t maxar;
    uint32_t eff;
    uint32_t armor_part;
    uint32_t hp_part;
    uint32_t leak;
    int pct;

    if (g == NULL || dmg == 0u) {
        return;
    }
    old_armor = g->marine.armor;
    old_hp = g->marine.hp;
    pct = wah_relic_param_sum(&g->progress, WCH_RP_ARMOR_DAMAGE_TAKEN_PCT);
    if (pct < -90) {
        pct = -90;
    }
    /* T-0107: damage в uint64 — переполнение uint32 при огромном dmg больше
     * не оборачивает урон в маленькое число; сверху зажимаем. */
    {
        uint64_t e64 = ((uint64_t)dmg * (uint64_t)(100 + pct) + 50u) / 100u;
        if (e64 < 1u) {
            e64 = 1u;
        }
        if (e64 > 1000000u) {
            e64 = 1000000u;
        }
        eff = (uint32_t)e64;
    }
    maxar = wah_max_armor(&g->progress, &g->marine);
    if (g->marine.armor == 0u) {
        /* T-0107: вычитание с зажимом в 0 (без переполнения uint16). */
        g->marine.hp = (eff >= (uint32_t)g->marine.hp)
                           ? 0u
                           : (uint16_t)((uint32_t)g->marine.hp - eff);
    } else if ((uint32_t)g->marine.armor * 2u < (uint32_t)maxar) {
        /* AR < 50%: половина урона просачивается в HP */
        leak = eff / 2u;
        armor_part = eff - leak;
        if (armor_part >= (uint32_t)g->marine.armor) {
            uint32_t over = armor_part - (uint32_t)g->marine.armor;
            g->marine.armor = 0u;
            hp_part = leak + over;
        } else {
            g->marine.armor = (uint16_t)((uint32_t)g->marine.armor - armor_part);
            hp_part = leak;
        }
        g->marine.hp = (hp_part >= (uint32_t)g->marine.hp)
                           ? 0u
                           : (uint16_t)((uint32_t)g->marine.hp - hp_part);
    } else {
        if (eff >= (uint32_t)g->marine.armor) {
            uint32_t over = eff - (uint32_t)g->marine.armor;
            g->marine.armor = 0u;
            g->marine.hp = (over >= (uint32_t)g->marine.hp)
                               ? 0u
                               : (uint16_t)((uint32_t)g->marine.hp - over);
        } else {
            g->marine.armor = (uint16_t)((uint32_t)g->marine.armor - eff);
        }
    }
    g->radar.ar_dmg = (uint16_t)(g->radar.ar_dmg + (old_armor - g->marine.armor));
    g->radar.hp_dmg = (uint16_t)(g->radar.hp_dmg + (old_hp - g->marine.hp));
    g->radar.no_damage_ms = 0u;
    /* T-0098: укусили — вспышка игрока (красный/белый) 200 мс. */
    if (g->radar.status == WAH_RADAR_ACTIVE) {
        g->radar.hit_flash_ms = WAH_HIT_FLASH_MS;
    }
    if (g->marine.hp == 0u) {
        int out;
        /* T-0107: в миссии на карте HP 0 — сразу гибель (экран ГИБЕЛЬ), без
         * «чуда-Дредноута» и без продолжения миссии новым бойцом. */
        if (g->mapMission) {
            wah_progression_kill_marine(g, WAH_DEATH_SORTIE);
            out = 2;
        } else {
            out = wah_progression_handle_zero_hp(g);
        }
        if (out == 2) {
            wah_radar_finish(g, 0u, 1u);
        }
    }
}

static void boss_center_hit(wah_game *g, uint8_t idx)
{
    wah_blip *b = &g->radar.blips[idx];
    const wah_content_enemy *e = enemy_by_kind(WAH_BLIP_PATRIARCH);
    uint16_t maxhp = wah_max_hp(&g->progress, &g->marine);
    uint16_t maxar = wah_max_armor(&g->progress, &g->marine);
    uint32_t pct = e->center_damage_pct;
    uint16_t old_armor = g->marine.armor;
    uint16_t old_hp = g->marine.hp;
    uint32_t ar_loss;
    uint32_t hp_loss;

    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        pct = (pct * 120u + 99u) / 100u; /* T-0072: прорыв босса +20% в Роте */
    }
    ar_loss = (uint32_t)maxar * pct / 100u;
    hp_loss = (uint32_t)maxhp * pct / 100u;

    if (ar_loss >= (uint32_t)g->marine.armor) {
        g->marine.armor = 0u;
    } else {
        g->marine.armor = (uint16_t)(g->marine.armor - (uint16_t)ar_loss);
    }
    if (hp_loss >= (uint32_t)g->marine.hp) {
        g->marine.hp = 0u;
    } else {
        g->marine.hp = (uint16_t)(g->marine.hp - (uint16_t)hp_loss);
    }
    g->radar.ar_dmg = (uint16_t)(g->radar.ar_dmg + (old_armor - g->marine.armor));
    g->radar.hp_dmg = (uint16_t)(g->radar.hp_dmg + (old_hp - g->marine.hp));
    g->radar.no_damage_ms = 0u;
    /* T-0098: прорыв босса — вспышка игрока (красный/белый) 200 мс. */
    if (g->radar.status == WAH_RADAR_ACTIVE) {
        g->radar.hit_flash_ms = WAH_HIT_FLASH_MS;
    }
    if (g->marine.hp == 0u) {
        int out = wah_progression_handle_zero_hp(g);
        if (out == 2 || g->radar.status != WAH_RADAR_ACTIVE) {
            if (out == 2) {
                wah_radar_finish(g, 0u, 1u);
            }
            return;
        }
    }
    wah_curse_add_thirst_src(g, (int)wah_combat_th_gain(g, 2u), WAH_CURSE_SRC_BREACH); /* T-0117: +2 TH */
    add_center_rage(g);
    if (g->newRecruit) {
        wah_radar_finish(g, 0u, 1u);
        return;
    }
    b->ring = 0u;
    b->lit = 1u;
    b->lit_age_ms = 0u;
}

static void center_resolve(wah_game *g, uint8_t idx)
{
    wah_blip *b = &g->radar.blips[idx];
    const wah_content_enemy *e;

    if (!b->active) {
        return;
    }
    if (autokill_allowed(g, b->kind)) {
        b->active = 0u;
        if (g->radar.blip_count > 0u) {
            g->radar.blip_count--;
        }
        g->radar.kills++;
        reward_kill(g, 0u);
        return;
    }
    if (b->kind == WAH_BLIP_PATRIARCH) {
        boss_center_hit(g, idx);
        return;
    }
    e = enemy_by_kind(b->kind);
    g->radar.missed++;
    {
        uint32_t cdmg = (uint32_t)e->center_damage_ar;
        if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
            cdmg = (cdmg * 120u + 99u) / 100u; /* T-0072: прорыв к центру +20% в Роте */
        }
        wah_combat_damage_apply(g, cdmg);
    }
    if (g->radar.status != WAH_RADAR_ACTIVE) {
        return;
    }
    wah_curse_add_thirst_src(g, (int)wah_combat_th_gain(g, 2u), WAH_CURSE_SRC_BREACH); /* T-0117: +2 TH */
    add_center_rage(g);
    if (g->newRecruit) {
        wah_radar_finish(g, 0u, 1u);
    }
    if (b->active) {
        b->active = 0u;
        if (g->radar.blip_count > 0u) {
            g->radar.blip_count--;
        }
    }
}

void wah_combat_center_attack(wah_game *g, uint8_t idx)
{
    wah_blip *b;

    if (g == NULL || idx >= (uint8_t)WAH_MAX_BLIPS) {
        return;
    }
    b = &g->radar.blips[idx];
    if (!b->active) {
        return;
    }
    if (g->radar.status != WAH_RADAR_ACTIVE) {
        return;
    }
    if (autokill_allowed(g, b->kind)) {
        center_resolve(g, idx);
        return;
    }
    if (base_rank(g) == WAH_RANK_STORMTROOPER && !g->radar.parry_active) {
        g->radar.parry_active = 1u;
        g->radar.parry_target = (int8_t)idx;
        g->radar.parry_deadline_ms = g->radar.elapsed_ms + WAH_PARRY_WINDOW_MS;
        return;
    }
    center_resolve(g, idx);
}

void wah_combat_parry_timeout(wah_game *g)
{
    int8_t idx;

    if (g == NULL || !g->radar.parry_active) {
        return;
    }
    idx = g->radar.parry_target;
    g->radar.parry_active = 0u;
    g->radar.parry_target = -1;
    if (idx >= 0 && (uint8_t)idx < (uint8_t)WAH_MAX_BLIPS &&
        g->radar.blips[idx].active && g->radar.status == WAH_RADAR_ACTIVE) {
        center_resolve(g, (uint8_t)idx);
    }
}

int wah_combat_parry(wah_game *g)
{
    int8_t idx;
    wah_blip *b;

    if (g == NULL || !g->radar.parry_active) {
        return -1;
    }
    idx = g->radar.parry_target;
    g->radar.parry_active = 0u;
    g->radar.parry_target = -1;
    if (idx < 0 || (uint8_t)idx >= (uint8_t)WAH_MAX_BLIPS) {
        return 0;
    }
    b = &g->radar.blips[idx];
    if (!b->active) {
        return 0;
    }
    b->active = 0u;
    if (g->radar.blip_count > 0u) {
        g->radar.blip_count--;
    }
    g->radar.kills++;
    g->radar.crit_streak = 0u;
    reward_kill(g, 1u);
    dc_heal(g, 2u); /* T-0075: парирование лечит +2 HP */
    return 3;
}

void wah_combat_pass_event(wah_game *g, uint8_t idx)
{
    wah_blip *b;
    const wah_content_enemy *e;
    uint8_t step;

    if (g == NULL || idx >= (uint8_t)WAH_MAX_BLIPS) {
        return;
    }
    b = &g->radar.blips[idx];
    if (!b->active || g->radar.status != WAH_RADAR_ACTIVE) {
        return;
    }
    b->turns++;
    e = enemy_by_kind(b->kind);

    if (b->kind == WAH_BLIP_PATRIARCH) {
        if (b->phase == 0u) {
            b->phase = 1u;
        }
        if (b->phase == 2u && !b->vent_used) {
            b->vent_used = 1u;
            b->venting = 1u;
            b->lit = 0u;
            return;
        }
        if (b->venting) {
            b->venting = 0u;
            b->ring = 1u;
            b->lit = 1u;
            b->lit_age_ms = 0u;
            return;
        }
        b->ring++;
        if (b->ring >= g->radar.rings) {
            wah_combat_center_attack(g, idx);
        } else {
            b->lit = 1u;
            b->lit_age_ms = 0u;
        }
        return;
    }

    if (b->kind == WAH_BLIP_SHOOTER) {
        if ((b->turns % e->attack_interval_turns) == 0u) {
            wah_combat_damage_apply(g, (uint32_t)e->center_damage_ar);
            if (g->radar.status != WAH_RADAR_ACTIVE) {
                return;
            }
        }
        b->lit = 1u;
        b->lit_age_ms = 0u;
        return;
    }

    step = (b->kind == WAH_BLIP_JUMPER) ? 2u : 1u;
    if (b->kind == WAH_BLIP_JUMPER && e->rings_per_turn >= 2u) {
        step = e->rings_per_turn;
    }
    b->ring = (uint8_t)(b->ring + step);
    if (b->ring >= g->radar.rings) {
        wah_combat_center_attack(g, idx);
    } else {
        b->lit = 1u;
        b->lit_age_ms = 0u;
    }
}

static int blip_visible(const wah_game *g, const wah_blip *b)
{
    /* T-0111: бить можно только по яркой (100%) и тусклой (50%) цели;
     * «еле видно» (0) — не цель, выстрел патрон не тратит. */
    return (wah_radar_blip_state(&g->radar, b) >= 1u) ? 1 : 0;
}

static int blip_crit_ready(const wah_game *g, const wah_blip *b)
{
    if (!b->active || b->venting) {
        return 0;
    }
    if (b->lit && b->lit_age_ms < (uint32_t)wah_combat_crit_window_ms(g)) {
        return 1;
    }
    return 0;
}

/* T-0111: автоогонь сначала добивает ближних (вплотную, вне зависимости от луча),
 * а потом уже дальних по лучу. */
static int find_target(const wah_game *g, int *crit_out)
{
    int best_pb = -1;
    int best_pb_crit = -1;
    int best_crit = -1;
    int best_vis = -1;
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &g->radar.blips[i];
        int pb;

        if (!blip_visible(g, b)) {
            continue;
        }
        pb = (int)wah_radar_blip_point_blank(&g->radar, b);
        /* T-0104: стрельба только по лучу; в ближнем бою — только вплотную. */
        if (g->radar.melee_only) {
            if (!pb) {
                continue;
            }
        } else if (!pb && !wah_combat_blip_in_beam(g, b)) {
            continue;
        }
        if (pb) {
            if (best_pb < 0 || b->ring > g->radar.blips[best_pb].ring) {
                best_pb = i;
            }
            if (blip_crit_ready(g, b) &&
                (best_pb_crit < 0 || b->ring > g->radar.blips[best_pb_crit].ring)) {
                best_pb_crit = i;
            }
            continue;
        }
        if (best_vis < 0 || b->ring > g->radar.blips[best_vis].ring) {
            best_vis = i;
        }
        if (blip_crit_ready(g, b)) {
            if (best_crit < 0 || b->ring > g->radar.blips[best_crit].ring) {
                best_crit = i;
            }
        }
    }
    if (best_pb_crit >= 0) {
        *crit_out = 1;
        return best_pb_crit;
    }
    if (best_pb >= 0) {
        *crit_out = blip_crit_ready(g, &g->radar.blips[best_pb]);
        return best_pb;
    }
    if (best_crit >= 0) {
        *crit_out = 1;
        return best_crit;
    }
    *crit_out = 0;
    return best_vis;
}

static int find_next_visible(const wah_game *g, int exclude)
{
    int best_pb = -1;
    int best = -1;
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &g->radar.blips[i];
        int pb;

        if (i == exclude) {
            continue;
        }
        if (!blip_visible(g, b)) {
            continue;
        }
        pb = (int)wah_radar_blip_point_blank(&g->radar, b);
        if (g->radar.melee_only) {
            if (!pb) {
                continue;
            }
        } else if (!pb && !wah_combat_blip_in_beam(g, b)) {
            continue;
        }
        if (pb) {
            if (best_pb < 0 || b->ring > g->radar.blips[best_pb].ring) {
                best_pb = i;
            }
            continue;
        }
        if (best < 0 || b->ring > g->radar.blips[best].ring) {
            best = i;
        }
    }
    return (best_pb >= 0) ? best_pb : best;
}

/* T-0111: в секторе луча есть только «еле видно» — выстрел холостой
 * (патрон не тратится, урона нет, штрафа промаха нет). */
static int barely_in_beam(const wah_game *g)
{
    int i;

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &g->radar.blips[i];
        if (!b->active || b->venting) {
            continue;
        }
        if (wah_radar_blip_state(&g->radar, b) != 0u) {
            continue;
        }
        if (wah_combat_blip_in_beam(g, b)) {
            return 1;
        }
    }
    return 0;
}

int wah_combat_press_b(wah_game *g)
{
    wah_radar *r;
    int crit = 0;
    int idx;
    uint8_t br;
    const wah_weapon *w;
    int shots;
    int s;
    int any_crit = 0;
    uint8_t kind;
    int crit_double;
    int hits_any = 0;
    int miss_any = 0;

    if (g == NULL) {
        return -1;
    }
    r = &g->radar;
    if (r->status != WAH_RADAR_ACTIVE) {
        return -1;
    }
    if (r->parry_active) {
        return wah_combat_parry(g);
    }
    if (r->jammed) {
        return -2;
    }
    wah_combat_radar_reload_step(g);
    if (r->elapsed_ms < r->shoot_block_until_ms) {
        return -2;
    }
    if (r->reload_until_ms != 0u) {
        return -2; /* T-0104: ПЕРЕЗАРЯДКА — стрельба стоп */
    }
    if (r->ammo_max > 0u && r->ammo == 0u) {
        r->reload_until_ms = r->elapsed_ms + (uint32_t)r->reload_ms;
        return -2;
    }
    idx = find_target(g, &crit);
    if (idx < 0) {
        if (r->melee_only) {
            return 0; /* T-0104: без ствола замах по воздуху — без нагрева и штрафа */
        }
        if (barely_in_beam(g)) {
            return 0; /* T-0111: цель «еле видно» — патрон не тратится, урона 0 */
        }
        /* выстрел в пустоту: нагрев +10, +0.5 TH, RG +3 (штраф) */
        if (r->ammo_max > 0u && r->ammo > 0u) {
            r->ammo--;
            if (r->ammo == 0u) {
                r->reload_until_ms = r->elapsed_ms + (uint32_t)r->reload_ms;
            }
        }
        wah_combat_add_heat(g, 10);
        wah_curse_add_thirst_centi_src(g, (int)wah_combat_th_gain_centi(g, 50u),
                                       WAH_CURSE_SRC_MISS);
        if (!wah_relic_param_has(&g->progress, WCH_RP_MISS_NO_RAGE)) {
            int pct = wah_relic_param_sum(&g->progress, WCH_RP_COMBAT_RAGE_GROWTH_PCT);
            int v;
            if (pct < -90) {
                pct = -90;
            }
            v = (1 * (100 + pct) + 50) / 100; /* T-0117: промах +1 RG (было +3) */
            if (v < 0) {
                v = 0;
            }
            wah_curse_add_rage_src(g, v, WAH_CURSE_SRC_MISS);
            (void)wah_curse_on_rage(g);
            if (g->newRecruit) {
                wah_radar_finish(g, 0u, 1u);
            }
        }
        r->crit_streak = 0u;
        return 0;
    }

    br = base_rank(g);
    w = wah_combat_weapon(br);
    shots = (int)w->shots;
    for (s = 0; s < shots; s++) {
        wah_blip *b;
        uint32_t dmg;
        int bonus;

        if (idx < 0 || (uint8_t)idx >= (uint8_t)WAH_MAX_BLIPS) {
            break;
        }
        b = &g->radar.blips[idx];
        if (!b->active) {
            idx = find_next_visible(g, -1);
            if (idx < 0) {
                break;
            }
            b = &g->radar.blips[idx];
        }
        /* T-0104: выстрел −1 патрон; магазин 0 → ПЕРЕЗАРЯДКА 2/3 с. */
        if (r->ammo_max > 0u) {
            if (r->ammo == 0u) {
                break;
            }
            r->ammo--;
            if (r->ammo == 0u) {
                r->reload_until_ms = r->elapsed_ms + (uint32_t)r->reload_ms;
            }
        }
        /* T-0104: тусклая цель (вне окна яркости, видна ауспексом) — 50% на
         * попадание; промах = missed++ без урона. */
        if (!r->melee_only && !wah_combat_blip_bright(g, b)) {
            if (wah_rng_bounded(&g->rng, 100u) >= 50u) {
                r->missed++;
                r->crit_streak = 0u;
                wah_combat_add_heat(g, (int)w->heat);
                miss_any = 1;
                continue;
            }
        }
        kind = b->kind;
        crit_double = 0;
        if (crit) {
            dc_heal(g, 2u); /* T-0075: идеальное попадание лечит +2 HP */
            crit_double = wah_relic_param_has(&g->progress, WCH_RP_EVERY_3RD_CRIT_DOUBLE) &&
                          ((r->crit_hits + 1u) % 3u == 0u);
            r->crit_hits++;
            any_crit = 1;
        }
        if (kind == WAH_BLIP_PATRIARCH) {
            dmg = crit ? 40u : 20u;
            if (crit_double) {
                dmg *= 2u;
            }
        } else {
            bonus = wah_relic_param_sum(&g->progress, WCH_RP_DAMAGE_BONUS_PCT);
            if (bonus < -90) {
                bonus = -90;
            }
            dmg = (uint32_t)w->damage * (uint32_t)(100 + bonus) / 100u;
            if (bonus > 0) {
                dmg = ((uint32_t)w->damage * (uint32_t)(100 + bonus) + 99u) / 100u;
            }
            if (dmg < 1u) {
                dmg = 1u;
            }
            if (kind == WAH_BLIP_SWARM) {
                int spct = wah_relic_param_sum(&g->progress, WCH_RP_SWARM_DAMAGE_PCT);
                if (spct < 0) {
                    spct = 0;
                }
                if (spct > 0) {
                    dmg = (dmg * (uint32_t)(100 + spct) + 99u) / 100u;
                } else {
                    dmg = dmg * (uint32_t)(100 + spct) / 100u;
                }
                if (dmg < 1u) {
                    dmg = 1u;
                }
            }
            if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
                dmg = dmg * 3u / 2u;
            }
            if (crit) {
                dmg *= 2u;
                if (crit_double) {
                    dmg *= 2u;
                }
            }
        }
        if (dmg >= (uint32_t)b->hp) {
            b->hp = 0u;
        } else {
            b->hp = (uint16_t)(b->hp - (uint16_t)dmg);
        }
        hits_any = 1;
        if (kind == WAH_BLIP_PATRIARCH && b->hp > 0u) {
            wah_combat_boss_hit(g, idx);
        }
        if (!r->melee_only) {
            wah_combat_add_heat(g, (int)w->heat); /* T-0104: в ближнем бою нагрева нет */
        }
        if (crit) {
            r->crit_streak++;
            if (r->crit_streak >= 10u) {
                (void)wah_progression_unlock_trigger(g, WCH_ACH_CRIT_STREAK);
            }
        } else {
            r->crit_streak = 0u;
        }
        if (b->hp == 0u) {
            uint8_t k = b->kind;
            b->active = 0u;
            if (r->blip_count > 0u) {
                r->blip_count--;
            }
            r->kills++;
            if (k == WAH_BLIP_PATRIARCH) {
                r->patriarch_killed = 1u;
                (void)wah_progression_unlock_trigger(g, WCH_ACH_PATRIARCH_KILLED);
            }
            reward_kill(g, 0u);
            if (s + 1 < shots) {
                idx = find_next_visible(g, -1);
                if (idx < 0) {
                    break;
                }
            }
        }
        if (r->jammed) {
            break;
        }
    }
    if (any_crit) {
        return 1;
    }
    if (hits_any) {
        return 2;
    }
    return miss_any ? 0 : 2;
}

void wah_combat_boss_hit(wah_game *g, uint8_t idx)
{
    wah_blip *b;
    const wah_content_enemy *e = enemy_by_kind(WAH_BLIP_PATRIARCH);

    if (g == NULL || idx >= (uint8_t)WAH_MAX_BLIPS) {
        return;
    }
    b = &g->radar.blips[idx];
    if (!b->active) {
        return;
    }
    if (b->phase == 0u) {
        b->phase = 1u;
    }
    if (b->phase == 1u && b->hp <= e->phase2_threshold_hp) {
        b->phase = 2u;
        b->vent_used = 0u;
        b->venting = 0u;
    }
}

int wah_radar_press_b(wah_game *g)
{
    return wah_combat_press_b(g);
}
