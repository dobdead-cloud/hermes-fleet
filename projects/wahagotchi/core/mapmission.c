#include "mapmission.h"

#include <string.h>

static uint32_t ms_rand(wah_mission *m)
{
    uint32_t x = m->rng;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    if (x == 0u) {
        x = 0x6D2B79F5u;
    }
    m->rng = x;
    return x;
}

static char map_tile_at(const wah_map_def *def, int x, int y)
{
    if (def == NULL || def->rows == NULL) {
        return '#';
    }
    if (x < 0 || y < 0 || x >= (int)def->width || y >= (int)def->height) {
        return '#';
    }
    return def->rows[y * (int)def->width + x];
}

/* T-0088: кампания из 6 карт (TZ_V6 §T-0083, maps/CAMPAIGN.md):
 * tut3(1) -> cm1(2) -> orig4(3) -> cmp01(4) -> cmp03(5) -> cm5(6). */
int wah_mission_default_no(const char *map_id)
{
    static const char *const IDS[WAH_MISSION_COUNT] = {
        "tut3", "cm1", "orig4", "cmp01", "cmp03", "cm5"
    };
    int i;

    if (map_id == NULL) {
        return 1;
    }
    for (i = 0; i < WAH_MISSION_COUNT; i++) {
        if (strcmp(map_id, IDS[i]) == 0) {
            return i + 1;
        }
    }
    return 1;
}

int wah_mission_empty_pct(int mission_no)
{
    static const int PCT[WAH_MISSION_COUNT] = { 50, 35, 25, 15, 5, 0 };

    if (mission_no < 1) {
        mission_no = 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        mission_no = WAH_MISSION_COUNT;
    }
    return PCT[mission_no - 1];
}

/* T-0088: миссия N+1 закрыта, пока не пройдена N (бит N-1 в missionsDone). */
int wah_mission_unlocked(uint8_t missions_done, int mission_no)
{
    if (mission_no <= 1) {
        return 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        return 0;
    }
    return (missions_done & (uint8_t)(1u << (unsigned)(mission_no - 2))) ? 1 : 0;
}

static int map_has_tile(const wah_map_def *def, char tile)
{
    size_t i;
    size_t n;

    if (def == NULL || def->rows == NULL) {
        return 0;
    }
    n = (size_t)def->width * (size_t)def->height;
    for (i = 0; i < n; i++) {
        if (def->rows[i] == tile) {
            return 1;
        }
    }
    return 0;
}

/* T-0088: цель по номеру миссии кампании (1..4 — как T-0083, 5 — улей
 * сложнее, 6 — финал: реликвия + выход). */
static wah_goal_kind goal_for_mission(int mission_no)
{
    switch (mission_no) {
    case 2:
    case 5:
        return WAH_GOAL_SEAL_EXIT;
    case 3:
        return WAH_GOAL_MARKERS_EXIT;
    case 4:
    case 6:
        return WAH_GOAL_OBJECT_EXIT;
    default:
        return WAH_GOAL_EXIT;
    }
}

int wah_mission_exit_zone_hit(const wah_map_def *def, int x, int y)
{
    int i;

    if (def == NULL) {
        return 0;
    }
    for (i = 0; i < (int)def->zone_count; i++) {
        const wah_map_zone *z = &def->zones[i];
        if (z->kind != WAH_MAP_ZONE_EXIT || z->w == 0u || z->h == 0u) {
            continue;
        }
        if (x >= (int)z->x && x < (int)z->x + (int)z->w && y >= (int)z->y &&
            y < (int)z->y + (int)z->h) {
            return 1;
        }
    }
    return 0;
}

int wah_mission_init(wah_mission *m, const wah_map_def *def, int mission_no,
                     uint32_t seed)
{
    if (m == NULL || def == NULL) {
        return 0;
    }
    memset(m, 0, sizeof(*m));
    m->def = def;
    if (mission_no <= 0) {
        mission_no = wah_mission_default_no(def->id);
    }
    if (mission_no < 1) {
        mission_no = 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        mission_no = WAH_MISSION_COUNT;
    }
    m->mission_no = (uint8_t)mission_no;
    m->rng = (seed != 0u) ? seed : 0x1u;
    m->phase = WAH_WAVE_IDLE;
    m->timer_total_ms = (def->wave_delay_s > 0u)
                            ? (double)def->wave_delay_s * 1000.0
                            : WAH_WAVE_TIMER_DEFAULT_MS;
    m->timer_ms = m->timer_total_ms;
    m->goal = goal_for_mission(mission_no);
    /* T-0088: на карте без '!'-тайла (cm1) «запечатать улей» — кампанийная
     * комната ROOM (cleanse из оригинальной миссии), иначе улей не взять. */
    m->seal_uses_rooms =
        (m->goal == WAH_GOAL_SEAL_EXIT && !map_has_tile(def, '!')) ? 1u : 0u;
    if (m->goal == WAH_GOAL_MARKERS_EXIT) {
        m->markers_need = (def->object_count >= WAH_MISSION_MARKERS)
                              ? WAH_MISSION_MARKERS
                              : def->object_count;
    }
    return 1;
}

int wah_mission_walk_allowed(const wah_mission *m)
{
    if (m == NULL) {
        return 0;
    }
    return (m->phase == WAH_WAVE_IDLE && !m->mission_done) ? 1 : 0;
}

int wah_mission_exit_open(const wah_mission *m)
{
    if (m == NULL) {
        return 0;
    }
    switch (m->goal) {
    case WAH_GOAL_EXIT:
        return 1;
    case WAH_GOAL_SEAL_EXIT:
        return m->sealed ? 1 : 0;
    case WAH_GOAL_MARKERS_EXIT:
        return (m->markers_taken >= m->markers_need) ? 1 : 0;
    case WAH_GOAL_OBJECT_EXIT:
        return m->object_taken ? 1 : 0;
    default:
        return 0;
    }
}

int wah_mission_object_taken(const wah_mission *m, int idx)
{
    if (m == NULL || idx < 0 || idx >= 16) {
        return 0;
    }
    return (m->objects_got & (uint16_t)(1u << (unsigned)idx)) ? 1 : 0;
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

static int spawn_one(wah_mission *m, int px, int py)
{
    const wah_map_def *def = m->def;
    int n;
    uint32_t start;
    int k;

    if (def == NULL || def->spawn_count == 0u || m->mob_count >= WAH_MAP_MAX_ALIENS) {
        return 0;
    }
    n = (int)def->spawn_count;
    start = ms_rand(m) % (uint32_t)n;
    for (k = 0; k < n; k++) {
        int idx = (int)((start + (uint32_t)k) % (uint32_t)n);
        int sx = (int)def->spawns[idx].x;
        int sy = (int)def->spawns[idx].y;

        if (sx == px && sy == py) {
            continue; /* не спавним в тайл игрока */
        }
        if (mob_at(m, sx, sy) >= 0) {
            continue; /* тайл занят */
        }
        m->mobs[m->mob_count].alive = 1u;
        m->mobs[m->mob_count].x = (uint8_t)sx;
        m->mobs[m->mob_count].y = (uint8_t)sy;
        m->mob_count++;
        m->wave_spawned++;
        m->wave_alive++;
        return 1;
    }
    return 0;
}

static void wave_roll_start(wah_mission *m, int px, int py)
{
    int pct = wah_mission_empty_pct((int)m->mission_no);

    (void)px;
    (void)py;
    m->wave_roll = (uint8_t)(1u + ms_rand(m) % 100u);
    if ((int)m->wave_roll <= pct || m->def->spawn_count == 0u) {
        /* Пустая волна — тишина, таймер заводится заново. */
        m->wave_empty = 1u;
        m->waves_empty++;
        m->timer_ms = m->timer_total_ms;
        return;
    }
    m->wave_empty = 0u;
    m->wave_total = (uint8_t)(1u + ms_rand(m) % (uint32_t)m->mission_no);
    m->wave_spawned = 0u;
    m->wave_alive = 0u;
    m->mob_count = 0u;
    m->spawn_ms = WAH_WAVE_SPAWN_INTERVAL_MS; /* первый — сразу на входе в SPAWN */
    m->phase = WAH_WAVE_SPAWN;
    m->waves_started++;
}

void wah_mission_update(wah_mission *m, double dt_ms, int px, int py)
{
    if (m == NULL || m->def == NULL) {
        return;
    }
    if (dt_ms < 0.0) {
        dt_ms = 0.0;
    }
    if (m->mission_done) {
        return;
    }
    /* Цель миссии: выход открыт — и боец в exit-зоне. */
    if (wah_mission_exit_open(m) && wah_mission_exit_zone_hit(m->def, px, py)) {
        m->mission_done = 1u;
        m->phase = WAH_WAVE_IDLE;
        return;
    }
    switch (m->phase) {
    case WAH_WAVE_IDLE:
        m->timer_ms -= dt_ms;
        if (m->timer_ms <= 0.0) {
            m->timer_ms = 0.0;
            wave_roll_start(m, px, py);
        }
        break;
    case WAH_WAVE_SPAWN:
        m->spawn_ms += dt_ms;
        while (m->wave_spawned < m->wave_total &&
               m->spawn_ms >= WAH_WAVE_SPAWN_INTERVAL_MS) {
            if (!spawn_one(m, px, py)) {
                m->spawn_ms = WAH_WAVE_SPAWN_INTERVAL_MS;
                break; /* нет свободной точки — попробуем на следующем тике */
            }
            m->spawn_ms -= WAH_WAVE_SPAWN_INTERVAL_MS;
        }
        if (m->wave_spawned >= m->wave_total) {
            m->spawn_ms = 0.0;
            m->phase = (m->wave_alive == 0u) ? WAH_WAVE_CLEAR : WAH_WAVE_HUNT;
        }
        break;
    case WAH_WAVE_HUNT:
        if (m->wave_alive == 0u) {
            m->phase = WAH_WAVE_CLEAR;
        }
        break;
    case WAH_WAVE_CLEAR:
        m->phase = WAH_WAVE_BREATHE;
        m->breathe_ms = 0.0;
        break;
    case WAH_WAVE_BREATHE:
        m->breathe_ms += dt_ms;
        if (m->breathe_ms >= WAH_WAVE_BREATHE_MS) {
            m->breathe_ms = 0.0;
            m->phase = WAH_WAVE_IDLE;
            m->timer_ms = m->timer_total_ms;
            m->waves_cleared++;
        }
        break;
    default:
        break;
    }
}

int wah_mission_interact(wah_mission *m, int x, int y)
{
    int targets;
    int i;

    if (m == NULL || m->def == NULL || m->mission_done) {
        return 0;
    }
    if (m->goal == WAH_GOAL_SEAL_EXIT) {
        if (m->sealed) {
            return 0;
        }
        if (map_tile_at(m->def, x, y) == '!') {
            m->sealed = 1u;
            return 1;
        }
        if (m->seal_uses_rooms) {
            int zi;
            for (zi = 0; zi < (int)m->def->zone_count; zi++) {
                const wah_map_zone *z = &m->def->zones[zi];
                if (z->kind != WAH_MAP_ZONE_ROOM || z->w == 0u || z->h == 0u) {
                    continue;
                }
                if (x >= (int)z->x && x < (int)z->x + (int)z->w &&
                    y >= (int)z->y && y < (int)z->y + (int)z->h) {
                    m->sealed = 1u;
                    return 1;
                }
            }
        }
        return 0;
    }
    if (m->goal != WAH_GOAL_MARKERS_EXIT && m->goal != WAH_GOAL_OBJECT_EXIT) {
        return 0;
    }
    targets = (m->goal == WAH_GOAL_MARKERS_EXIT) ? (int)m->markers_need : 1;
    for (i = 0; i < targets && i < (int)m->def->object_count; i++) {
        if (wah_mission_object_taken(m, i)) {
            continue;
        }
        if ((int)m->def->objects[i].x != x || (int)m->def->objects[i].y != y) {
            continue;
        }
        m->objects_got |= (uint16_t)(1u << (unsigned)i);
        if (m->goal == WAH_GOAL_MARKERS_EXIT) {
            m->markers_taken++;
            if (m->markers_taken >= m->markers_need) {
                m->markers_taken = m->markers_need;
            }
        } else {
            m->object_taken = 1u;
        }
        return 1;
    }
    return 0;
}

int wah_mission_kill_mob_at(wah_mission *m, int x, int y)
{
    int i;

    if (m == NULL) {
        return 0;
    }
    i = mob_at(m, x, y);
    if (i < 0) {
        return 0;
    }
    m->mobs[i].alive = 0u;
    if (m->wave_alive > 0u) {
        m->wave_alive--;
    }
    if (m->wave_alive == 0u && m->wave_spawned >= m->wave_total &&
        m->phase == WAH_WAVE_HUNT) {
        m->phase = WAH_WAVE_CLEAR;
    }
    return 1;
}
