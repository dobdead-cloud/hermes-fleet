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

static void wave_reset(wah_battle *b)
{
    int i;

    for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
        b->hp[i] = 0u;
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
    b->mob_seen = 0u;
    b->parry_active = 0u;
    b->parry_target = -1;
    b->parry_ms = 0.0;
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

static int auto_shot(wah_battle *b, wah_mission *m, struct wah_game *g, int px,
                     int py)
{
    int i;
    int best = -1;
    uint32_t best_d = 0u;
    uint32_t r2 = (uint32_t)WAH_BATTLE_RANGE_TILES * (uint32_t)WAH_BATTLE_RANGE_TILES;
    int dmg;
    int crit;

    for (i = 0; i < (int)m->mob_count; i++) {
        int dx;
        int dy;
        uint32_t d2;

        if (!m->mobs[i].alive || !b->vis[i]) {
            continue;
        }
        dx = (int)m->mobs[i].x - px;
        dy = (int)m->mobs[i].y - py;
        d2 = (uint32_t)(dx * dx + dy * dy);
        if (d2 > r2) {
            continue; /* вне радиуса ствола */
        }
        if (best < 0 || d2 < best_d) {
            best = i;
            best_d = d2;
        }
    }
    if (best < 0) {
        return 0; /* нет цели — ствол остаётся заряженным */
    }
    crit = (b->vis_ms[best] <= WAH_BATTLE_CRIT_MS) ? 1 : 0;
    dmg = weapon_damage(g);
    if (crit) {
        dmg *= 2;
        b->crits++;
    }
    b->shots++;
    b->shot_hits++;
    b->shot_x = (int8_t)m->mobs[best].x;
    b->shot_y = (int8_t)m->mobs[best].y;
    b->shot_flash_ms = 150.0;
    hit_mob(b, m, best, dmg);
    b->heat += (double)weapon_heat(g);
    if (b->heat >= WAH_BATTLE_HEAT_MAX) {
        b->heat = WAH_BATTLE_HEAT_MAX;
        b->overheat_ms = WAH_BATTLE_OVERHEAT_MS;
        b->overheats++;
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
    b->melee_hits++;
    hit_mob(b, m, t, weapon_damage(g));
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

    /* Новая волна: сброс состояния по мобам. */
    if (m->phase == WAH_WAVE_SPAWN && b->prev_phase != WAH_WAVE_SPAWN) {
        wave_reset(b);
    }
    /* Спавн по одному: инициализируем новых мобов. */
    for (i = (int)b->mob_seen; i < (int)m->mob_count; i++) {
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
        b->heat -= rate * dt_ms / 1000.0;
        if (b->heat < 0.0) {
            b->heat = 0.0;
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
                b->mob_hits++;
                b->dmg_taken += (uint32_t)dmg;
                if (g != NULL) {
                    wah_combat_damage_apply(g, (uint32_t)dmg);
                }
            }
        }
    }

    /* Фазы волны: мобы идут по BFS и бьют в ближнем бою. */
    if (m->phase == WAH_WAVE_SPAWN || m->phase == WAH_WAVE_HUNT) {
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

        /* Автоогонь: ближайший в LOS и радиусе, пока рядом враг — молчит. */
        if (!b->cooling && b->overheat_ms <= 0.0 &&
            !wah_battle_adjacent(m, px, py)) {
            b->beam_ms += dt_ms;
            while (b->beam_ms >= WAH_BATTLE_BEAM_PERIOD_MS) {
                if (!auto_shot(b, m, g, px, py)) {
                    b->beam_ms = WAH_BATTLE_BEAM_PERIOD_MS; /* ствол готов */
                    break;
                }
                b->beam_ms -= WAH_BATTLE_BEAM_PERIOD_MS;
                if (b->overheat_ms > 0.0) {
                    b->beam_ms = 0.0;
                    break;
                }
            }
        }
    }

    b->prev_phase = (uint8_t)m->phase;
}
