#include "mapwalk.h"

#include <string.h>

static const int DX[4] = { 0, 1, 0, -1 };
static const int DY[4] = { -1, 0, 1, 0 };

static int clamp_int(int v, int lo, int hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

char wah_walk_tile(const wah_walk *w, int x, int y)
{
    if (w == NULL || w->def == NULL || w->def->rows == NULL) {
        return '#';
    }
    if (x < 0 || y < 0 || x >= (int)w->def->width || y >= (int)w->def->height) {
        return '#';
    }
    return w->def->rows[y * (int)w->def->width + x];
}

int wah_walk_door_at(const wah_walk *w, int x, int y)
{
    int i;

    if (w == NULL) {
        return -1;
    }
    for (i = 0; i < (int)w->door_count; i++) {
        if ((int)w->door_x[i] == x && (int)w->door_y[i] == y) {
            return i;
        }
    }
    return -1;
}

int wah_walk_door_closed(const wah_walk *w, int x, int y)
{
    int i = wah_walk_door_at(w, x, y);

    if (i < 0) {
        return 0;
    }
    return w->door_closed[i] ? 1 : 0;
}

int wah_walk_passable(const wah_walk *w, int x, int y)
{
    char t = wah_walk_tile(w, x, y);

    if (t == '#') {
        return 0;
    }
    if (t == '+' && wah_walk_door_closed(w, x, y)) {
        return 0;
    }
    return 1;
}

int wah_walk_init(wah_walk *w, const wah_map_def *def)
{
    int i;
    int sx = -1;
    int sy = -1;
    int sdir = WAH_MAP_DIR_E;

    if (w == NULL || def == NULL || def->rows == NULL || def->width == 0u ||
        def->height == 0u) {
        return 0;
    }
    memset(w, 0, sizeof(*w));
    w->def = def;
    /* Двери — все '+' в сетке (TZ_V6 §T-0081: '+' = дверь), открыты по умолчанию. */
    for (i = 0; i < (int)def->width * (int)def->height; i++) {
        if (def->rows[i] == '+' && (int)w->door_count < (int)WAH_MAP_MAX_DOORS) {
            w->door_x[w->door_count] = (uint8_t)(i % (int)def->width);
            w->door_y[w->door_count] = (uint8_t)(i / (int)def->width);
            w->door_count = (uint16_t)(w->door_count + 1u);
        }
    }
    /* Старт — первый морпех карты на проходимом тайле, иначе первый пол. */
    for (i = 0; i < (int)def->marine_count; i++) {
        int mx = def->marines[i].x;
        int my = def->marines[i].y;
        if (wah_walk_passable(w, mx, my)) {
            sx = mx;
            sy = my;
            sdir = (int)(def->marines[i].dir & 3u);
            break;
        }
    }
    if (sx < 0) {
        for (i = 0; i < (int)def->width * (int)def->height; i++) {
            int tx = i % (int)def->width;
            int ty = i / (int)def->width;
            if (def->rows[i] != '#' && def->rows[i] != '+') {
                sx = tx;
                sy = ty;
                break;
            }
        }
    }
    if (sx < 0) {
        return 0;
    }
    w->x = (uint8_t)sx;
    w->y = (uint8_t)sy;
    w->from_x = w->x;
    w->from_y = w->y;
    w->to_x = w->x;
    w->to_y = w->y;
    w->dir = (uint8_t)(sdir & 3);
    w->stepping = 0u;
    w->step_t = 0.0;
    w->step_ms = 0.0;
    wah_walk_camera(w);
    return 1;
}

/* T-0100: в миссиях дверей нет: '+' грузится полом, логика дверей не работает. */
void wah_walk_disable_doors(wah_walk *w)
{
    if (w == NULL) {
        return;
    }
    w->door_count = 0u;
    w->no_doors = 1u;
}

int wah_walk_ahead_x(const wah_walk *w, int back)
{
    int d;

    if (w == NULL) {
        return 0;
    }
    d = (int)w->dir + (back ? 2 : 0);
    d &= 3;
    return (int)w->x + DX[d];
}

int wah_walk_ahead_y(const wah_walk *w, int back)
{
    int d;

    if (w == NULL) {
        return 0;
    }
    d = (int)w->dir + (back ? 2 : 0);
    d &= 3;
    return (int)w->y + DY[d];
}

int wah_walk_blocked(const wah_walk *w)
{
    return wah_walk_passable(w, wah_walk_ahead_x(w, 0), wah_walk_ahead_y(w, 0)) ? 0 : 1;
}

int wah_walk_turn(wah_walk *w, int delta)
{
    if (w == NULL || w->def == NULL || w->stepping) {
        return 0; /* во время шага ввод блокирован */
    }
    if (delta == 0) {
        return 0;
    }
    w->dir = (uint8_t)(((int)w->dir + delta) & 3);
    return 1;
}

int wah_walk_step(wah_walk *w, int back)
{
    int tx;
    int ty;

    if (w == NULL || w->def == NULL || w->stepping) {
        return 0; /* во время шага ввод блокирован */
    }
    tx = wah_walk_ahead_x(w, back);
    ty = wah_walk_ahead_y(w, back);
    if (!wah_walk_passable(w, tx, ty)) {
        return 0;
    }
    w->stepping = 1u;
    w->step_back = back ? 1u : 0u;
    w->step_ms = back ? WAH_MAP_STEP_BACK_MS : WAH_MAP_STEP_MS;
    w->step_t = 0.0;
    w->from_x = w->x;
    w->from_y = w->y;
    w->to_x = (uint8_t)tx;
    w->to_y = (uint8_t)ty;
    return 1;
}

int wah_walk_close_door(wah_walk *w)
{
    int idx;

    if (w == NULL || w->def == NULL) {
        return 0;
    }
    idx = wah_walk_door_at(w, (int)w->x, (int)w->y);
    if (idx < 0 || w->door_closed[idx]) {
        return 0;
    }
    w->door_closed[idx] = 1u;
    return 1;
}

int wah_walk_press_b(wah_walk *w)
{
    int ax;
    int ay;
    int idx;

    if (w == NULL || w->def == NULL || w->stepping) {
        return WAH_WALK_B_BLOCKED; /* во время шага ввод блокирован */
    }
    ax = wah_walk_ahead_x(w, 0);
    ay = wah_walk_ahead_y(w, 0);
    idx = wah_walk_door_at(w, ax, ay);
    if (idx >= 0) {
        if (w->door_closed[idx]) {
            /* T-0095: [B] у закрытой двери — открыть и шагнуть в неё. */
            w->door_closed[idx] = 0u;
            return wah_walk_step(w, 0) ? WAH_WALK_B_DOOR_STEP : WAH_WALK_B_DOOR_OPENED;
        }
        /* открытая дверь проходима: [B] — шаг в неё */
        return wah_walk_step(w, 0) ? WAH_WALK_B_STEP : WAH_WALK_B_BLOCKED;
    }
    /* T-0095: стоим на двери — [B] шагает вперёд, не переключая дверь.
     * Закрыть за собой — wah_walk_close_door (долгое [C] в эмуляторе). */
    return wah_walk_step(w, 0) ? WAH_WALK_B_STEP : WAH_WALK_B_BLOCKED;
}

void wah_walk_camera(wah_walk *w)
{
    int map_w;
    int map_h;
    int max_x;
    int max_y;

    if (w == NULL || w->def == NULL) {
        return;
    }
    map_w = (int)w->def->width * WAH_MAP_TILE;
    map_h = (int)w->def->height * WAH_MAP_TILE;
    max_x = map_w - WAH_MAP_VIEW_PX;
    max_y = map_h - WAH_MAP_VIEW_PX;
    if (max_x < 0) {
        max_x = 0;
    }
    if (max_y < 0) {
        max_y = 0;
    }
    w->cam_x = clamp_int(wah_walk_px_x(w) - WAH_MAP_VIEW_PX / 2, 0, max_x);
    w->cam_y = clamp_int(wah_walk_px_y(w) - WAH_MAP_VIEW_PX / 2, 0, max_y);
}

int wah_walk_px_x(const wah_walk *w)
{
    double t = 0.0;

    if (w == NULL || w->def == NULL) {
        return 0;
    }
    if (w->stepping) {
        t = w->step_t;
        if (t < 0.0) {
            t = 0.0;
        }
        if (t > 1.0) {
            t = 1.0;
        }
    }
    return (int)(((double)w->from_x + ((double)w->to_x - (double)w->from_x) * t) *
                     (double)WAH_MAP_TILE +
                 (double)WAH_MAP_TILE / 2.0);
}

int wah_walk_px_y(const wah_walk *w)
{
    double t = 0.0;

    if (w == NULL || w->def == NULL) {
        return 0;
    }
    if (w->stepping) {
        t = w->step_t;
        if (t < 0.0) {
            t = 0.0;
        }
        if (t > 1.0) {
            t = 1.0;
        }
    }
    return (int)(((double)w->from_y + ((double)w->to_y - (double)w->from_y) * t) *
                     (double)WAH_MAP_TILE +
                 (double)WAH_MAP_TILE / 2.0);
}

void wah_walk_update(wah_walk *w, double dt_ms)
{
    if (w == NULL || w->def == NULL) {
        return;
    }
    if (w->stepping && w->step_ms > 0.0) {
        if (dt_ms > 0.0) {
            w->step_t += dt_ms / w->step_ms;
        }
        if (w->step_t >= 1.0) {
            w->x = w->to_x;
            w->y = w->to_y;
            w->from_x = w->x;
            w->from_y = w->y;
            w->stepping = 0u;
            w->step_t = 0.0;
            w->step_back = 0u;
        }
    }
    wah_walk_camera(w);
}
