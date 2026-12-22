/* Сверка T-0093: те же два прогона через ядро эмулятора (emu_core.c, без SDL,
 * кнопки [A]/[B]/[C] как у игрока: `--map tut3`, `--map cm1`).
 *
 * Запуск: ./build/campaign_cross [map] [seed] [rank]
 * Печатает одну строку JSON с исходом/временем/фазой волны/причиной остановки.
 * Использует тот же путь, что `--map`: emu_loadout_open → СБОР (набор 1) →
 * «В БОЙ» (emu_map_start) → тик emu_update 30 FPS.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu.h"
#include "maps_embed.h"

#define CX_DT 33.3333333
#define CX_TIMEOUT_MS 900000.0

static const int DX4[4] = { 0, 1, 0, -1 };
static const int DY4[4] = { -1, 0, 1, 0 };

static int cxp(const wah_map_def *def, int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)def->width || y >= (int)def->height) {
        return 0;
    }
    return def->rows[y * (int)def->width + x] != '#';
}

typedef struct {
    int x[256];
    int y[256];
    int n;
} cx_cells;

static void cx_add(cx_cells *c, const wah_map_def *def, int x, int y)
{
    if (c->n >= 256 || !cxp(def, x, y)) {
        return;
    }
    c->x[c->n] = x;
    c->y[c->n] = y;
    c->n++;
}

static void cx_targets(const wah_map_def *def, const wah_mission *m, cx_cells *out)
{
    int zi;
    int x;
    int y;
    int i;

    out->n = 0;
    if (wah_mission_exit_open(m)) {
        for (zi = 0; zi < (int)def->zone_count; zi++) {
            const wah_map_zone *z = &def->zones[zi];
            if (z->kind != WAH_MAP_ZONE_EXIT || z->w == 0u || z->h == 0u) {
                continue;
            }
            for (y = (int)z->y; y < (int)z->y + (int)z->h; y++) {
                for (x = (int)z->x; x < (int)z->x + (int)z->w; x++) {
                    cx_add(out, def, x, y);
                }
            }
        }
        return;
    }
    switch (m->goal) {
    case WAH_GOAL_SEAL_EXIT:
        if (m->seal_uses_rooms) {
            for (zi = 0; zi < (int)def->zone_count; zi++) {
                const wah_map_zone *z = &def->zones[zi];
                if (z->kind != WAH_MAP_ZONE_ROOM || z->w == 0u || z->h == 0u) {
                    continue;
                }
                for (y = (int)z->y; y < (int)z->y + (int)z->h; y++) {
                    for (x = (int)z->x; x < (int)z->x + (int)z->w; x++) {
                        cx_add(out, def, x, y);
                    }
                }
            }
        } else {
            for (i = 0; i < (int)def->width * (int)def->height; i++) {
                if (def->rows[i] == '!') {
                    cx_add(out, def, i % (int)def->width, i / (int)def->width);
                }
            }
        }
        break;
    case WAH_GOAL_MARKERS_EXIT:
        for (i = 0; i < (int)m->markers_need && i < (int)def->object_count; i++) {
            if (!wah_mission_object_taken(m, i)) {
                cx_add(out, def, (int)def->objects[i].x, (int)def->objects[i].y);
            }
        }
        break;
    case WAH_GOAL_OBJECT_EXIT:
        if (!m->object_taken && def->object_count > 0u) {
            cx_add(out, def, (int)def->objects[0].x, (int)def->objects[0].y);
        }
        break;
    default:
        break;
    }
}

static int cx_bfs(const wah_map_def *def, const cx_cells *t, uint8_t *dist,
                  uint16_t *q)
{
    int W = (int)def->width;
    int H = (int)def->height;
    int head = 0;
    int tail = 0;
    int i;

    memset(dist, 0xFF, (size_t)(W * H));
    for (i = 0; i < t->n; i++) {
        int idx = t->y[i] * W + t->x[i];
        if (dist[idx] != 0xFFu) {
            continue;
        }
        dist[idx] = 0u;
        q[tail++] = (uint16_t)idx;
    }
    while (head < tail) {
        int cur = (int)q[head++];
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
                continue;
            }
            ni = ny * W + nx;
            if (dist[ni] != 0xFFu || (int)dist[cur] >= 254) {
                continue;
            }
            dist[ni] = (uint8_t)(dist[cur] + 1u);
            q[tail++] = (uint16_t)ni;
        }
    }
    return t->n;
}

static void cx_tick(Emu *e, double *t)
{
    emu_update(e, CX_DT);
    *t += CX_DT;
}

static void cx_tap(Emu *e, int btn, double *t)
{
    emu_button_down(e, btn);
    cx_tick(e, t);
    emu_button_up(e, btn);
    cx_tick(e, t);
}

int main(int argc, char **argv)
{
    const char *map_id = (argc > 1) ? argv[1] : "tut3";
    uint64_t seed = (argc > 2) ? (uint64_t)strtoull(argv[2], NULL, 10) : 1000u;
    int rank = (argc > 3) ? atoi(argv[3]) : 0;
    static Emu e;
    const wah_map_def *def;
    uint8_t dist[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    uint16_t q[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    cx_cells cand;
    double t = 0.0;
    int success = 0;
    int died = 0;
    int timeout = 0;
    int blocked = 0;
    int door_wait = 0;
    int i;

    def = emu_map_find(map_id);
    if (def == NULL) {
        fprintf(stderr, "map not found: %s\n", map_id);
        return 2;
    }
    emu_init(&e, seed, NULL, 1);
    if (e.g.state == ST_BOOT) {
        emu_finish_boot(&e);
    }
    e.g.marine.rank = (uint8_t)rank;
    e.g.marine.level = (uint8_t)((rank == 0) ? 1 : (rank == 1 ? 3 : (rank == 2 ? 6 :
                          (rank == 3 ? 9 : (rank == 4 ? 12 : (rank == 5 ? 15 : 18))))));
    e.g.marine.xp = wah_level_xp_for(e.g.marine.level);
    e.g.marine.hp = wah_max_hp(&e.g.progress, &e.g.marine);
    e.g.marine.armor = wah_max_armor(&e.g.progress, &e.g.marine);
    (void)emu_loadout_open(&e, def);
    /* СБОР: набор 1 (строка 0), реликвия «НЕТ» (у скаута ничего не найдено), «В БОЙ». */
    for (i = 0; i < 3; i++) {
        cx_tap(&e, EMU_BTN_C, &t);
    }
    cx_tap(&e, EMU_BTN_B, &t);
    if (!e.map_active) {
        printf("{\"map\": \"%s\", \"seed\": %llu, \"error\": \"map not started\"}\n",
               map_id, (unsigned long long)seed);
        return 1;
    }
    while (t < CX_TIMEOUT_MS) {
        int W = (int)def->width;
        cx_tick(&e, &t);
        if (e.mission.mission_done) {
            success = 1;
            break;
        }
        if (e.g.marine.hp == 0u) {
            died = 1;
            break;
        }
        if (e.map_pause) {
            cx_tap(&e, EMU_BTN_B, &t); /* [B] ПРОДОЛЖИТЬ */
            continue;
        }
        if (e.mission.phase != WAH_WAVE_IDLE) {
            /* волна: [B] в окне парирования, [A] — ОХЛАДИТЬ по порогам */
            if (e.battle.parry_active) {
                cx_tap(&e, EMU_BTN_B, &t);
            } else if (!e.battle.cooling && e.battle.heat >= 80.0 &&
                       e.battle.overheat_ms <= 0.0) {
                cx_tap(&e, EMU_BTN_A, &t);
            } else if (e.battle.cooling && e.battle.heat <= 20.0) {
                cx_tap(&e, EMU_BTN_A, &t);
            }
            continue;
        }
        if (e.walk.stepping) {
            continue;
        }
        cx_targets(def, &e.mission, &cand);
        if (cand.n == 0 || cx_bfs(def, &cand, dist, q) == 0) {
            blocked = 2; /* цель не найдена */
            break;
        }
        {
            int cur = (int)e.walk.y * W + (int)e.walk.x;
            int nd = (int)dist[cur];
            int dn = -1;
            int k;

            if (nd == 0) {
                cx_tap(&e, EMU_BTN_B, &t); /* взаимодействие на цели */
                continue;
            }
            if (nd == 255) {
                blocked = 2;
                break;
            }
            for (k = 0; k < 4; k++) {
                int nx = (int)e.walk.x + DX4[k];
                int ny = (int)e.walk.y + DY4[k];
                if (nx < 0 || ny < 0 || nx >= W || ny >= (int)def->height) {
                    continue;
                }
                if ((int)dist[ny * W + nx] == nd - 1) {
                    dn = k;
                    break;
                }
            }
            if (dn < 0) {
                blocked = 2;
                break;
            }
            if ((int)e.walk.dir != dn) {
                int delta = (dn - (int)e.walk.dir) & 3;
                cx_tap(&e, (delta == 3) ? EMU_BTN_A : EMU_BTN_C, &t);
                continue;
            }
            /* Стоим на двери: [B] только переключает дверь (T-0082). Честный
             * ввод: из открытой — закрыть за собой; из закрытой хода нет. */
            if (wah_walk_door_at(&e.walk, (int)e.walk.x, (int)e.walk.y) >= 0) {
                int di = wah_walk_door_at(&e.walk, (int)e.walk.x, (int)e.walk.y);
                if (!e.walk.door_closed[di]) {
                    cx_tap(&e, EMU_BTN_B, &t); /* закрыть за собой */
                    continue;
                }
                door_wait++;
                if (door_wait >= 3) {
                    blocked = 1; /* застрял на двери */
                    break;
                }
                cx_tap(&e, EMU_BTN_B, &t);
                continue;
            }
            door_wait = 0;
            cx_tap(&e, EMU_BTN_B, &t); /* шаг / дверь впереди */
        }
    }
    if (!success && !died && !blocked) {
        timeout = 1;
    }
    {
        int mob_dist = -1;
        int mobs = 0;
        for (i = 0; i < (int)e.mission.mob_count; i++) {
            if (e.mission.mobs[i].alive) {
                mobs++;
                if (mob_dist < 0) {
                    if (def->rows[(int)e.mission.mobs[i].y * (int)def->width +
                                  (int)e.mission.mobs[i].x] == '#') {
                        mob_dist = 255;
                    } else {
                        mob_dist = (int)e.battle.dist[(int)e.mission.mobs[i].y *
                                                          (int)def->width +
                                                      (int)e.mission.mobs[i].x];
                    }
                }
            }
        }
        printf("{\"map\": \"%s\", \"seed\": %llu, \"rank\": %d, \"success\": %d, "
               "\"died\": %d, \"timeout\": %d, \"blocked\": %d, \"time_ms\": %.0f, "
               "\"xy\": [%d, %d], \"hp\": %d, \"ar\": %d, \"waves_started\": %d, "
               "\"waves_cleared\": %d, \"phase\": %d, \"mobs_alive\": %d, "
               "\"mob_dist\": %d, \"kills\": %u}\n",
               map_id, (unsigned long long)seed, rank, success, died, timeout,
               blocked, t, (int)e.walk.x, (int)e.walk.y, (int)e.g.marine.hp,
               (int)e.g.marine.armor, (int)e.mission.waves_started,
               (int)e.mission.waves_cleared, (int)e.mission.phase, mobs, mob_dist,
               (unsigned)e.battle.kills);
    }
    return 0;
}
