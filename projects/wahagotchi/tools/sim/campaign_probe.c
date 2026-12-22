/* Харнесс тестирования кампании «Вахагочи» (T-0093, TESTPLAN.md).
 *
 * Линкует ядро (core, все .c) и вшитые карты кампании (tools/emu/maps_embed.c),
 * без SDL. Гоняет 10 рангов × 6 карт × N сидов детерминированным ботом:
 *   ./build/campaign_probe --seeds 50 > reports/T-0093.json
 *   ./build/campaign_probe --selftest
 *
 * Бот (один для всех): BFS к текущей цели миссии (улей/объект/маркеры → exit),
 * двери [B] открыть / шаг / закрыть за собой, охлаждение heat≥80 вкл / ≤20 выкл,
 * [B] в окне ближнего боя. Правила/карты не меняет — только измерения.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "combat.h"
#include "game.h"
#include "loadout.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "mapwalk.h"
#include "model.h"
#include "maps_embed.h"

#define CP_DT_MS 100.0
#define CP_TIMEOUT_MS 900000.0 /* 15 мин игрового времени на миссию */
#define CP_SEED_BASE 1000
#define CP_MAX_SEEDS 200

#define CP_RANKS 10
#define CP_MAPS 6

static const char *const CP_MAP_IDS[CP_MAPS] = {
    "tut3", "cm1", "orig4", "cmp01", "cmp03", "cm5"
};
static const char *const CP_RANK_IDS[CP_RANKS] = {
    "scout", "devastator", "stormtrooper", "tactical", "sergeant",
    "terminator", "guard", "death_company", "dread_furioso", "dread_lib"
};
/* Старт ранга по SPEC §4 (ступени 1–7 = 1/3/6/9/12/15/18); Рота/Дредноут —
 * отдельные ранги, взяты ближайшие ступени (Рота — Терминатор, Дред — Гвардия). */
static const int CP_RANK_LEVEL[CP_RANKS] = { 1, 3, 6, 9, 12, 15, 18, 15, 18, 18 };

typedef struct {
    int success;
    int died;
    int timeout;
    int stuck;
    int blocked; /* упёрся в дверь: [B] на двери переключает её и не шагает вперёд */
    double time_ms;
    int waves_started;
    int waves_empty;
    int waves_cleared;
    int kills;
    int hp_in;
    int ar_in;
    int hp_out;
    int ar_out;
    int hp_max;
    int ar_max;
    int hp_dmg;
    int ar_dmg;
    int th_in;
    int th_out;
    int th_centi_out; /* T-0095: TH в сотых (th*100+frac), как в бою за фраг */
    int rg_in;
    int rg_out;
    int level_in;
    int level_out;
    int xp_in;
    int xp_out;
    int req;
    int relic;
    int objects_taken;
    int reward_req; /* T-0095: награда за миссию (реквизиция/XP) */
    int reward_xp;
    int wave_timeouts; /* T-0095: волн сброшено по таймауту HUNT */
    int mission_kills; /* T-0095: убито мобов (счётчик миссии) */
} cp_run;

typedef struct {
    cp_run runs[CP_MAX_SEEDS];
    int n;
    int success;
    int died;
    int timeout;
    int stuck;
    int blocked;
    double time_med;
    double time_mean;
    double hp_out;
    double ar_out;
    double hp_pct;
    double ar_pct;
    double req;
    double relic;
    double waves_started;
    double waves_empty;
    double waves_cleared;
    double wave_timeouts;
    double kills;
    double objects;
    double hp_dmg;
    double ar_dmg;
    double th_out;
    double th_centi_out;
    double rg_out;
} cp_combo;

static cp_combo CP_COMBOS[CP_RANKS * CP_MAPS];

static const int DX4[4] = { 0, 1, 0, -1 };
static const int DY4[4] = { -1, 0, 1, 0 };

static int popcount16(unsigned v)
{
    int n = 0;
    while (v != 0u) {
        n += (int)(v & 1u);
        v >>= 1;
    }
    return n;
}

/* ===== Цели миссии и BFS бота ===== */

typedef struct {
    int x[64];
    int y[64];
    int n;
} cp_cells;

static int cp_passable(const wah_map_def *def, int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)def->width || y >= (int)def->height) {
        return 0;
    }
    return def->rows[y * (int)def->width + x] != '#';
}

static void cp_add_cell(cp_cells *c, const wah_map_def *def, int x, int y)
{
    if (c->n >= 64 || !cp_passable(def, x, y)) {
        return;
    }
    c->x[c->n] = x;
    c->y[c->n] = y;
    c->n++;
}

static void cp_add_zone(const cp_cells *src_zone, const wah_map_def *def, int kind,
                        cp_cells *out)
{
    int x;
    int y;
    int zi;
    (void)src_zone;

    for (zi = 0; zi < (int)def->zone_count; zi++) {
        const wah_map_zone *z = &def->zones[zi];
        if (z->kind != (uint8_t)kind || z->w == 0u || z->h == 0u) {
            continue;
        }
        for (y = (int)z->y; y < (int)z->y + (int)z->h; y++) {
            for (x = (int)z->x; x < (int)z->x + (int)z->w; x++) {
                cp_add_cell(out, def, x, y);
            }
        }
    }
}

/* Кандидаты-цели: exit при открытом выходе, иначе цель миссии. */
static void cp_mission_targets(const wah_map_def *def, const wah_mission *m,
                               cp_cells *out)
{
    int i;

    out->n = 0;
    if (wah_mission_exit_open(m)) {
        cp_add_zone(NULL, def, WAH_MAP_ZONE_EXIT, out);
        return;
    }
    switch (m->goal) {
    case WAH_GOAL_SEAL_EXIT:
        if (m->seal_uses_rooms) {
            cp_add_zone(NULL, def, WAH_MAP_ZONE_ROOM, out);
        } else {
            for (i = 0; i < (int)def->width * (int)def->height; i++) {
                if (def->rows[i] == '!') {
                    cp_add_cell(out, def, i % (int)def->width, i / (int)def->width);
                }
            }
        }
        break;
    case WAH_GOAL_MARKERS_EXIT:
        for (i = 0; i < (int)m->markers_need && i < (int)def->object_count; i++) {
            if (!wah_mission_object_taken(m, i)) {
                cp_add_cell(out, def, (int)def->objects[i].x, (int)def->objects[i].y);
            }
        }
        break;
    case WAH_GOAL_OBJECT_EXIT:
        if (!m->object_taken && def->object_count > 0u) {
            cp_add_cell(out, def, (int)def->objects[0].x, (int)def->objects[0].y);
        }
        break;
    default:
        break;
    }
}

/* Многоисточниковый BFS от целей: dist[y*W+x] = шагов до ближайшей цели (255 — нет). */
static int cp_bfs(const wah_map_def *def, const cp_cells *targets, uint8_t *dist,
                  uint16_t *queue)
{
    int W = (int)def->width;
    int H = (int)def->height;
    int head = 0;
    int tail = 0;
    int i;

    memset(dist, 0xFF, (size_t)(W * H));
    for (i = 0; i < targets->n; i++) {
        int idx = targets->y[i] * W + targets->x[i];
        if (dist[idx] != 0xFFu) {
            continue;
        }
        dist[idx] = 0u;
        queue[tail++] = (uint16_t)idx;
    }
    while (head < tail) {
        int cur = (int)queue[head++];
        int cx = cur % W;
        int cy = cur / W;
        int k;

        for (k = 0; k < 4; k++) {
            int nx = cx + DX4[k];
            int ny = cy + DY4[k];
            int ni;

            if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                continue;
            }
            if (def->rows[ny * W + nx] == '#') {
                continue; /* закрытая дверь проходима для бота (откроет [B]) */
            }
            ni = ny * W + nx;
            if (dist[ni] != 0xFFu) {
                continue;
            }
            if ((int)dist[cur] >= 254) {
                continue;
            }
            dist[ni] = (uint8_t)(dist[cur] + 1u);
            queue[tail++] = (uint16_t)ni;
        }
    }
    return targets->n;
}

/* Один тик решений бота. 1 — действие сделано/ожидание, 0 — бот упёрся. */
static int cp_bot_act(const wah_map_def *def, wah_walk *w, wah_mission *m,
                      wah_battle *b, wah_game *g, uint8_t *dist, uint16_t *queue,
                      cp_cells *cand, int trace, int door_bypass)
{
    int W = (int)def->width;
    int cur;
    int nd;
    int k;
    int dir_needed = -1;

    /* Охлаждение: heat >= 80 — «ОХЛАДИТЬ» вкл, <= 20 — выкл. */
    if (!b->cooling && b->heat >= 80.0) {
        (void)wah_battle_toggle_cooling(b);
    } else if (b->cooling && b->heat <= 20.0) {
        (void)wah_battle_toggle_cooling(b);
    }

    /* Ближний бой: [B] в окне 0.4 с. */
    if ((m->phase == WAH_WAVE_HUNT || m->phase == WAH_WAVE_SPAWN) && b->parry_active) {
        (void)wah_battle_press_b(b, m, g);
    }

    if (m->phase != WAH_WAVE_IDLE || m->mission_done || w->stepping) {
        return 1;
    }

    /* Взаимодействие на текущем тайле (улей/маркер/реликвия). */
    if (wah_mission_interact(m, (int)w->x, (int)w->y)) {
        if (trace) {
            printf("TRACE interact at %d,%d goal=%d sealed=%d markers=%d/%d obj=%d\n",
                   (int)w->x, (int)w->y, (int)m->goal, (int)m->sealed,
                   (int)m->markers_taken, (int)m->markers_need, (int)m->object_taken);
        }
        return 1;
    }

    cp_mission_targets(def, m, cand);
    if (cand->n == 0) {
        if (trace) {
            printf("TRACE no targets at %d,%d goal=%d\n", (int)w->x, (int)w->y,
                   (int)m->goal);
        }
        return 0;
    }
    if (cp_bfs(def, cand, dist, queue) == 0) {
        return 0;
    }
    cur = (int)w->y * W + (int)w->x;
    nd = (int)dist[cur];
    if (nd == 0 || nd == 255) {
        if (trace) {
            printf("TRACE dead-end at %d,%d dir=%d nd=%d goal=%d cand0=%d,%d "
                   "exit_open=%d\n", (int)w->x, (int)w->y, (int)w->dir, nd,
                   (int)m->goal, cand->x[0], cand->y[0], wah_mission_exit_open(m));
        }
        return 0; /* на цели, но взаимодействия нет; либо цель недостижима */
    }
    for (k = 0; k < 4; k++) {
        int nx = (int)w->x + DX4[k];
        int ny = (int)w->y + DY4[k];
        if (nx < 0 || ny < 0 || nx >= (int)def->width || ny >= (int)def->height) {
            continue;
        }
        if ((int)dist[ny * W + nx] == nd - 1) {
            dir_needed = k;
            break;
        }
    }
    if (dir_needed < 0) {
        return 0;
    }
    if ((int)w->dir != dir_needed) {
        int delta = (dir_needed - (int)w->dir) & 3;
        (void)wah_walk_turn(w, (delta == 3) ? -1 : 1);
        return 1;
    }
    /* T-0095: дверь больше не ловушка — [B] с тайла двери шагает вперёд,
     * [B] у закрытой двери открывает и шагает. Обход (--bypass) больше не
     * нужен, флаг оставлен для совместимости: честный ввод проходит двери
     * сам. Закрывать за собой бот не обязан (открытая дверь проходима). */
    (void)door_bypass;
    (void)wah_walk_press_b(w); /* дверь впереди/на двери: шаг вперёд */
    return 1;
}

/* ===== Один прогон ===== */

static void cp_run_one(int rank, int map_idx, uint32_t seed, cp_run *out, int trace,
                       int door_bypass)
{
    const wah_map_def *def = emu_map_find(CP_MAP_IDS[map_idx]);
    wah_game g;
    wah_walk w;
    wah_mission m;
    wah_battle b;
    wah_loadout lo;
    wah_relic_effect re;
    uint8_t dist[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    uint16_t queue[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    static cp_cells cand;
    double t = 0.0;

    memset(out, 0, sizeof(*out));
    out->relic = -1;
    memset(&g, 0, sizeof(g));
    game_init(&g, (uint64_t)seed, 0u);
    g.marine.rank = (uint8_t)rank;
    g.marine.level = (uint8_t)CP_RANK_LEVEL[rank];
    g.marine.xp = wah_level_xp_for(g.marine.level);
    g.marine.hp = wah_max_hp(&g.progress, &g.marine);
    g.marine.armor = wah_max_armor(&g.progress, &g.marine);
    g.marine.thirst = 0u;
    g.marine.rage = 0u;
    g.marine.thirstFrac = 0u;
    g.marine.rageFrac = 0u;
    g.progress.requisitionPoints = 0u;

    out->hp_in = (int)g.marine.hp;
    out->ar_in = (int)g.marine.armor;
    out->hp_max = (int)wah_max_hp(&g.progress, &g.marine);
    out->ar_max = (int)wah_max_armor(&g.progress, &g.marine);
    out->th_in = (int)g.marine.thirst;
    out->rg_in = (int)g.marine.rage;
    out->level_in = (int)g.marine.level;
    out->xp_in = (int)g.marine.xp;

    if (def == NULL || !wah_walk_init(&w, def)) {
        out->stuck = 1;
        return;
    }
    (void)wah_mission_init(&m, def, 0, (uint32_t)(seed ^ 0x9E3779B9u));
    wah_battle_init(&b, def, (uint32_t)(seed ^ 0xA5A5A5A5u));
    wah_loadout_default(&lo, rank);
    wah_loadout_relic_effect(&g.progress, -1, &re);
    wah_battle_apply_loadout(&b, &lo, &re);

    while (t < CP_TIMEOUT_MS) {
        int ok;

        wah_walk_update(&w, CP_DT_MS);
        wah_mission_update(&m, CP_DT_MS, (int)w.x, (int)w.y);
        wah_battle_update(&b, &m, &w, &g, CP_DT_MS, (int)w.x, (int)w.y);
        t += CP_DT_MS;
        if (m.mission_done) {
            wah_mission_reward rw;

            /* T-0095: награда за миссию — как в эмуляторе (req/xp/relic). */
            if (wah_mission_grant_reward(&m, &g, &rw)) {
                out->relic = rw.relic;
            }
            out->reward_req = rw.req;
            out->reward_xp = rw.xp;
            out->success = 1;
            break;
        }
        if (g.marine.hp == 0u) {
            out->died = 1;
            break;
        }
        ok = cp_bot_act(def, &w, &m, &b, &g, dist, queue, &cand, trace, door_bypass);
        if (trace && ((int)t % 5000) == 0) {
            int mi;
            printf("TRACE t=%.0f xy=%d,%d dir=%d phase=%d hp=%u ar=%u goal=%d "
                   "kills=%u shots=%u mobs=%d/%d\n",
                   t, (int)w.x, (int)w.y, (int)w.dir, (int)m.phase,
                   (unsigned)g.marine.hp, (unsigned)g.marine.armor, (int)m.goal,
                   (unsigned)b.kills, (unsigned)b.shots, (int)m.wave_alive,
                   (int)m.mob_count);
            for (mi = 0; mi < (int)m.mob_count; mi++) {
                if (m.mobs[mi].alive) {
                    printf("  mob %d at %d,%d hp=%u dist=%u\n", mi, (int)m.mobs[mi].x,
                           (int)m.mobs[mi].y, (unsigned)b.hp[mi],
                           (unsigned)b.dist[(int)m.mobs[mi].y * (int)def->width +
                                            (int)m.mobs[mi].x]);
                }
            }
        }
        if (ok == 2) {
            out->blocked = 1;
            break;
        }
        if (ok == 0) {
            out->stuck = 1;
            break;
        }
    }
    if (!out->success && !out->died && !out->stuck && !out->blocked) {
        out->timeout = 1;
    }
    out->time_ms = t;
    out->waves_started = (int)m.waves_started;
    out->waves_empty = (int)m.waves_empty;
    out->waves_cleared = (int)m.waves_cleared;
    out->kills = (int)b.kills;
    out->hp_out = (int)g.marine.hp;
    out->ar_out = (int)g.marine.armor;
    out->hp_dmg = out->hp_in - out->hp_out;
    out->ar_dmg = out->ar_in - out->ar_out;
    out->th_out = (int)g.marine.thirst;
    out->th_centi_out = (int)g.marine.thirst * 100 + (int)g.marine.thirstFrac;
    out->rg_out = (int)g.marine.rage;
    out->level_out = (int)g.marine.level;
    out->xp_out = (int)g.marine.xp;
    out->req = (int)g.progress.requisitionPoints;
    out->objects_taken = popcount16((unsigned)m.objects_got);
    out->wave_timeouts = (int)m.wave_timeouts;
    out->mission_kills = (int)m.kills;
}

/* ===== Сводки ===== */

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x < y) ? -1 : ((x > y) ? 1 : 0);
}

static void cp_aggregate(cp_combo *c)
{
    double times[CP_MAX_SEEDS];
    int nt = 0;
    int i;
    double sp = 0.0;
    double sp2 = 0.0;
    double sd = 0.0;

    c->success = 0;
    c->died = 0;
    c->timeout = 0;
    c->stuck = 0;
    c->blocked = 0;
    c->hp_out = 0.0;
    c->ar_out = 0.0;
    c->hp_pct = 0.0;
    c->ar_pct = 0.0;
    c->req = 0.0;
    c->relic = 0.0;
    c->waves_started = 0.0;
    c->waves_empty = 0.0;
    c->waves_cleared = 0.0;
    c->wave_timeouts = 0.0;
    c->kills = 0.0;
    c->objects = 0.0;
    c->hp_dmg = 0.0;
    c->ar_dmg = 0.0;
    c->th_out = 0.0;
    c->th_centi_out = 0.0;
    c->rg_out = 0.0;
    c->time_med = 0.0;
    c->time_mean = 0.0;
    for (i = 0; i < c->n; i++) {
        const cp_run *r = &c->runs[i];
        c->success += r->success;
        c->died += r->died;
        c->timeout += r->timeout;
        c->stuck += r->stuck;
        c->blocked += r->blocked;
        sp += (double)r->hp_out;
        sp2 += (double)r->ar_out;
        sd += (double)r->hp_dmg;
        c->ar_dmg += (double)r->ar_dmg;
        c->hp_pct += (r->hp_max > 0) ? (100.0 * (double)r->hp_out / (double)r->hp_max) : 0.0;
        c->ar_pct += (r->ar_max > 0) ? (100.0 * (double)r->ar_out / (double)r->ar_max) : 0.0;
        c->req += (double)r->req;
        c->relic += (r->relic >= 0) ? 1.0 : 0.0;
        c->waves_started += (double)r->waves_started;
        c->waves_empty += (double)r->waves_empty;
        c->waves_cleared += (double)r->waves_cleared;
        c->wave_timeouts += (double)r->wave_timeouts;
        c->kills += (double)r->kills;
        c->objects += (double)r->objects_taken;
        c->th_out += (double)r->th_out;
        c->th_centi_out += (double)r->th_centi_out;
        c->rg_out += (double)r->rg_out;
        if (r->success) {
            times[nt++] = r->time_ms;
        }
    }
    if (c->n > 0) {
        c->hp_out = sp / (double)c->n;
        c->ar_out = sp2 / (double)c->n;
        c->hp_dmg = sd / (double)c->n;
        c->ar_dmg /= (double)c->n;
        c->hp_pct /= (double)c->n;
        c->ar_pct /= (double)c->n;
        c->req /= (double)c->n;
        c->relic /= (double)c->n;
        c->waves_started /= (double)c->n;
        c->waves_empty /= (double)c->n;
        c->waves_cleared /= (double)c->n;
        c->wave_timeouts /= (double)c->n;
        c->kills /= (double)c->n;
        c->objects /= (double)c->n;
        c->th_out /= (double)c->n;
        c->th_centi_out /= (double)c->n;
        c->rg_out /= (double)c->n;
    }
    if (nt > 0) {
        int j;
        double sum = 0.0;
        qsort(times, (size_t)nt, sizeof(double), cmp_double);
        for (j = 0; j < nt; j++) {
            sum += times[j];
        }
        c->time_mean = sum / (double)nt;
        c->time_med = (nt % 2 == 1) ? times[nt / 2]
                                    : 0.5 * (times[nt / 2 - 1] + times[nt / 2]);
    }
}

static double cp_pct(int num, int den)
{
    return (den > 0) ? (100.0 * (double)num / (double)den) : 0.0;
}

static void cp_print_combo(const cp_combo *c, int rank, int map_idx, FILE *f)
{
    fprintf(f,
            "    {\"rank\": \"%s\", \"map\": \"%s\", \"mission\": %d, \"n\": %d, "
            "\"success\": %d, \"success_pct\": %.2f, \"died\": %d, \"died_pct\": %.2f, "
            "\"timeout\": %d, \"stuck\": %d, \"blocked\": %d, "
            "\"time_med_ms\": %.0f, \"time_mean_ms\": %.0f, "
            "\"hp_out\": %.1f, \"ar_out\": %.1f, \"hp_pct\": %.1f, \"ar_pct\": %.1f, "
            "\"hp_dmg\": %.1f, \"ar_dmg\": %.1f, "
            "\"th_out\": %.1f, \"rg_out\": %.1f, "
            "\"th_centi_out\": %.0f, "
            "\"req\": %.2f, \"relic_rate\": %.2f, "
            "\"waves_started\": %.2f, \"waves_empty\": %.2f, \"waves_cleared\": %.2f, "
            "\"wave_timeouts\": %.2f, "
            "\"kills\": %.2f, \"frags\": %.2f, \"objects\": %.2f}",
            CP_RANK_IDS[rank], CP_MAP_IDS[map_idx], map_idx + 1, c->n, c->success,
            cp_pct(c->success, c->n), c->died, cp_pct(c->died, c->n), c->timeout,
            c->stuck, c->blocked, c->time_med, c->time_mean, c->hp_out, c->ar_out, c->hp_pct,
            c->ar_pct, c->hp_dmg, c->ar_dmg, c->th_out, c->rg_out, c->th_centi_out, c->req, c->relic,
            c->waves_started, c->waves_empty, c->waves_cleared, c->wave_timeouts, c->kills,
            c->kills, c->objects);
}

static void cp_print_group(const cp_combo *combos, int rank, int map_idx,
                           const char *kind, FILE *f)
{
    int n = 0;
    int succ = 0;
    int died = 0;
    int to = 0;
    int st = 0;
    int bl = 0;
    double hp = 0.0;
    double ar = 0.0;
    double hpp = 0.0;
    double arp = 0.0;
    double req = 0.0;
    double rel = 0.0;
    double ws = 0.0;
    double we = 0.0;
    double wc = 0.0;
    double kills = 0.0;
    double obj = 0.0;
    double times[CP_MAX_SEEDS * CP_MAPS * CP_RANKS];
    int nt = 0;
    int i;
    int j;
    double tsum = 0.0;
    double tmed = 0.0;

    for (i = 0; i < CP_RANKS; i++) {
        if (rank >= 0 && i != rank) {
            continue;
        }
        for (j = 0; j < CP_MAPS; j++) {
            const cp_combo *c = &combos[i * CP_MAPS + j];
            if (map_idx >= 0 && j != map_idx) {
                continue;
            }
            n += c->n;
            succ += c->success;
            died += c->died;
            to += c->timeout;
            st += c->stuck;
            bl += c->blocked;
            hp += c->hp_out * c->n;
            ar += c->ar_out * c->n;
            hpp += c->hp_pct * c->n;
            arp += c->ar_pct * c->n;
            req += c->req * c->n;
            rel += c->relic * c->n;
            ws += c->waves_started * c->n;
            we += c->waves_empty * c->n;
            wc += c->waves_cleared * c->n;
            kills += c->kills * c->n;
            obj += c->objects * c->n;
            {
                int r;
                for (r = 0; r < c->n; r++) {
                    if (c->runs[r].success && nt < (int)(sizeof(times) / sizeof(times[0]))) {
                        times[nt++] = c->runs[r].time_ms;
                    }
                }
            }
        }
    }
    if (n > 0) {
        hp /= (double)n;
        ar /= (double)n;
        hpp /= (double)n;
        arp /= (double)n;
        req /= (double)n;
        rel /= (double)n;
        ws /= (double)n;
        we /= (double)n;
        wc /= (double)n;
        kills /= (double)n;
        obj /= (double)n;
    }
    if (nt > 0) {
        qsort(times, (size_t)nt, sizeof(double), cmp_double);
        for (i = 0; i < nt; i++) {
            tsum += times[i];
        }
        tmed = (nt % 2 == 1) ? times[nt / 2] : 0.5 * (times[nt / 2 - 1] + times[nt / 2]);
    }
    fprintf(f,
            "    {\"%s\": \"%s\", \"n\": %d, \"success\": %d, \"success_pct\": %.2f, "
            "\"died\": %d, \"died_pct\": %.2f, \"timeout\": %d, \"stuck\": %d, "
            "\"blocked\": %d, \"blocked_pct\": %.2f, "
            "\"time_med_ms\": %.0f, \"time_mean_ms\": %.0f, "
            "\"hp_out\": %.1f, \"ar_out\": %.1f, \"hp_pct\": %.1f, \"ar_pct\": %.1f, "
            "\"req\": %.2f, \"relic_rate\": %.2f, "
            "\"waves_started\": %.2f, \"waves_empty\": %.2f, \"waves_cleared\": %.2f, "
            "\"kills\": %.2f, \"objects\": %.2f}",
            kind, (rank >= 0) ? CP_RANK_IDS[rank] : CP_MAP_IDS[map_idx], n, succ,
            cp_pct(succ, n), died, cp_pct(died, n), to, st, bl, cp_pct(bl, n), tmed,
            (nt > 0) ? tsum / (double)nt : 0.0, hp, ar, hpp, arp, req, rel, ws, we, wc,
            kills, obj);
}

/* ===== Самотест ===== */

static int cp_selftest(void)
{
    int fails = 0;
    int checks = 0;
    int rank;
    int map_idx;
    uint8_t dist[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    uint16_t queue[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    cp_cells cand;
    cp_run a;
    cp_run b;

#define CP_CHECK(cond, msg)                                                        \
    do {                                                                           \
        checks++;                                                                  \
        if (!(cond)) {                                                             \
            fails++;                                                               \
            printf("FAIL: %s (line %d)\n", msg, __LINE__);                         \
        }                                                                          \
    } while (0)

    for (map_idx = 0; map_idx < CP_MAPS; map_idx++) {
        const wah_map_def *def = emu_map_find(CP_MAP_IDS[map_idx]);
        CP_CHECK(def != NULL, "карта кампании вшита");
        if (def != NULL) {
            wah_mission m;
            CP_CHECK(wah_mission_default_no(def->id) == map_idx + 1,
                     "номер миссии по таблице кампании");
            CP_CHECK(wah_mission_init(&m, def, 0, 7u) == 1, "mission_init");
            cp_mission_targets(def, &m, &cand);
            CP_CHECK(cand.n > 0, "у миссии есть тайл-цель");
            CP_CHECK(cp_bfs(def, &cand, dist, queue) == cand.n, "BFS от целей");
            /* T-0095: лимит дверей 256 — все '+' карты на месте (cm5 — 186). */
            {
                wah_walk w;
                int di;
                int doors = 0;
                for (di = 0; di < (int)def->width * (int)def->height; di++) {
                    if (def->rows[di] == '+') {
                        doors++;
                    }
                }
                CP_CHECK(wah_walk_init(&w, def) == 1, "walk_init для счёта дверей");
                CP_CHECK((int)w.door_count == doors && (int)w.door_count <=
                                                            (int)WAH_MAP_MAX_DOORS,
                         "все двери карты загружены (лимит 256)");
            }
        }
    }
    for (rank = 0; rank < CP_RANKS; rank++) {
        wah_loadout lo;
        wah_progress p;
        wah_relic_effect re;
        wah_battle b;
        const wah_map_def *def = emu_map_find("tut3");
        wah_progress_init(&p);
        wah_loadout_default(&lo, rank);
        CP_CHECK(lo.rank == (uint8_t)rank &&
                         (lo.w[WAH_LSLOT_MAIN] >= 0 || lo.w[WAH_LSLOT_PISTOL] >= 0 ||
                          lo.w[WAH_LSLOT_MELEE] >= 0),
                 "набор по умолчанию для ранга");
        wah_loadout_relic_effect(&p, -1, &re);
        if (def != NULL) {
            wah_battle_init(&b, def, 3u);
            wah_battle_apply_loadout(&b, &lo, &re);
            CP_CHECK(b.use_loadout == 1u &&
                             (b.w_damage > 0 || b.w_melee_damage > 0),
                     "сбор дошёл до боя (урон > 0)");
            CP_CHECK(b.dc_dmg_x15 == ((rank == 7) ? 1u : 0u),
                     "Рота Смерти x1.5 только у ранга 7");
        }
    }
    /* Детерминизм и завершимость: tut3 на Скауте, сид 1000. */
    cp_run_one(0, 0, 1000u, &a, 0, 0);
    cp_run_one(0, 0, 1000u, &b, 0, 0);
    CP_CHECK(a.stuck == 0, "tut3 Скаут сид 1000 — бот не застрял (честный ввод)");
    CP_CHECK(a.blocked == 0, "tut3 дверь больше не ловушка (blocked=0)");
    CP_CHECK(a.success + a.died + a.timeout + a.blocked == 1,
             "tut3 исход классифицирован (честный ввод)");
    CP_CHECK(a.success == 1 && a.died == 0,
             "tut3 Скаут сид 1000 — честный ввод проходит миссию 1");
    CP_CHECK(a.req >= 20 && a.req <= 80, "награда за миссию: реквизиция 20..80");
    CP_CHECK(a.xp_out > a.xp_in, "награда за миссию: XP вырос");
    CP_CHECK(a.relic >= 0, "награда за миссию: реликвия выдана");
    CP_CHECK(a.time_ms == b.time_ms && a.kills == b.kills && a.hp_out == b.hp_out,
             "детерминизм: тот же сид — тот же результат");
    cp_run_one(0, 0, 1000u, &a, 0, 1);
    cp_run_one(0, 0, 1000u, &b, 0, 1);
    CP_CHECK(a.success == 1 && a.died == 0, "tut3 Скаут сид 1000 — --bypass даёт тот же исход");
    CP_CHECK(a.time_ms > 0.0 && a.time_ms <= CP_TIMEOUT_MS, "tut3 время в пределах");
    CP_CHECK(a.time_ms == b.time_ms && a.kills == b.kills && a.hp_out == b.hp_out,
             "детерминизм с --bypass");
    cp_run_one(0, 1, 1000u, &a, 0, 1);
    CP_CHECK(a.stuck == 0, "cm1 Скаут сид 1000 — бот не застрял (логика бота)");
    CP_CHECK(a.success + a.died + a.timeout + a.blocked == 1,
             "cm1 исход классифицирован");
    /* T-0095: спавн-точки в стенах — моб всё равно встаёт на пол (BFS-фолбэк). */
    {
        const wah_map_def *def = emu_map_find("tut3");
        wah_mission m;
        int i;
        int mm;
        int wall = 0;
        int saw_mob = 0;

        if (def != NULL) {
            CP_CHECK(wah_mission_init(&m, def, 0, 7u) == 1, "mission_init tut3 (спавн)");
            m.timer_ms = 0.0;
            for (i = 0; i < 4000; i++) {
                wah_mission_update(&m, 100.0, -1, -1);
                for (mm = 0; mm < (int)m.mob_count; mm++) {
                    if (m.mobs[mm].alive) {
                        char t = def->rows[(int)m.mobs[mm].y * (int)def->width +
                                           (int)m.mobs[mm].x];
                        saw_mob = 1;
                        if (t == '#') {
                            wall++;
                        }
                    }
                }
                if (saw_mob && m.wave_spawned >= m.wave_total &&
                    m.phase != WAH_WAVE_SPAWN) {
                    break;
                }
            }
            CP_CHECK(saw_mob == 1, "волна заспавнила моба");
            CP_CHECK(wall == 0, "спавн не в стене (BFS-фолбэк на пол)");
        }
    }
    /* T-0095: таймаут HUNT — моб недостижим, волна сбрасывается за 25 с. */
    {
        const wah_map_def *def = emu_map_find("tut3");
        wah_mission m;
        int i;

        if (def != NULL) {
            CP_CHECK(wah_mission_init(&m, def, 0, 11u) == 1, "mission_init tut3 (таймаут)");
            m.phase = WAH_WAVE_HUNT;
            m.wave_total = 1u;
            m.wave_spawned = 1u;
            m.wave_alive = 1u;
            m.mob_count = 1u;
            m.mobs[0].alive = 1u;
            m.mobs[0].x = 0u;
            m.mobs[0].y = 0u; /* в стене */
            for (i = 0; i < 260; i++) {
                wah_mission_update(&m, 100.0, 1, 1);
            }
            CP_CHECK(m.wave_timeouts == 1u && m.wave_alive == 0u,
                     "таймаут волны 25 с: мобы убраны, волна закрыта");
        }
    }

    printf("campaign_probe selftest: %s (fails=%d, checks=%d)\n",
           (fails == 0) ? "PASS" : "FAIL", fails, checks);
    return (fails == 0) ? 0 : 1;
#undef CP_CHECK
}

/* ===== main ===== */

int main(int argc, char **argv)
{
    int seeds = 50;
    int do_selftest = 0;
    int do_raw = 0;
    int rank;
    int map_idx;
    int si;
    int i;
    FILE *jf = stdout;
    FILE *rf = NULL;
    const char *json_path = NULL;
    const char *raw_path = NULL;
    const char *md_path = NULL;
    int trace_rank = -1;
    int trace_map = 0;
    int trace_seed = CP_SEED_BASE;
    int door_bypass = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--seeds") == 0 && i + 1 < argc) {
            seeds = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--selftest") == 0) {
            do_selftest = 1;
        } else if (strcmp(argv[i], "--bypass") == 0) {
            door_bypass = 1;
        } else if (strcmp(argv[i], "--trace") == 0 && i + 3 < argc) {
            trace_rank = atoi(argv[++i]);
            trace_map = atoi(argv[++i]);
            trace_seed = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--raw") == 0) {
            do_raw = 1;
        } else if (strcmp(argv[i], "--json") == 0 && i + 1 < argc) {
            json_path = argv[++i];
        } else if (strcmp(argv[i], "--raw-json") == 0 && i + 1 < argc) {
            raw_path = argv[++i];
        } else if (strcmp(argv[i], "--md") == 0 && i + 1 < argc) {
            md_path = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("campaign_probe [--seeds N] [--json FILE] [--raw-json FILE] "
                   "[--md FILE] [--raw] [--selftest]\n");
            return 0;
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (seeds < 1 || seeds > CP_MAX_SEEDS) {
        fprintf(stderr, "seeds must be 1..%d\n", CP_MAX_SEEDS);
        return 2;
    }
    if (do_selftest) {
        return cp_selftest();
    }
    if (trace_rank >= 0) {
        cp_run tr;
        cp_run_one(trace_rank, trace_map, (uint32_t)trace_seed, &tr, 1, door_bypass);
        printf("TRACE result: success=%d died=%d timeout=%d stuck=%d blocked=%d "
               "time_ms=%.0f hp=%d/%d ar=%d/%d kills=%d waves=%d/%d/%d objects=%d\n",
               tr.success, tr.died, tr.timeout, tr.stuck, tr.blocked, tr.time_ms,
               tr.hp_out, tr.hp_max, tr.ar_out, tr.ar_max, tr.kills,
               tr.waves_started, tr.waves_empty, tr.waves_cleared, tr.objects_taken);
        return 0;
    }
    if (json_path != NULL) {
        jf = fopen(json_path, "w");
        if (jf == NULL) {
            fprintf(stderr, "cannot write %s\n", json_path);
            return 1;
        }
    }

    memset(CP_COMBOS, 0, sizeof(CP_COMBOS));
    for (rank = 0; rank < CP_RANKS; rank++) {
        for (map_idx = 0; map_idx < CP_MAPS; map_idx++) {
            cp_combo *c = &CP_COMBOS[rank * CP_MAPS + map_idx];
            c->n = seeds;
            for (si = 0; si < seeds; si++) {
                cp_run_one(rank, map_idx, (uint32_t)(CP_SEED_BASE + si), &c->runs[si], 0,
                           door_bypass);
            }
            cp_aggregate(c);
        }
    }

    fprintf(jf, "{\n");
    fprintf(jf, "  \"meta\": {\"task\": \"T-0095\", \"seeds\": %d, \"seed_base\": %d, "
                "\"dt_ms\": %.0f, \"timeout_ms\": %.0f, \"combos\": %d, \"runs\": %d, "
                "\"door_mode\": \"%s\", "
                "\"rank_levels\": [1, 3, 6, 9, 12, 15, 18, 15, 18, 18], "
                "\"maps\": [\"tut3\", \"cm1\", \"orig4\", \"cmp01\", \"cmp03\", \"cm5\"], "
                "\"ranks\": [\"scout\", \"devastator\", \"stormtrooper\", \"tactical\", "
                "\"sergeant\", \"terminator\", \"guard\", \"death_company\", "
                "\"dread_furioso\", \"dread_lib\"]},\n",
            seeds, CP_SEED_BASE, CP_DT_MS, CP_TIMEOUT_MS, CP_RANKS * CP_MAPS,
            CP_RANKS * CP_MAPS * seeds, door_bypass ? "bypass" : "game");
    fprintf(jf, "  \"combos\": [\n");
    for (rank = 0; rank < CP_RANKS; rank++) {
        for (map_idx = 0; map_idx < CP_MAPS; map_idx++) {
            const cp_combo *c = &CP_COMBOS[rank * CP_MAPS + map_idx];
            int last = (rank == CP_RANKS - 1 && map_idx == CP_MAPS - 1);
            cp_print_combo(c, rank, map_idx, jf);
            fprintf(jf, "%s\n", last ? "" : ",");
        }
    }
    fprintf(jf, "  ],\n");
    fprintf(jf, "  \"by_rank\": [\n");
    for (rank = 0; rank < CP_RANKS; rank++) {
        cp_print_group(CP_COMBOS, rank, -1, "rank", jf);
        fprintf(jf, "%s\n", (rank == CP_RANKS - 1) ? "" : ",");
    }
    fprintf(jf, "  ],\n");
    fprintf(jf, "  \"by_map\": [\n");
    for (map_idx = 0; map_idx < CP_MAPS; map_idx++) {
        cp_print_group(CP_COMBOS, -1, map_idx, "map", jf);
        fprintf(jf, "%s\n", (map_idx == CP_MAPS - 1) ? "" : ",");
    }
    fprintf(jf, "  ]\n}\n");
    if (jf != stdout) {
        fclose(jf);
    }

    if (do_raw || raw_path != NULL) {
        rf = (raw_path != NULL) ? fopen(raw_path, "w") : stdout;
        if (rf == NULL) {
            fprintf(stderr, "cannot write %s\n", raw_path);
            return 1;
        }
        fprintf(rf, "[\n");
        {
            int first = 1;
            for (rank = 0; rank < CP_RANKS; rank++) {
                for (map_idx = 0; map_idx < CP_MAPS; map_idx++) {
                    const cp_combo *c = &CP_COMBOS[rank * CP_MAPS + map_idx];
                    for (si = 0; si < c->n; si++) {
                        const cp_run *r = &c->runs[si];
                        fprintf(rf,
                                "%s{\"rank\": \"%s\", \"map\": \"%s\", \"seed\": %d, "
                                "\"success\": %d, \"died\": %d, \"timeout\": %d, "
                                "\"stuck\": %d, \"blocked\": %d, \"time_ms\": %.0f, "
                                "\"hp_out\": %d, \"ar_out\": %d, \"hp_max\": %d, "
                                "\"ar_max\": %d, \"hp_dmg\": %d, \"ar_dmg\": %d, "
                                "\"th_in\": %d, \"th_out\": %d, \"rg_in\": %d, "
                                "\"rg_out\": %d, \"level_in\": %d, \"level_out\": %d, "
                                "\"xp_in\": %d, \"xp_out\": %d, \"req\": %d, "
                                "\"relic\": %d, \"objects\": %d, "
                                "\"waves_started\": %d, \"waves_empty\": %d, "
                                "\"waves_cleared\": %d, \"kills\": %d, \"frags\": %d}",
                                first ? "" : ",\n", CP_RANK_IDS[rank],
                                CP_MAP_IDS[map_idx], CP_SEED_BASE + si, r->success,
                                r->died, r->timeout, r->stuck, r->blocked, r->time_ms,
                                r->hp_out,
                                r->ar_out, r->hp_max, r->ar_max, r->hp_dmg, r->ar_dmg,
                                r->th_in, r->th_out, r->rg_in, r->rg_out, r->level_in,
                                r->level_out, r->xp_in, r->xp_out, r->req, r->relic,
                                r->objects_taken, r->waves_started, r->waves_empty,
                                r->waves_cleared, r->kills, r->kills);
                        first = 0;
                    }
                }
            }
        }
        fprintf(rf, "\n]\n");
        if (rf != stdout) {
            fclose(rf);
        }
    }
    (void)md_path;
    return 0;
}
