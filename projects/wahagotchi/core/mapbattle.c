#include "mapbattle.h"

#include <string.h>

#include "combat.h"
#include "game.h"
#include "model.h"

static const int8_t DX[4] = { 0, 1, 0, -1 };
static const int8_t DY[4] = { -1, 0, 1, 0 };

static uint32_t ms_rand(wah_battle *b)
{
    uint32_t x = b->rng;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    if (x == 0u) {
        x = 0x6D2B79F5u;
    }
    b->rng = x;
    return x;
}

static const wah_weapon *battle_weapon(const struct wah_game *g)
{
    uint8_t r;

    if (g == NULL) {
        return NULL;
    }
    r = wah_marine_base_rank(&g->marine);
    return wah_combat_weapon(r);
}

static int weapon_damage(const struct wah_game *g)
{
    const wah_weapon *w = battle_weapon(g);

    return (w != NULL && w->damage > 0u) ? (int)w->damage : WAH_BATTLE_DMG_FALLBACK;
}

static int weapon_heat(const struct wah_game *g)
{
    const wah_weapon *w = battle_weapon(g);

    return (w != NULL) ? (int)w->heat : WAH_BATTLE_HEAT_FALLBACK;
}

/* T-0085: процентная поправка (округление вверх при плюсе, как в combat.c). */
static int pct_apply(int base, int pct)
{
    long v;

    if (pct < -90) {
        pct = -90;
    }
    v = (long)base * (long)(100 + pct);
    if (pct > 0) {
        v = (v + 99) / 100;
    } else {
        v = v / 100;
    }
    if (v < 0) {
        v = 0;
    }
    return (int)v;
}

void wah_battle_apply_loadout(wah_battle *b, const wah_loadout *lo,
                              const wah_relic_effect *re)
{
    int ranged = WAH_LOADOUT_NONE;
    int melee = WAH_LOADOUT_NONE;
    const wah_weapon_def *w;

    if (b == NULL || lo == NULL) {
        return;
    }
    if (lo->w[WAH_LSLOT_MAIN] >= 0) {
        ranged = (int)lo->w[WAH_LSLOT_MAIN];
    } else if (lo->w[WAH_LSLOT_PISTOL] >= 0) {
        ranged = (int)lo->w[WAH_LSLOT_PISTOL];
    }
    if (lo->w[WAH_LSLOT_MELEE] >= 0) {
        melee = (int)lo->w[WAH_LSLOT_MELEE];
    }
    b->use_loadout = 1u;
    b->beam_period_ms = WAH_BATTLE_BEAM_PERIOD_MS;
    b->w_burst_ms = 0;
    b->burst_left = 0;
    b->burst_ms = 0.0;
    if (ranged >= 0 && (w = wah_loadout_weapon_at(ranged)) != NULL) {
        b->w_damage = (int)w->damage;
        b->w_burst = (int)w->burst;
        /* T-0100: дальность ствола в миссии — min(оружие, 3) (T-0115: 4→3). */
        b->w_range = ((int)w->range < (int)WAH_BATTLE_RANGE_TILES)
                         ? (int)w->range
                         : (int)WAH_BATTLE_RANGE_TILES;
        b->w_heat = (int)w->heat;
        /* T-0115: тяжёлый болтер — очередь 2 выстрела через 600 мс. */
        if (ranged == (int)WAH_W_HEAVY_BOLTER && w->burst > 1u) {
            b->w_burst_ms = (int)WAH_BATTLE_HEAVY_BURST_MS;
        }
    } else {
        b->w_damage = 0;
        b->w_burst = 1;
        b->w_range = 0;
        b->w_heat = 0;
    }
    if (melee >= 0 && (w = wah_loadout_weapon_at(melee)) != NULL) {
        b->w_melee_damage = (int)w->damage;
        b->w_melee_delay_ms = (double)w->melee_delay_ms;
    } else if (ranged >= 0 && (w = wah_loadout_weapon_at(ranged)) != NULL) {
        b->w_melee_damage = (int)w->damage;
        b->w_melee_delay_ms = 0.0;
    } else {
        b->w_melee_damage = WAH_BATTLE_DMG_FALLBACK;
        b->w_melee_delay_ms = 0.0;
    }
    b->relic_damage_pct = (re != NULL) ? re->damage_pct : 0;
    b->relic_cooling_pct = (re != NULL) ? re->cooling_pct : 0;
    b->relic_heat_pct = (re != NULL) ? re->heat_pct : 0;
    b->relic_armor_taken_pct = (re != NULL) ? re->armor_taken_pct : 0;
    {
        int cp = (re != NULL) ? re->crit_pct : 0;
        if (cp < -90) {
            cp = -90;
        }
        b->crit_ms = (double)pct_apply((int)WAH_BATTLE_CRIT_MS, cp);
        if (b->crit_ms < 1.0) {
            b->crit_ms = 1.0;
        }
    }
    b->dc_dmg_x15 = (lo->rank == (uint8_t)WAH_RANK_DEATH_COMPANY) ? 1u : 0u;
    /* T-0145: перки ранга — данные из core/rankperk.h; 7+ (Рота Смерти,
     * Дредноут) перков таблицы не имеют. */
    b->perk_rank = (lo->rank < (uint8_t)WAH_PERK_RANKS) ? lo->rank
                                                         : (uint8_t)WAH_PERK_RANK_NONE;
    b->ideal_streak = 0u;
    b->parry_combo = 0u;
    b->melee_cd_ms = 0.0;
    b->crit_seq = 0u;
}

static char tile_of(const wah_map_def *def, int x, int y)
{
    if (def == NULL || def->rows == NULL || x < 0 || y < 0 ||
        x >= (int)def->width || y >= (int)def->height) {
        return '#';
    }
    return def->rows[y * (int)def->width + x];
}

int wah_battle_heat_pct(const wah_battle *b)
{
    int h;

    if (b == NULL) {
        return 0;
    }
    h = (int)(b->heat + 0.5);
    if (h < 0) {
        h = 0;
    }
    if (h > (int)WAH_BATTLE_HEAT_MAX) {
        h = (int)WAH_BATTLE_HEAT_MAX;
    }
    return h;
}

void wah_battle_init(wah_battle *b, const wah_map_def *def, uint32_t seed)
{
    int i;

    if (b == NULL) {
        return;
    }
    memset(b, 0, sizeof(*b));
    b->def = def;
    b->rng = (seed != 0u) ? seed : 1u;
    b->prev_phase = (uint8_t)WAH_WAVE_IDLE;
    b->parry_target = -1;
    b->aim_target = -1;
    b->burst_acc = (uint8_t)WAH_AIM_HIT;
    b->perk_rank = (uint8_t)WAH_PERK_RANK_NONE;
    for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
        b->door_bx[i] = -1;
        b->door_by[i] = -1;
    }
}

int wah_battle_overheated(const wah_battle *b)
{
    return (b != NULL && b->overheat_ms > 0.0) ? 1 : 0;
}

int wah_battle_los(const wah_map_def *def, const wah_walk *w, int x0, int y0,
                   int x1, int y1)
{
    int dx;
    int dy;
    int sx;
    int sy;
    int err;
    int x;
    int y;

    if (def == NULL || def->rows == NULL) {
        return 0;
    }
    if (x0 < 0 || y0 < 0 || x1 < 0 || y1 < 0 || x0 >= (int)def->width ||
        y0 >= (int)def->height || x1 >= (int)def->width || y1 >= (int)def->height) {
        return 0;
    }
    dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    sx = (x0 < x1) ? 1 : -1;
    sy = (y0 < y1) ? 1 : -1;
    err = dx - dy;
    x = x0;
    y = y0;
    for (;;) {
        if (!(x == x0 && y == y0)) {
            char t = tile_of(def, x, y);
            if (t == '#') {
                return 0;
            }
            if (t == '+') {
                int di = (w != NULL) ? wah_walk_door_at(w, x, y) : -1;
                if (di >= 0 && w->door_closed[di]) {
                    return 0;
                }
            }
        }
        if (x == x1 && y == y1) {
            break;
        }
        {
            int e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x += sx;
            }
            if (e2 < dx) {
                err += dx;
                y += sy;
            }
        }
    }
    return 1;
}

void wah_battle_build_dist(wah_battle *b, const wah_walk *w, int px, int py)
{
    const wah_map_def *def;
    int W;
    int H;
    int N;
    uint16_t head[5];
    int cur;
    int pending;
    int k;

    if (b == NULL || b->def == NULL || b->def->rows == NULL) {
        return;
    }
    def = b->def;
    W = (int)def->width;
    H = (int)def->height;
    N = W * H;
    if (px < 0 || py < 0 || px >= W || py >= H) {
        return;
    }
    memset(b->dist, 0xFF, (size_t)N);
    for (k = 0; k < 5; k++) {
        head[k] = 0xFFFFu;
    }
    {
        int start = py * W + px;
        b->dist[start] = 0u;
        b->q_next[start] = 0xFFFFu;
        head[0] = (uint16_t)start;
        pending = 1;
        cur = 0;
    }
    while (pending > 0) {
        uint16_t node;
        int x;
        int y;

        while (head[cur % 5] == 0xFFFFu) {
            cur++;
        }
        node = head[cur % 5];
        head[cur % 5] = b->q_next[node];
        pending--;
        if ((int)b->dist[node] != cur) {
            continue; /* устаревшая запись */
        }
        x = (int)node % W;
        y = (int)node / W;
        for (k = 0; k < 4; k++) {
            int nx = x + (int)DX[k];
            int ny = y + (int)DY[k];
            int cost = 1;
            int nd;
            int ni;

            if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                continue;
            }
            {
                char t = def->rows[ny * W + nx];
                if (t == '#') {
                    continue;
                }
                if (t == '+') {
                    int di = (w != NULL) ? wah_walk_door_at(w, nx, ny) : -1;
                    if (di >= 0 && w->door_closed[di]) {
                        cost = 4; /* TZ: закрытая дверь проходима с ценой 4 */
                    }
                }
            }
            nd = cur + cost;
            if (nd > 254) {
                continue;
            }
            ni = ny * W + nx;
            if (nd < (int)b->dist[ni]) {
                b->dist[ni] = (uint8_t)nd;
                b->q_next[ni] = head[nd % 5];
                head[nd % 5] = (uint16_t)ni;
                pending++;
            }
        }
    }
    b->dist_ok = 1u;
    b->last_px = px;
    b->last_py = py;
}

int wah_battle_adjacent(const wah_mission *m, int px, int py)
{
    int i;

    if (m == NULL) {
        return 0;
    }
    for (i = 0; i < (int)m->mob_count; i++) {
        int dx;
        int dy;

        if (!m->mobs[i].alive) {
            continue;
        }
        dx = (int)m->mobs[i].x - px;
        if (dx < 0) {
            dx = -dx;
        }
        dy = (int)m->mobs[i].y - py;
        if (dy < 0) {
            dy = -dy;
        }
        if (dx + dy == 1) {
            return 1;
        }
    }
    return 0;
}

/* T-0102: прогресс до окна [B] (0..1) у соседнего генокрада: сколько прошло
 * от прошлого удара до следующего окна; в окне — остаток окна 0.4 с. */
double wah_battle_melee_wait_frac(const wah_battle *b, const wah_mission *m,
                                  int px, int py)
{
    double best = 0.0;
    int i;

    if (b == NULL || m == NULL) {
        return 0.0;
    }
    for (i = 0; i < (int)m->mob_count; i++) {
        int dx;
        int dy;
        double f;

        if (!m->mobs[i].alive) {
            continue;
        }
        dx = (int)m->mobs[i].x - px;
        if (dx < 0) {
            dx = -dx;
        }
        dy = (int)m->mobs[i].y - py;
        if (dy < 0) {
            dy = -dy;
        }
        if (dx + dy != 1) {
            continue;
        }
        if (b->parry_active && b->parry_target == (int8_t)i) {
            f = b->parry_ms / WAH_BATTLE_PARRY_MS;
        } else {
            f = b->atk_ms[i] / WAH_BATTLE_MELEE_INTERVAL_MS;
        }
        if (f > best) {
            best = f;
        }
    }
    if (best < 0.0) {
        best = 0.0;
    }
    if (best > 1.0) {
        best = 1.0;
    }
    return best;
}

static int mob_at(const wah_mission *m, int x, int y)
{
    int i;

    for (i = 0; i < (int)m->mob_count; i++) {
        if (m->mobs[i].alive && (int)m->mobs[i].x == x && (int)m->mobs[i].y == y) {
            return i;
        }
    }
    return -1;
}

static uint16_t door_sig(const wah_walk *w, int px, int py)
{
    uint16_t sig = (uint16_t)((unsigned)px * 257u + (unsigned)py * 31u + 7u);
    int k;

    if (w != NULL) {
        for (k = 0; k < (int)w->door_count; k++) {
            sig = (uint16_t)((unsigned)sig * 33u +
                             (w->door_closed[k] ? (unsigned)(k + 1) : 0u));
        }
    }
    return sig;
}

static void wave_reset(wah_battle *b, const wah_mission *m)
{
    int i;

    for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
        /* T-0142: живой моб (стартовая плотность/остаток) hp не теряет —
         * сброс только для свободных слотов. */
        if (!m->mobs[i].alive) {
            b->hp[i] = 0u;
        }
        b->step_ms[i] = 0.0;
        b->atk_ms[i] = 0.0;
        b->vis_ms[i] = 0.0;
        b->vis[i] = 0u;
        b->door_ms[i] = 0.0;
        b->door_hits[i] = 0u;
        b->door_need[i] = 0u;
        b->door_bx[i] = -1;
        b->door_by[i] = -1;
    }
    b->mob_seen = 0u; /* T-0100: индексы мобов новые с 0 — hp инициализируется заново */
    b->parry_active = 0u;
    b->parry_target = -1;
    b->parry_ms = 0.0;
    b->burst_left = 0;
    b->burst_ms = 0.0;
    for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
        b->react_ms[i] = 0.0;
        b->contacted[i] = 0u;
    }
}

static void hit_mob(wah_battle *b, wah_mission *m, int idx, int dmg)
{
    if (idx < 0 || idx >= (int)m->mob_count || !m->mobs[idx].alive) {
        return;
    }
    if (dmg < 1) {
        dmg = 1;
    }
    if ((int)b->hp[idx] > dmg) {
        b->hp[idx] = (uint16_t)(b->hp[idx] - (uint16_t)dmg);
        return;
    }
    b->hp[idx] = 0u;
    (void)wah_mission_kill_mob_at(m, (int)m->mobs[idx].x, (int)m->mobs[idx].y);
    b->kills++;
    b->vis[idx] = 0u;
    b->vis_ms[idx] = 0.0;
    if (b->parry_active && b->parry_target == (int8_t)idx) {
        b->parry_active = 0u;
        b->parry_target = -1;
        b->parry_ms = 0.0;
    }
}

static int find_shot_target(wah_battle *b, wah_mission *m, int px, int py,
                            int range)
{
    int i;
    int best = -1;
    uint32_t best_d = 0u;
    uint32_t r2;

    if (range <= 0) {
        return -1;
    }
    r2 = (uint32_t)range * (uint32_t)range;
    for (i = 0; i < (int)m->mob_count; i++) {
        int dx;
        int dy;
        uint32_t d2;

        if (!m->mobs[i].alive || !b->vis[i]) {
            continue;
        }
        if (b->react_ms[i] > 0.0) {
            continue; /* T-0115: лаг реакции на первый контакт ещё идёт */
        }
        dx = (int)m->mobs[i].x - px;
        dy = (int)m->mobs[i].y - py;
        /* T-0107: генокрад вплотную (соседний тайл) — ближний бой, не цель
         * автоогня: по нему работает окно [B]. Остальные в радиусе — цель. */
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= 1) {
            continue;
        }
        d2 = (uint32_t)(dx * dx + dy * dy);
        if (d2 > r2) {
            continue; /* вне радиуса ствола */
        }
        if (best < 0 || d2 < best_d) {
            best = i;
            best_d = d2;
        }
    }
    return best;
}

static void battle_add_heat(wah_battle *b, int heat)
{
    if (heat < 0) {
        heat = 0;
    }
    b->heat += (double)heat;
    if (b->heat >= WAH_BATTLE_HEAT_MAX) {
        b->heat = WAH_BATTLE_HEAT_MAX;
        b->overheat_ms = WAH_BATTLE_OVERHEAT_MS;
        b->overheats++;
    }
}

/* T-0115: лаг реакции по направлению на первого контакта.
 * facing = walk.dir (0=N,1=E,2=S,3=W): спереди ±45° — 0, сбоку — 600,
 * сзади — 1200 мс. (dx,dy) — от бойца к цели. */
static double react_delay_ms(int facing, int dx, int dy)
{
    int fx = (int)DX[facing & 3];
    int fy = (int)DY[facing & 3];
    int dot = dx * fx + dy * fy;
    int len2 = dx * dx + dy * dy;

    if (len2 <= 0) {
        return 0.0;
    }
    if (dot > 0 && dot * dot * 2 >= len2) {
        return 0.0; /* спереди (±45°) */
    }
    if (dot < 0 && dot * dot * 2 > len2) {
        return WAH_BATTLE_REACT_REAR_MS; /* сзади */
    }
    return WAH_BATTLE_REACT_SIDE_MS; /* сбоку */
}

/* T-0144: ручная стрельба — база урона/нагрева с учётом сбора и реликвии. */
static int fire_base_damage(const wah_battle *b, struct wah_game *g)
{
    int dmg = b->use_loadout ? b->w_damage : weapon_damage(g);

    if (b->use_loadout) {
        dmg = pct_apply(dmg, b->relic_damage_pct);
        if (b->dc_dmg_x15) {
            dmg = dmg * 3 / 2;
        }
    }
    return dmg;
}

static int fire_base_heat(const wah_battle *b, struct wah_game *g)
{
    int heat = b->use_loadout ? b->w_heat : weapon_heat(g);

    if (b->use_loadout) {
        heat = pct_apply(heat, b->relic_heat_pct);
    }
    return heat;
}

/* T-0144: окно ИДЕАЛА масштабируется параметром crit (реликвии/перки ранга). */
double wah_battle_aim_ideal_pct(const wah_battle *b)
{
    double scale = 1.0;
    int perk_pct;

    if (b == NULL) {
        return WAH_BATTLE_AIM_IDEAL_PCT;
    }
    if (b->use_loadout && b->crit_ms > 0.0) {
        scale = b->crit_ms / WAH_BATTLE_CRIT_MS;
    }
    /* T-0145: Скаут +25%, Тактик +30% к окну ИДЕАЛА. */
    perk_pct = b->use_loadout
                   ? wah_perk_param((int)b->perk_rank, (int)WAH_PERK_AIM_WINDOW_PCT)
                   : 0;
    if (perk_pct > 0) {
        scale *= (double)(100 + perk_pct) / 100.0;
    }
    return WAH_BATTLE_AIM_IDEAL_PCT * scale;
}

int wah_battle_melee_combo_pct(const wah_battle *b)
{
    int perk;

    if (b == NULL || !b->use_loadout) {
        return 100;
    }
    perk = wah_perk_param((int)b->perk_rank, (int)WAH_PERK_MELEE_COMBO);
    if (perk <= 0) {
        return 100;
    }
    return 100 + perk * (int)b->parry_combo;
}

double wah_battle_aim_pos(const wah_battle *b)
{
    double t;

    if (b == NULL) {
        return 0.0;
    }
    t = b->aim_ms;
    while (t >= 2.0 * WAH_BATTLE_AIM_MS) {
        t -= 2.0 * WAH_BATTLE_AIM_MS;
    }
    if (t < 0.0) {
        t = 0.0;
    }
    if (t <= WAH_BATTLE_AIM_MS) {
        return (t / WAH_BATTLE_AIM_MS) * 100.0;
    }
    return (2.0 - t / WAH_BATTLE_AIM_MS) * 100.0;
}

int wah_battle_aim_acc(const wah_battle *b)
{
    double d;
    double pos;

    if (b == NULL) {
        return (int)WAH_AIM_MISS;
    }
    pos = wah_battle_aim_pos(b);
    d = pos - 50.0;
    if (d < 0.0) {
        d = -d;
    }
    if (d <= wah_battle_aim_ideal_pct(b)) {
        return (int)WAH_AIM_IDEAL;
    }
    if (d <= WAH_BATTLE_AIM_HIT_PCT) {
        return (int)WAH_AIM_HIT;
    }
    if (d <= WAH_BATTLE_AIM_GRAZE_PCT) {
        return (int)WAH_AIM_GRAZE;
    }
    return (int)WAH_AIM_MISS;
}

int wah_battle_aim_active(const wah_battle *b)
{
    return (b != NULL && b->aim_active) ? 1 : 0;
}

/* T-0144: один выстрел по цели best с точностью acc. 1 — выстрел был. */
static int fire_shot(wah_battle *b, wah_mission *m, struct wah_game *g, int best,
                     int acc)
{
    int dmg;
    int base_dmg;
    int base_heat;
    int streak_need;

    if (best < 0 || best >= (int)m->mob_count || !m->mobs[best].alive) {
        return 0;
    }
    dmg = fire_base_damage(b, g);
    base_dmg = dmg;
    base_heat = fire_base_heat(b, g);
    if (acc == (int)WAH_AIM_IDEAL) {
        dmg = dmg * 3 / 2; /* крит x1.5 */
        b->crits++;
        b->ideal_streak++;
        /* T-0145: Сержант — каждый 3-й идеальный подряд крит ×2. */
        streak_need = b->use_loadout
                          ? wah_perk_param((int)b->perk_rank,
                                           (int)WAH_PERK_IDEAL_STREAK_CRIT)
                          : 0;
        if (streak_need > 0 && (int)(b->ideal_streak % (uint8_t)streak_need) == 0) {
            dmg = base_dmg * 2;
        }
    } else {
        b->ideal_streak = 0u; /* серия идеальных прервана */
        if (acc == (int)WAH_AIM_GRAZE) {
            dmg = dmg / 2;
            if (dmg < 1) {
                dmg = 1;
            }
        } else if (acc == (int)WAH_AIM_MISS) {
            dmg = 0;
        }
    }
    b->shots++;
    b->shot_x = (int8_t)m->mobs[best].x;
    b->shot_y = (int8_t)m->mobs[best].y;
    b->shot_flash_ms = 150.0;
    if (dmg > 0) {
        b->shot_hits++;
        hit_mob(b, m, best, dmg);
    }
    battle_add_heat(b, base_heat);
    return 1;
}

int wah_battle_try_fire(wah_battle *b, wah_mission *m, struct wah_game *g, int acc)
{
    int range;
    int burst;
    int best;

    if (b == NULL || m == NULL) {
        return 0;
    }
    if (acc < (int)WAH_AIM_IDEAL || acc > (int)WAH_AIM_MISS) {
        return 0;
    }
    if (b->overheat_ms > 0.0 || b->cooling) {
        return 0;
    }
    range = b->use_loadout ? b->w_range : WAH_BATTLE_RANGE_TILES;
    best = find_shot_target(b, m, b->last_px, b->last_py, range);
    if (best < 0) {
        return 0; /* нет цели в LOS/радиусе или она в мили-зоне */
    }
    fire_shot(b, m, g, best, acc);
    burst = (b->use_loadout && b->w_burst > 0) ? b->w_burst : 1;
    /* T-0145: Опустошитель — очередь 2 из таблицы перков (если оружие не даёт). */
    if (b->use_loadout) {
        int pb = wah_perk_param((int)b->perk_rank, (int)WAH_PERK_BURST);
        if (pb > burst) {
            burst = pb;
        }
    }
    if (burst > 1 && b->overheat_ms <= 0.0) {
        b->burst_left = burst - 1;
        b->burst_ms = (double)b->w_burst_ms;
        b->burst_acc = (uint8_t)acc;
    }
    return 1;
}

int wah_battle_toggle_cooling(wah_battle *b)
{
    if (b == NULL) {
        return 0;
    }
    b->cooling = b->cooling ? 0u : 1u;
    return (int)b->cooling;
}

int wah_battle_press_b(wah_battle *b, wah_mission *m, struct wah_game *g)
{
    int t;
    int dmg;
    int perk;
    int i;
    int px;
    int py;

    if (b == NULL || m == NULL || !b->parry_active) {
        return 0;
    }
    t = (int)b->parry_target;
    b->parry_active = 0u;
    b->parry_target = -1;
    b->parry_ms = 0.0;
    if (t < 0 || t >= (int)m->mob_count || !m->mobs[t].alive) {
        return 0;
    }
    b->parries++;
    /* T-0085: задержка после удара ближнего боя — в окне парирования удар не
     * проходит, пока оружие не готово (парирование при этом состоялось). */
    if (b->use_loadout && b->melee_cd_ms > 0.0) {
        return 0;
    }
    dmg = b->use_loadout ? pct_apply(b->w_melee_damage, b->relic_damage_pct)
                         : weapon_damage(g);
    if (b->use_loadout && b->dc_dmg_x15) {
        dmg = dmg * 3 / 2;
    }
    if (b->use_loadout) {
        /* T-0145: Сержант — ответ после парирования +25% урона. */
        perk = wah_perk_param((int)b->perk_rank, (int)WAH_PERK_PARRY_REPLY_PCT);
        if (perk != 0) {
            dmg = pct_apply(dmg, perk);
        }
        /* T-0145: Сангвинарная гвардия — мили-комбо 1.0→1.25→1.5→1.75→2.0
         * за серию парирований с ударом без ошибок. */
        perk = wah_perk_param((int)b->perk_rank, (int)WAH_PERK_MELEE_COMBO);
        if (perk > 0) {
            dmg = pct_apply(dmg, perk * (int)b->parry_combo);
        }
    }
    if (dmg < 1) {
        dmg = 1;
    }
    b->melee_hits++;
    hit_mob(b, m, t, dmg);
    if (b->use_loadout &&
        wah_perk_has((int)b->perk_rank, (int)WAH_PERK_MELEE_COMBO)) {
        if (b->parry_combo + 1u < (uint8_t)WAH_PERK_COMBO_STEPS) {
            b->parry_combo++;
        }
    }
    /* T-0145: Штурмовик — «Размах»: удар бьёт по 2 соседним целям. */
    if (b->use_loadout) {
        int targets = wah_perk_param((int)b->perk_rank, (int)WAH_PERK_MELEE_CLEAVE);

        px = b->last_px;
        py = b->last_py;
        for (i = 0; targets > 1 && i < (int)m->mob_count; i++) {
            int dx;
            int dy;

            if (i == t || !m->mobs[i].alive) {
                continue;
            }
            dx = (int)m->mobs[i].x - px;
            if (dx < 0) {
                dx = -dx;
            }
            dy = (int)m->mobs[i].y - py;
            if (dy < 0) {
                dy = -dy;
            }
            if (dx + dy != 1) {
                continue;
            }
            hit_mob(b, m, i, dmg);
            targets--;
        }
    }
    if (b->use_loadout) {
        b->melee_cd_ms = b->w_melee_delay_ms;
    }
    return 1;
}

void wah_battle_update(wah_battle *b, wah_mission *m, wah_walk *w,
                       struct wah_game *g, double dt_ms, int px, int py)
{
    const wah_map_def *def;
    int i;

    if (b == NULL || m == NULL || m->def == NULL) {
        return;
    }
    def = m->def;
    if (b->def == NULL) {
        b->def = def;
    }
    if (dt_ms < 0.0) {
        dt_ms = 0.0;
    }
    if (w != NULL) {
        b->facing = (uint8_t)(w->dir & 3u); /* T-0115 */
    }
    b->last_px = px;
    b->last_py = py;

    /* Новая волна: сброс состояния по мобам. */
    if (m->phase == WAH_WAVE_SPAWN && b->prev_phase != WAH_WAVE_SPAWN) {
        wave_reset(b, m);
        /* T-0107: к старту волны ствол заряжен — первый выстрел по цели в
         * радиусе идёт сразу, а не через 1.1 с (генокрад с 3 тайлов успевал
         * дойти вплотную и автоогонь не стрелял вообще). */
        b->beam_ms = (b->use_loadout && b->beam_period_ms > 0.0)
                         ? b->beam_period_ms
                         : WAH_BATTLE_BEAM_PERIOD_MS;
    }
    /* Спавн по одному: инициализируем новых мобов. T-0142: слоты
     * переиспользуются (slot_alloc в mapmission), поэтому признак нового
     * моба — alive && hp == 0, а не индекс за mob_seen. */
    for (i = 0; i < (int)m->mob_count; i++) {
        if (!m->mobs[i].alive) {
            b->hp[i] = 0u; /* слот освободился — hp в ноль, слот переиспользуют */
            continue;
        }
        if (b->hp[i] != 0u) {
            continue;
        }
        b->hp[i] = WAH_BATTLE_MOB_HP;
        b->step_ms[i] = 0.0;
        b->atk_ms[i] = 0.0;
        b->vis_ms[i] = 0.0;
        b->vis[i] = 0u;
        b->door_ms[i] = 0.0;
        b->door_hits[i] = 0u;
        b->door_need[i] =
            (uint8_t)(WAH_BATTLE_DOOR_HITS_MIN +
                      (int)(ms_rand(b) % (uint32_t)(WAH_BATTLE_DOOR_HITS_MAX -
                                                    WAH_BATTLE_DOOR_HITS_MIN + 1)));
        b->door_bx[i] = -1;
        b->door_by[i] = -1;
        b->react_ms[i] = 0.0;
        b->contacted[i] = 0u;
    }
    if ((int)m->mob_count > (int)b->mob_seen) {
        b->mob_seen = m->mob_count;
    }

    /* Heat 0..100: перегрев 6 с, затем 0; пассивное охлаждение 8/с, «ОХЛАДИТЬ» 20/с. */
    if (b->overheat_ms > 0.0) {
        b->overheat_ms -= dt_ms;
        if (b->overheat_ms <= 0.0) {
            b->overheat_ms = 0.0;
            b->heat = 0.0;
        }
    } else if (b->heat > 0.0) {
        double rate = b->cooling ? WAH_BATTLE_COOL_ACTIVE_PS
                                 : WAH_BATTLE_COOL_PASSIVE_PS;
        if (b->use_loadout && b->relic_cooling_pct != 0) {
            int cp = b->relic_cooling_pct;
            if (cp < -90) {
                cp = -90;
            }
            rate = rate * (double)(100 + cp) / 100.0;
        }
        b->heat -= rate * dt_ms / 1000.0;
        if (b->heat < 0.0) {
            b->heat = 0.0;
        }
    }
    if (b->melee_cd_ms > 0.0) {
        b->melee_cd_ms -= dt_ms;
        if (b->melee_cd_ms < 0.0) {
            b->melee_cd_ms = 0.0;
        }
    }
    if (b->shot_flash_ms > 0.0) {
        b->shot_flash_ms -= dt_ms;
        if (b->shot_flash_ms < 0.0) {
            b->shot_flash_ms = 0.0;
        }
    }

    /* BFS-волна расстояний: пересчёт при шаге игрока / смене дверей. */
    {
        uint16_t sig = door_sig(w, px, py);
        if (!b->dist_ok || sig != b->dist_sig) {
            wah_battle_build_dist(b, w, px, py);
            b->dist_sig = sig;
        }
    }

    /* T-0115: таймеры лага реакции на первый контакт. */
    for (i = 0; i < (int)m->mob_count; i++) {
        if (b->react_ms[i] > 0.0) {
            b->react_ms[i] -= dt_ms;
            if (b->react_ms[i] < 0.0) {
                b->react_ms[i] = 0.0;
            }
        }
    }

    /* Видимость (LOS) по каждому живому мобу: окно крита 0.3 с. */
    for (i = 0; i < (int)m->mob_count; i++) {
        int seen;

        if (!m->mobs[i].alive) {
            b->vis[i] = 0u;
            b->vis_ms[i] = 0.0;
            continue;
        }
        seen = wah_battle_los(def, w, px, py, (int)m->mobs[i].x, (int)m->mobs[i].y);
        if (seen) {
            if (!b->vis[i]) {
                b->vis_ms[i] = 0.0;
            }
            b->vis[i] = 1u;
            b->vis_ms[i] += dt_ms;
        } else {
            b->vis[i] = 0u;
            b->vis_ms[i] = 0.0;
        }
    }

    /* T-0115: цель впервые вошла в дальность (и видна) — лаг по направлению. */
    {
        int range = b->use_loadout ? b->w_range : WAH_BATTLE_RANGE_TILES;
        int r2 = range * range;

        for (i = 0; i < (int)m->mob_count; i++) {
            int dx;
            int dy;

            if (!m->mobs[i].alive || !b->vis[i] || b->contacted[i]) {
                continue;
            }
            dx = (int)m->mobs[i].x - px;
            dy = (int)m->mobs[i].y - py;
            if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= 1) {
                continue; /* вплотную — ближний бой, не цель автоогня */
            }
            if (dx * dx + dy * dy > r2) {
                continue;
            }
            b->contacted[i] = 1u;
            b->react_ms[i] = react_delay_ms((int)b->facing, dx, dy);
        }
    }

    /* Окно парирования: истекло — удар генокрада (8..12 в AR/HP). */
    if (b->parry_active) {
        b->parry_ms -= dt_ms;
        if (b->parry_ms <= 0.0) {
            int t = (int)b->parry_target;

            b->parry_active = 0u;
            b->parry_target = -1;
            b->parry_ms = 0.0;
            if (t >= 0 && t < (int)m->mob_count && m->mobs[t].alive) {
                int dmg = WAH_BATTLE_MELEE_DMG_MIN +
                          (int)(ms_rand(b) % (uint32_t)(WAH_BATTLE_MELEE_DMG_MAX -
                                                        WAH_BATTLE_MELEE_DMG_MIN + 1));
                if (b->use_loadout && b->relic_armor_taken_pct != 0) {
                    dmg = pct_apply(dmg, b->relic_armor_taken_pct);
                    if (dmg < 1) {
                        dmg = 1;
                    }
                }
                /* T-0145: Терминатор — «Термо-броня»: −20% входящего урона. */
                if (b->use_loadout) {
                    int perk = wah_perk_param((int)b->perk_rank,
                                              (int)WAH_PERK_ARMOR_TAKEN_PCT);
                    if (perk != 0) {
                        dmg = pct_apply(dmg, perk);
                        if (dmg < 1) {
                            dmg = 1;
                        }
                    }
                    /* T-0145: Сангвинарная гвардия — промах парирования
                     * (пропущенный удар) сбрасывает мили-комбо. */
                    if (wah_perk_has((int)b->perk_rank, (int)WAH_PERK_MELEE_COMBO)) {
                        b->parry_combo = 0u;
                    }
                }
                b->mob_hits++;
                b->dmg_taken += (uint32_t)dmg;
                if (g != NULL) {
                    wah_combat_damage_apply(g, (uint32_t)dmg);
                }
            }
        }
    }

    /* Фазы волны: мобы идут по BFS и бьют в ближнем бою.
     * T-0100: засада (ambush_active) — мобы-засадники тоже ходят и бьют. */
    if (m->phase == WAH_WAVE_SPAWN || m->phase == WAH_WAVE_HUNT ||
        m->ambush_active) {
        for (i = 0; i < (int)m->mob_count; i++) {
            int mx;
            int my;
            int dx;
            int dy;

            if (!m->mobs[i].alive) {
                continue;
            }
            mx = (int)m->mobs[i].x;
            my = (int)m->mobs[i].y;
            dx = mx - px;
            if (dx < 0) {
                dx = -dx;
            }
            dy = my - py;
            if (dy < 0) {
                dy = -dy;
            }
            if (dx + dy == 1) {
                /* Соседний тайл: удар раз в 1.1 с, окно [B] 0.4 с. */
                b->atk_ms[i] += dt_ms;
                if (b->atk_ms[i] >= WAH_BATTLE_MELEE_INTERVAL_MS) {
                    b->atk_ms[i] -= WAH_BATTLE_MELEE_INTERVAL_MS;
                    if (!b->parry_active) {
                        b->parry_active = 1u;
                        b->parry_target = (int8_t)i;
                        b->parry_ms = WAH_BATTLE_PARRY_MS;
                    }
                }
                continue;
            }
            b->atk_ms[i] = 0.0;

            /* Ломает закрытую дверь: 3..5 ударов по 0.8 с. */
            if (b->door_bx[i] >= 0) {
                int di = wah_walk_door_at(w, (int)b->door_bx[i], (int)b->door_by[i]);

                if (di < 0 || !w->door_closed[di]) {
                    b->door_bx[i] = -1;
                    b->door_by[i] = -1;
                    b->door_hits[i] = 0u;
                    b->door_ms[i] = 0.0;
                } else {
                    b->door_ms[i] += dt_ms;
                    while (b->door_ms[i] >= WAH_BATTLE_DOOR_HIT_MS) {
                        b->door_ms[i] -= WAH_BATTLE_DOOR_HIT_MS;
                        b->door_hits[i]++;
                        if (b->door_hits[i] >= b->door_need[i]) {
                            w->door_closed[di] = 0u;
                            b->doors_broken++;
                            b->door_bx[i] = -1;
                            b->door_by[i] = -1;
                            b->door_hits[i] = 0u;
                            b->door_ms[i] = 0.0;
                            b->dist_ok = 0u;
                            break;
                        }
                    }
                    continue;
                }
            }

            b->step_ms[i] += dt_ms;
            if (b->step_ms[i] >= WAH_BATTLE_MOB_STEP_MS) {
                int W = (int)def->width;
                int cur = (int)b->dist[my * W + mx];
                int cx[4];
                int cy[4];
                int nc = 0;
                int free_c[4];
                int nf = 0;
                int k;

                b->step_ms[i] -= WAH_BATTLE_MOB_STEP_MS;
                if (cur <= 0 || cur >= (int)WAH_BATTLE_DIST_INF) {
                    b->step_ms[i] = 0.0;
                    continue;
                }
                for (k = 0; k < 4; k++) {
                    int nx = mx + (int)DX[k];
                    int ny = my + (int)DY[k];

                    if (nx < 0 || ny < 0 || nx >= W || ny >= (int)def->height) {
                        continue;
                    }
                    if ((int)b->dist[ny * W + nx] != cur - 1) {
                        continue;
                    }
                    cx[nc] = nx;
                    cy[nc] = ny;
                    nc++;
                }
                if (nc == 0) {
                    b->step_ms[i] = 0.0;
                    continue;
                }
                for (k = 0; k < nc; k++) {
                    if (mob_at(m, cx[k], cy[k]) < 0 && !(cx[k] == px && cy[k] == py)) {
                        free_c[nf++] = k;
                    }
                }
                if (nf == 0) {
                    /* Занятый тайл — ждать 0.2 с. */
                    b->waits++;
                    b->step_ms[i] = WAH_BATTLE_MOB_STEP_MS - WAH_BATTLE_MOB_WAIT_MS;
                    continue;
                }
                k = free_c[(nf > 1) ? (int)(ms_rand(b) % (uint32_t)nf) : 0];
                {
                    int tx = cx[k];
                    int ty = cy[k];
                    char tt = tile_of(def, tx, ty);

                    if (tt == '+' && w != NULL && wah_walk_door_closed(w, tx, ty)) {
                        b->door_bx[i] = (int8_t)tx;
                        b->door_by[i] = (int8_t)ty;
                        b->door_hits[i] = 0u;
                        b->door_ms[i] = 0.0;
                        if (b->door_need[i] < WAH_BATTLE_DOOR_HITS_MIN) {
                            b->door_need[i] =
                                (uint8_t)(WAH_BATTLE_DOOR_HITS_MIN +
                                          (int)(ms_rand(b) %
                                                (uint32_t)(WAH_BATTLE_DOOR_HITS_MAX -
                                                           WAH_BATTLE_DOOR_HITS_MIN + 1)));
                        }
                        b->step_ms[i] = 0.0;
                    } else {
                        m->mobs[i].x = (uint8_t)tx;
                        m->mobs[i].y = (uint8_t)ty;
                    }
                }
            }
        }

        /* T-0144: очередь (тяжёлый болтер) после ручного выстрела [B]. */
        if (b->burst_left > 0) {
            if (b->cooling || b->overheat_ms > 0.0) {
                b->burst_left = 0;
            } else {
                int range = b->use_loadout ? b->w_range : WAH_BATTLE_RANGE_TILES;
                int step = (b->use_loadout && b->w_burst_ms > 0) ? b->w_burst_ms
                                                                 : (int)WAH_BATTLE_BEAM_PERIOD_MS;

                b->burst_ms -= dt_ms;
                while (b->burst_left > 0 && b->burst_ms <= 0.0) {
                    int best = find_shot_target(b, m, px, py, range);

                    if (best < 0) {
                        b->burst_left = 0;
                        break;
                    }
                    fire_shot(b, m, g, best, (int)b->burst_acc);
                    b->burst_left--;
                    b->burst_ms += (double)step;
                    if (b->overheat_ms > 0.0) {
                        b->burst_left = 0;
                        break;
                    }
                }
            }
        }
    }

    /* T-0144: прицел-ползунок — только при цели в LOS/радиусе (не в мили-зоне). */
    {
        int range = b->use_loadout ? b->w_range : WAH_BATTLE_RANGE_TILES;
        int best = find_shot_target(b, m, px, py, range);

        b->aim_target = (int8_t)best;
        b->aim_active = (best >= 0) ? 1u : 0u;
        if (b->aim_active) {
            b->aim_ms += dt_ms;
            while (b->aim_ms >= 2.0 * WAH_BATTLE_AIM_MS) {
                b->aim_ms -= 2.0 * WAH_BATTLE_AIM_MS;
            }
        } else {
            b->aim_ms = 0.0;
        }
    }

    b->prev_phase = (uint8_t)m->phase;
}
