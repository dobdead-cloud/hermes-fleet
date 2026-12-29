#include "mapmission.h"
#include "balance.h"

#include <string.h>

#include "content.h"
#include "combat.h"
#include "curse.h"
#include "game.h"
#include "progression.h"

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

/* T-0088/0141: кампания из 20 миссий (TZ_V9 §3): 6 прежних + 14 больших карт, финал — hist2_4. */
int wah_mission_default_no(const char *map_id)
{
    /* T-0141: 20 миссий — 6 прежних + 14 самых больших карт по площади
     * (TZ_V9 §3), финал — самая большая (hist2_4). */
    static const char *const IDS[WAH_MISSION_COUNT] = {
        "tut3", "cm1", "cmp01", "orig4", "cmp03", "cm5",
        "cmp17", "cmp18", "cmp19", "cmp20", "hist4_2", "cmp09",
        "hist3_4", "hist4_1", "cmp12", "cmp04", "hist3_3", "cmp10",
        "cmp11", "hist2_4"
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
    /* T-0141: те же 6 значений, дальше пустоты нет (миссии 7..20 — 0 %). */
    static const int PCT[WAH_MISSION_COUNT] = {
        50, 35, 25, 15, 5, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    if (mission_no < 1) {
        mission_no = 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        mission_no = WAH_MISSION_COUNT;
    }
    return PCT[mission_no - 1];
}

/* T-0088: миссия N+1 закрыта, пока не пройдена N (бит N-1 в missionsDone). */
uint8_t wah_mission_level_gate(int mission_no)
{
    /* T-0141: L(m) = 1 + round((m-1)*34/19) — 1,3,5,6,8,10,12,13,15,17,19,
     * 21,22,24,26,28,30,31,33,35 (TZ_V10 §1E). */
    if (mission_no < 1) {
        mission_no = 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        return 255u;
    }
    return (uint8_t)(1 + ((mission_no - 1) * 34 + 9) / 19);
}

/* T-0141 (TZ_V10 §1E): оба условия — уровень >= L(m) И пройдена m-1.
 * unlock_all (тумблер Когитатора) обходит оба. */
int wah_mission_unlocked_ex(uint32_t missions_done, uint8_t level, int mission_no,
                            int unlock_all)
{
    if (mission_no <= 1) {
        return 1;
    }
    if (mission_no > WAH_MISSION_COUNT) {
        return 0;
    }
    if (unlock_all) {
        return 1;
    }
    if (level < wah_mission_level_gate(mission_no)) {
        return 0;
    }
    return (missions_done & (1u << (unsigned)(mission_no - 2))) ? 1 : 0;
}

int wah_mission_unlocked(uint32_t missions_done, uint8_t level, int mission_no)
{
    return wah_mission_unlocked_ex(missions_done, level, mission_no, 0);
}

/* T-0141 (TZ_V10 §1E, слово владельца 29.12): в «УСКОРЕНИЕ ×5» миссии открыты сразу,
 * в ×1 — гейт по уровню + цепочке. */
int wah_mission_unlocked_game(const struct wah_game *g, int mission_no)
{
    if (g == NULL) {
        return wah_mission_unlocked_ex(0u, 1u, mission_no, 0);
    }
    return wah_mission_unlocked_ex(g->progress.missionsDone, g->marine.level, mission_no,
                                   g->progress.timeScale == 5u ? 1 : 0);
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

/* T-0088/T-0143: тайл Патриарха в финале (миссия 20) — проходимый пол '.'
 * ближе всего к центру ROOM-зон (4 улья в зале). Детерминированно по карте. */
static void patriarch_pick_tile(wah_mission *m)
{
    const wah_map_def *def = m->def;
    int i;
    int n = 0;
    int cx = 0;
    int cy = 0;
    int best_d = 0;
    int bx = 0;
    int by = 0;

    if (def == NULL || def->rows == NULL || def->width == 0u || def->height == 0u) {
        return;
    }
    for (i = 0; i < (int)def->zone_count; i++) {
        const wah_map_zone *z = &def->zones[i];

        if (z->kind != WAH_MAP_ZONE_ROOM || z->w == 0u || z->h == 0u) {
            continue;
        }
        cx += (int)z->x + (int)z->w / 2;
        cy += (int)z->y + (int)z->h / 2;
        n++;
    }
    if (n > 0) {
        cx /= n;
        cy /= n;
    } else {
        cx = (int)def->width / 2;
        cy = (int)def->height / 2;
    }
    for (i = 0; i < (int)def->width * (int)def->height; i++) {
        int x;
        int y;
        int dx;
        int dy;
        int d;

        if (def->rows[i] != '.') {
            continue;
        }
        x = i % (int)def->width;
        y = i / (int)def->width;
        if (x <= 0 || y <= 0 || x >= (int)def->width - 1 ||
            y >= (int)def->height - 1) {
            continue;
        }
        dx = x - cx;
        dy = y - cy;
        d = dx * dx + dy * dy;
        if (bx == 0 && by == 0) {
            best_d = d;
            bx = x;
            by = y;
            continue;
        }
        if (d < best_d) {
            best_d = d;
            bx = x;
            by = y;
        }
    }
    m->pat_x = (uint8_t)bx;
    m->pat_y = (uint8_t)by;
}

/* T-0143: все улья зачищены — Патриарх ждёт игрока в зале (WAIT). */
static void patriarch_spawn(wah_mission *m)
{
    m->patriarch_spawned = 1u;
    if (m->patriarch.hp_max <= 0) {
        wah_patriarch_init(&m->patriarch, WAH_PATRIARCH_HP);
    }
}

/* T-0141 (TZ_V9 §3): цели по номеру миссии:
 * 1 — выход; 2,5,11..14 — улей+выход; 3,6,15..18 — реликвия+выход;
 * 4,7..10,19 — маркеры+выход; 20 — финал: улей (4 улья) + Патриарх (T-0143). */
static wah_goal_kind goal_for_mission(int mission_no)
{
    if (mission_no <= 1) {
        return WAH_GOAL_EXIT;
    }
    if (mission_no == 2 || mission_no == 5 || mission_no == 20 ||
        (mission_no >= 11 && mission_no <= 14)) {
        return WAH_GOAL_SEAL_EXIT;
    }
    if (mission_no == 3 || mission_no == 6 ||
        (mission_no >= 15 && mission_no <= 18)) {
        return WAH_GOAL_OBJECT_EXIT;
    }
    return WAH_GOAL_MARKERS_EXIT;
}

int wah_mission_goal_kind(int mission_no)
{
    return (int)goal_for_mission(mission_no);
}

/* T-0113/0141: лорные имена/результаты целей-точек по миссии (1..20) и типу.
 * Индекс строки — (mission_no-1)*3 + (kind-1): [1] ОСМОТРЕТЬ, [2] ВКЛЮЧИТЬ,
 * [3] ОТКЛЮЧИТЬ; все три строки заполнены на каждую миссию (60 записей). */
static const wah_goal_lore GOAL_LORE[WAH_MISSION_COUNT * 3] = {
    /* 1 */
    { "КОГИТАТОРНАЯ КЕЛЬЯ", "КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ", "КЕЛЬЯ" },
    { "ТЕЛЕПОРТНАЯ КАМЕРА", "АППАРАТ АКТИВЕН", "ТЕЛЕПОРТ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 2 */
    { "АПТЕЧНАЯ КАМЕРА", "ШКАФЫ ВСКРЫТЫ — ЛЕКАРСТВ НЕТ", "АПТЕКА" },
    { "ТЕЛЕПОРТНАЯ КАМЕРА", "АППАРАТ АКТИВЕН", "ТЕЛЕПОРТ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 3 */
    { "РЕЛИКВАРИЙ", "ПЕЧАТЬ ЦЕЛА — РЕЛИКВИЯ РЯДОМ", "РЕЛИКВ." },
    { "ТЕЛЕПОРТНАЯ КАМЕРА", "АППАРАТ АКТИВЕН", "ТЕЛЕПОРТ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 4 */
    { "СЕРВИТОР-СКЛАД", "ОБНАРУЖЕН СКЛАД", "СКЛАД" },
    { "ТЕРМИНАЛ СВЯЗИ", "КАНАЛ ОТКРЫТ", "СВЯЗЬ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 5 */
    { "ИНКУБАТОРНАЯ ПАЛАТА", "КЛАДКА ПУСТА — УЛЕЙ ГЛУБЖЕ", "ПАЛАТА" },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 6 */
    { "КАПИТАНСКИЙ МОСТИК", "ЖУРНАЛ ПРОЧТЁН — КУРС НА ЯДРО", "МОСТИК" },
    { "ТЕЛЕПОРТНАЯ КАМЕРА", "АППАРАТ АКТИВЕН", "ТЕЛЕПОРТ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 7 */
    { "ХОЛОДИЛЬНАЯ КАМЕРА", "ТРУПЫ В НАЛЕДИ — СЛЕД ВЕДЁТ ВНИЗ", "ХОЛОД." },
    { "КРИО-ТЕРМИНАЛ", "РАЗМОРОЗКА ЗАПУЩЕНА", "КРИО" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 8 */
    { "НАСОСНАЯ СТАНЦИЯ", "НАСОСЫ СУХИЕ — ВОДА УШЛА", "НАСОС" },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 9 */
    { "ГРУЗОВОЙ ТРЮМ", "КОНТЕЙНЕРЫ ВСКРЫТЫ ИЗНУТРИ", "ГРУЗ" },
    { "ТЕРМИНАЛ СВЯЗИ", "КАНАЛ ОТКРЫТ", "СВЯЗЬ" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 10 */
    { "ДОКОВАЯ ШАХТА", "ШЛЮЗ ЗАКЛИНЕН ИЗНУТРИ", "ДОК" },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 11 */
    { "ОПЕРАЦИОННАЯ", "СТОЛ ПУСТ — КРОВЬ СВЕЖАЯ", "ОПЕР." },
    { "АВТОДОК", "РЕАНИМАЦИЯ ВКЛЮЧЕНА", "АВТОДОК" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 12 */
    { "РЕАКТОРНЫЙ ЗАЛ", "СТЕРЖНИ В НОРМЕ — ТЕПЛО", "РЕАКТОР" },
    { "ТЕРМИНАЛ СВЯЗИ", "КАНАЛ ОТКРЫТ", "СВЯЗЬ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 13 */
    { "ОРУЖЕЙНЫЙ СКЛАД", "ПИРАМИДЫ ПУСТЫ — ВСЁ ВЫНЕСЛИ", "ОРУЖ." },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 14 */
    { "ГЕНЕРАТОРНЫЙ ЗАЛ", "ТУРБИНЫ МОЛЧАТ — ТОК В НОРМЕ", "ГЕНЗАЛ" },
    { "ТЕРМИНАЛ СВЯЗИ", "КАНАЛ ОТКРЫТ", "СВЯЗЬ" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 15 */
    { "КОСТЯНОЙ КОРИДОР", "СТЕНЫ ДЫШАТ — ТУТ ГНЕЗДО", "КОРИДОР" },
    { "АВТОДОК", "РЕАНИМАЦИЯ ВКЛЮЧЕНА", "АВТОДОК" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 16 */
    { "СБОРОЧНЫЙ СТАПЕЛЬ", "КОРПУС КОРАБЛЯ ЗАРОС", "СТАПЕЛЬ" },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 17 */
    { "УЛЬЕВАЯ КАМЕРА", "СТЕНЫ ИЗ СМОЛЫ — ГНЕЗДО РЯДОМ", "КАМЕРА" },
    { "ТЕРМИНАЛ СВЯЗИ", "КАНАЛ ОТКРЫТ", "СВЯЗЬ" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 18 */
    { "ТИХИЙ ОТСЕК", "НИ ЗВУКА — ОНИ ЖДУТ", "ОТСЕК" },
    { "АВТОДОК", "РЕАНИМАЦИЯ ВКЛЮЧЕНА", "АВТОДОК" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" },
    /* 19 */
    { "ВРАТА ГНЕЗДА", "ПЕЧАТЬ НА ВРАТАХ ЦЕЛА", "ВРАТА" },
    { "СИГНАЛЬНЫЙ МАЯК", "МАЯК ВКЛЮЧЁН — ЗОВ УШЁЛ", "МАЯК" },
    { "ГЕНЕРАТОР", "ТОК В НОРМЕ", "ГЕНЕР." },
    /* 20 */
    { "ЗАЛ ПАТРИАРХА", "ОН ЗДЕСЬ — ДЫШИТ ТЯЖЕЛО", "ЗАЛ" },
    { "РИТУАЛЬНЫЙ КРУГ", "КРУГ ЗАМКНУТ — ГНЕЗДО УКАЗАНО", "КРУГ" },
    { "КИСЛОРОДНЫЙ УЗЕЛ", "ПОДАЧА ПЕРЕКРЫТА", "УЗЕЛ" }
};

const wah_goal_lore *wah_mission_goal_lore(int mission_no, int kind)
{
    int idx;

    if (mission_no < 1 || mission_no > WAH_MISSION_COUNT) {
        return NULL;
    }
    switch (kind) {
    case WAH_GOAL_POINT_EXAMINE:
        kind = 1;
        break;
    case WAH_GOAL_POINT_SWITCH_ON:
        kind = 2;
        break;
    case WAH_GOAL_POINT_SWITCH_OFF:
        kind = 3;
        break;
    default:
        return NULL;
    }
    idx = (mission_no - 1) * 3 + (kind - 1);
    return &GOAL_LORE[idx];
}

void wah_mission_goal_plan(int mission_no, int *examine, int *sw_on, int *sw_off)
{
    int ex = 0;
    int on = 0;
    int off = 0;

    /* T-0140 (TZ_V9 §2): миссия 1 — 2 точки; 1–4 → 2, 5–9 → 3, 10–20 → 4.
     * Виды — как в T-0105: пара ОСМОТРЕТЬ + терминал (чёт — ВКЛЮЧИТЬ, нечёт —
     * ОТКЛЮЧИТЬ), с 5-й миссии оба терминала, с 10-й — два осмотра. */
    if (mission_no <= 4) {
        ex = 1;
        if (mission_no % 2 == 0) {
            off = 1;
        } else {
            on = 1;
        }
    } else if (mission_no <= 9) {
        ex = 1;
        on = 1;
        off = 1;
    } else {
        ex = 2;
        on = 1;
        off = 1;
    }
    if (examine != NULL) {
        *examine = ex;
    }
    if (sw_on != NULL) {
        *sw_on = on;
    }
    if (sw_off != NULL) {
        *sw_off = off;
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
    /* T-0102: первая волна — через 12 с и без броска на пустоту. */
    m->first_wave = 1u;
    m->timer_ms = WAH_MISSION_FIRST_WAVE_MS;
    m->goal = goal_for_mission(mission_no);
    /* T-0100: общий таймер миссии T = 120 + 2*(W+H) с. */
    m->time_total_ms = (WAH_MISSION_TIME_BASE_S +
                        WAH_MISSION_TIME_PER_TILE_S *
                            (double)((int)def->width + (int)def->height)) *
                       1000.0;
    m->time_left_ms = m->time_total_ms;
    /* T-0140: шкала ТРЕВОГА; множитель роста сбрасывается в новой миссии. */
    m->alarm = 0.0;
    m->alarm_mult = 1.0;
    m->goal_mark = WAH_GOAL_MARK_NONE;
    /* T-0088: на карте без '!'-тайла (cm1) «запечатать улей» — кампанийная
     * комната ROOM (cleanse из оригинальной миссии), иначе улей не взять. */
    m->seal_uses_rooms =
        (m->goal == WAH_GOAL_SEAL_EXIT && !map_has_tile(def, '!')) ? 1u : 0u;
    /* T-0143 (TZ_V9 §5): финал — 4 улья (ROOM-зоны cleanse) и Патриарх в зале. */
    m->seal_need = (mission_no == WAH_MISSION_COUNT) ? WAH_MISSION_FINAL_ULERS : 1u;
    if (mission_no == WAH_MISSION_COUNT) {
        patriarch_pick_tile(m);
    }
    wah_patriarch_init(&m->patriarch, WAH_PATRIARCH_HP);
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
    return (m->phase == WAH_WAVE_IDLE && !m->mission_done && !m->failed &&
            !m->ambush_active && !wah_mission_patriarch_active(m))
               ? 1
               : 0;
}

int wah_mission_combat_active(const wah_mission *m)
{
    if (m == NULL) {
        return 0;
    }
    return (m->phase == WAH_WAVE_HUNT || m->ambush_active) ? 1 : 0;
}

/* ---- T-0143 (TZ_V9 §5): финал миссии 20 — 4 улья и Патриарх ---- */

uint8_t wah_mission_seal_need(const wah_mission *m)
{
    if (m == NULL || m->seal_need == 0u) {
        return 1u;
    }
    return m->seal_need;
}

int wah_mission_seals_done(const wah_mission *m)
{
    return (m != NULL) ? (int)m->seal_count : 0;
}

int wah_mission_patriarch_spawned(const wah_mission *m)
{
    return (m != NULL && m->patriarch_spawned) ? 1 : 0;
}

int wah_mission_patriarch_active(const wah_mission *m)
{
    if (m == NULL || !m->patriarch_spawned) {
        return 0;
    }
    switch (m->patriarch.state) {
    case WAH_PAT_RHYTHM:
    case WAH_PAT_WINDUP:
    case WAH_PAT_PARRY:
    case WAH_PAT_REPLY:
        return 1;
    default:
        return 0;
    }
}

int wah_mission_patriarch_update(wah_mission *m, double dt_ms, int px, int py,
                                 struct wah_game *g)
{
    int dmg;

    if (m == NULL || m->mission_no != WAH_MISSION_COUNT ||
        !m->patriarch_spawned) {
        return 0;
    }
    if (m->patriarch.state == WAH_PAT_WAIT) {
        int dx = px - (int)m->pat_x;
        int dy = py - (int)m->pat_y;

        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        /* Подошёл к Патриарху — начался обмен (TZ_V9 §5). */
        if (dx + dy <= WAH_MISSION_PATRIARCH_DIST) {
            wah_patriarch_start(&m->patriarch);
        }
    }
    dmg = wah_patriarch_update(&m->patriarch, dt_ms);
    if (dmg > 0 && g != NULL) {
        wah_combat_damage_apply(g, (uint32_t)dmg);
        if (g->marine.hp == 0u || g->pendingDeath) {
            wah_patriarch_player_dead(&m->patriarch);
        }
    }
    return dmg;
}

int wah_mission_patriarch_press_b(wah_mission *m)
{
    if (m == NULL || m->mission_no != WAH_MISSION_COUNT ||
        !m->patriarch_spawned) {
        return 0;
    }
    if (m->patriarch.state == WAH_PAT_WAIT) {
        return 0;
    }
    return wah_patriarch_press_b(&m->patriarch);
}

int wah_mission_exit_open(const wah_mission *m)
{
    int base = 0;

    if (m == NULL) {
        return 0;
    }
    if (m->exit_forced) {
        return 1; /* T-0140: ВКЛЮЧИТЬ терминал открыл выход */
    }
    switch (m->goal) {
    case WAH_GOAL_EXIT:
        base = 1;
        break;
    case WAH_GOAL_SEAL_EXIT:
        base = m->sealed ? 1 : 0;
        if (m->mission_no == WAH_MISSION_COUNT) {
            /* T-0143: финал — выход только после победы над Патриархом. */
            base = (m->patriarch_spawned &&
                    wah_patriarch_victory(&m->patriarch)) ? 1 : 0;
        }
        break;
    case WAH_GOAL_MARKERS_EXIT:
        base = (m->markers_taken >= m->markers_need) ? 1 : 0;
        break;
    case WAH_GOAL_OBJECT_EXIT:
        base = m->object_taken ? 1 : 0;
        break;
    default:
        base = 0;
        break;
    }
    /* T-0105: цели-точки тоже должны быть выполнены (0 точек — как раньше). */
    if (!base) {
        return 0;
    }
    return (m->goal_point_done_count >= m->goal_point_count) ? 1 : 0;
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

/* T-0095: BFS-буферы поиска ближайшего проходимого тайла (один экземпляр
 * игры на процесс — статика, чтобы не есть стек ESP32). */
static uint8_t mm_spawn_seen[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
static uint16_t mm_spawn_queue[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];

static int spawn_tile_free(const wah_mission *m, int x, int y, int px, int py)
{
    if (x == px && y == py) {
        return 0; /* не спавним в тайл игрока */
    }
    if (mob_at(m, x, y) >= 0) {
        return 0; /* тайл занят */
    }
    return 1;
}

/* T-0095: ближайший (по BFS) проходимый и свободный тайл от (sx,sy).
 * Спавн-точки карт стоят в стенах '#' — моб там не ходил (dist=255) и волна
 * висела в HUNT; теперь моб встаёт на ближайший пол. 1 — нашли (*ox,*oy). */
static int nearest_open_tile(const wah_mission *m, int sx, int sy, int px, int py,
                             int *ox, int *oy)
{
    static const int bdx[4] = { 0, 1, 0, -1 };
    static const int bdy[4] = { -1, 0, 1, 0 };
    const wah_map_def *def = m->def;
    int W;
    int H;
    int N;
    int head;
    int tail;
    int start;

    if (def == NULL || def->rows == NULL) {
        return 0;
    }
    W = (int)def->width;
    H = (int)def->height;
    N = W * H;
    if (sx < 0 || sy < 0 || sx >= W || sy >= H || N > (int)sizeof(mm_spawn_seen)) {
        return 0;
    }
    memset(mm_spawn_seen, 0, (size_t)N);
    start = sy * W + sx;
    mm_spawn_seen[start] = 1u;
    mm_spawn_queue[0] = (uint16_t)start;
    head = 0;
    tail = 1;
    while (head < tail) {
        int node = (int)mm_spawn_queue[head++];
        int x = node % W;
        int y = node / W;
        int k;

        if (def->rows[node] != '#' && spawn_tile_free(m, x, y, px, py)) {
            *ox = x;
            *oy = y;
            return 1;
        }
        for (k = 0; k < 4; k++) {
            int nx = x + bdx[k];
            int ny = y + bdy[k];
            int ni;

            if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                continue;
            }
            ni = ny * W + nx;
            if (mm_spawn_seen[ni]) {
                continue;
            }
            mm_spawn_seen[ni] = 1u;
            mm_spawn_queue[tail++] = (uint16_t)ni;
        }
    }
    return 0;
}

/* T-0142 (TZ_V10 §1C): остаток бюджета B(m) — сколько ещё генокрадов миссия
 * имеет право выставить (всего за миссию, не одновременно). */
static int budget_left(const wah_mission *m)
{
    int b;

    if (m == NULL) {
        return 0;
    }
    b = wah_bal_total((int)m->mission_no) - (int)m->spawn_total;
    return (b > 0) ? b : 0;
}

/* T-0142: свободный слот моба. m->mob_count — верхняя вода (high-water),
 * мёртвые слоты (alive=0) переиспользуются: без этого массив 32 слота не
 * вмещает B(20)=46 за миссию, а обнуление mob_count на волне стирало
 * стартовую плотность. */
static int slot_alloc(wah_mission *m)
{
    int i;

    for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
        if (!m->mobs[i].alive) {
            return i;
        }
    }
    return -1;
}

static void mob_put(wah_mission *m, int idx, int x, int y)
{
    m->mobs[idx].alive = 1u;
    m->mobs[idx].x = (uint8_t)x;
    m->mobs[idx].y = (uint8_t)y;
    if (idx + 1 > (int)m->mob_count) {
        m->mob_count = (uint8_t)(idx + 1);
    }
}

static int spawn_one(wah_mission *m, int px, int py)
{
    const wah_map_def *def = m->def;
    int n;
    uint32_t start;
    int k;
    int slot;

    if (def == NULL || def->spawn_count == 0u) {
        return 0;
    }
    if (budget_left(m) <= 0) {
        return 0; /* T-0142: бюджет B(m) исчерпан — новых генокрадов нет */
    }
    n = (int)def->spawn_count;
    start = ms_rand(m) % (uint32_t)n;
    for (k = 0; k < n; k++) {
        int idx = (int)((start + (uint32_t)k) % (uint32_t)n);
        int sx = (int)def->spawns[idx].x;
        int sy = (int)def->spawns[idx].y;
        int tx = sx;
        int ty = sy;

        /* T-0095: точка в стене/занята — ближайший проходимый тайл по BFS. */
        if (!nearest_open_tile(m, sx, sy, px, py, &tx, &ty)) {
            continue;
        }
        slot = slot_alloc(m);
        if (slot < 0) {
            return 0; /* T-0142: все 32 слота заняты */
        }
        mob_put(m, slot, tx, ty);
        m->spawn_total++; /* T-0142: бюджет B(m) */
        m->wave_spawned++;
        m->wave_alive++;
        return 1;
    }
    return 0;
}

int wah_mission_wave_size(int mission_no)
{
    /* T-0142 (TZ_V10 §1C): формула волны — в core/balance.h, не дублировать. */
    return wah_bal_wave(mission_no);
}

/* T-0140 (TZ_V9 §2): «ПРОБУЖДЕНИЕ» — шкала дошла до 100, волна по ТЗ.
 * Броска d100 на пустоту больше нет; шкала → 0, множитель роста +0.25.
 * T-0142: волна режется остатком бюджета B(m); бюджет исчерпан → 0. */
static int wave_wake(wah_mission *m, int px, int py)
{
    int tot = wah_mission_wave_size((int)m->mission_no);
    int left = budget_left(m);

    (void)px;
    (void)py;
    if (left <= 0) {
        return 0; /* T-0142: генокрадов за миссию больше нет */
    }
    if (tot > left) {
        tot = left;
    }
    if (tot > (int)WAH_MAP_MAX_ALIENS) {
        tot = (int)WAH_MAP_MAX_ALIENS;
    }
    if (tot < 1) {
        tot = 1;
    }
    /* T-0142: стартовая плотность/остатки не стираются — волна добавляется к
     * живым, mob_count не обнуляется (слоты выдаёт slot_alloc). Живые мобы
     * входят в wave_alive, иначе волна «закрывалась» бы при живых врагах. */
    {
        int i;
        uint8_t alive = 0u;

        for (i = 0; i < (int)m->mob_count; i++) {
            if (m->mobs[i].alive) {
                alive++;
            }
        }
        m->wave_alive = alive;
    }
    m->wave_empty = 0u;
    m->first_wave = 0u;
    m->wave_total = (uint8_t)tot;
    m->wave_spawned = 0u;
    m->hunt_ms = 0.0;
    m->spawn_ms = WAH_WAVE_SPAWN_INTERVAL_MS; /* первый — сразу на входе в SPAWN */
    m->phase = WAH_WAVE_SPAWN;
    m->waves_started++;
    m->alarm = 0.0;
    m->alarm_mult += WAH_ALARM_MULT_STEP;
    if (m->alarm_mult > WAH_ALARM_MULT_MAX) {
        m->alarm_mult = WAH_ALARM_MULT_MAX;
    }
    return 1;
}

/* T-0142 (TZ_V10 §1C): стартовая плотность — по генокраду на спавн-точку карты
 * плюс m/3 из случайных проходимых тайлов, в пределах бюджета B(m).
 * wave_* не трогаются (идёт WAVE_IDLE). Возвращает число заспавненных. */
int wah_mission_start_density(wah_mission *m, int px, int py)
{
    const wah_map_def *def;
    int got = 0;
    int i;
    int extra;
    int att;
    int slot;

    if (m == NULL || m->def == NULL || m->def->rows == NULL ||
        m->def->width == 0u || m->def->height == 0u) {
        return 0;
    }
    def = m->def;
    for (i = 0; i < (int)def->spawn_count; i++) {
        int tx = 0;
        int ty = 0;

        if (budget_left(m) <= 0) {
            break;
        }
        if (!nearest_open_tile(m, (int)def->spawns[i].x, (int)def->spawns[i].y,
                               px, py, &tx, &ty)) {
            continue;
        }
        slot = slot_alloc(m);
        if (slot < 0) {
            break;
        }
        mob_put(m, slot, tx, ty);
        m->spawn_total++;
        got++;
    }
    extra = wah_bal_start_extra((int)m->mission_no);
    for (att = 0; extra > 0 && att < 400; att++) {
        int x;
        int y;

        if (budget_left(m) <= 0) {
            break;
        }
        x = (int)(ms_rand(m) % (uint32_t)def->width);
        y = (int)(ms_rand(m) % (uint32_t)def->height);
        if (def->rows[y * (int)def->width + x] == '#') {
            continue;
        }
        if (!spawn_tile_free(m, x, y, px, py)) {
            continue;
        }
        slot = slot_alloc(m);
        if (slot < 0) {
            break;
        }
        mob_put(m, slot, x, y);
        m->spawn_total++;
        got++;
        extra--;
    }
    return got;
}

double wah_mission_alarm_add(wah_mission *m, double amount)
{
    if (m == NULL) {
        return 0.0;
    }
    if (amount > 0.0) {
        double mult = (m->alarm_mult > 0.0) ? m->alarm_mult : 1.0;

        amount *= mult;
    }
    m->alarm += amount;
    if (m->alarm < 0.0) {
        m->alarm = 0.0;
    }
    if (m->alarm > WAH_ALARM_MAX) {
        m->alarm = WAH_ALARM_MAX;
    }
    return m->alarm;
}

void wah_mission_alarm_step(wah_mission *m)
{
    (void)wah_mission_alarm_add(m, WAH_ALARM_STEP);
}

void wah_mission_alarm_shot(wah_mission *m)
{
    (void)wah_mission_alarm_add(m, WAH_ALARM_SHOT);
}

void wah_mission_alarm_melee(wah_mission *m)
{
    (void)wah_mission_alarm_add(m, WAH_ALARM_MELEE);
}

/* T-0100: скрытая засада-ловушка. Одноразовая, не рисуется. */
int wah_mission_trap_count_calc(int w, int h)
{
    /* T-0142: 4 + (W+H)/20 — из core/balance.h (без ранга). */
    return wah_bal_traps(w, h);
}

static int trap_excluded(const wah_mission *m, int x, int y, int sx, int sy)
{
    const wah_map_def *def = m->def;
    char t;
    int i;

    if (def == NULL || def->rows == NULL) {
        return 1;
    }
    if (x < 0 || y < 0 || x >= (int)def->width || y >= (int)def->height) {
        return 1;
    }
    t = def->rows[y * (int)def->width + x];
    if (t == '#' || t == '!' || t == '^') {
        return 1;
    }
    /* Не ближе 3 тайлов от старта (манхэттен). */
    {
        int dx = x - sx;
        int dy = y - sy;
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        if (dx + dy < WAH_MISSION_TRAP_DIST) {
            return 1;
        }
    }
    /* Выход/ROOM-зоны. */
    for (i = 0; i < (int)def->zone_count; i++) {
        const wah_map_zone *z = &def->zones[i];
        if (z->w == 0u || z->h == 0u) {
            continue;
        }
        if (x >= (int)z->x && x < (int)z->x + (int)z->w && y >= (int)z->y &&
            y < (int)z->y + (int)z->h) {
            return 1;
        }
    }
    /* Объекты/маркеры. */
    for (i = 0; i < (int)def->object_count; i++) {
        if ((int)def->objects[i].x == x && (int)def->objects[i].y == y) {
            return 1;
        }
    }
    return 0;
}

void wah_mission_setup_traps(wah_mission *m, int sx, int sy)
{
    static uint8_t cand_x[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    static uint8_t cand_y[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    const wah_map_def *def;
    int W;
    int H;
    int i;
    int n = 0;
    int k;

    if (m == NULL || m->def == NULL || m->def->rows == NULL) {
        return;
    }
    def = m->def;
    W = (int)def->width;
    H = (int)def->height;
    if (W * H > (int)sizeof(cand_x)) {
        return;
    }
    for (i = 0; i < W * H; i++) {
        int x = i % W;
        int y = i / W;
        if (trap_excluded(m, x, y, sx, sy)) {
            continue;
        }
        cand_x[n] = (uint8_t)x;
        cand_y[n] = (uint8_t)y;
        n++;
    }
    m->trap_count = 0u;
    m->traps_triggered = 0u;
    m->trap_start_x = (uint8_t)sx;
    m->trap_start_y = (uint8_t)sy;
    k = wah_mission_trap_count_calc(W, H);
    if (k > (int)WAH_MISSION_MAX_TRAPS) {
        k = (int)WAH_MISSION_MAX_TRAPS;
    }
    for (i = 0; i < k && n > 0; i++) {
        int j = (int)(ms_rand(m) % (uint32_t)n);
        int tx = (int)cand_x[j];
        int ty = (int)cand_y[j];

        /* Выбранный тайл меняем с последним — без повторов. */
        cand_x[j] = cand_x[n - 1];
        cand_y[j] = cand_y[n - 1];
        n--;
        m->trap_x[i] = (uint8_t)tx;
        m->trap_y[i] = (uint8_t)ty;
        m->trap_armed[i] = 1u;
        m->trap_count = (uint8_t)(i + 1);
    }
}

int wah_mission_trap_check(wah_mission *m, int x, int y)
{
    int i;

    if (m == NULL || m->mission_done || m->failed || m->ambush_active) {
        return 0;
    }
    for (i = 0; i < (int)m->trap_count; i++) {
        if (!m->trap_armed[i]) {
            continue;
        }
        if ((int)m->trap_x[i] == x && (int)m->trap_y[i] == y) {
            m->trap_armed[i] = 0u; /* одноразовая */
            m->traps_triggered++;
            return 1;
        }
    }
    return 0;
}

/* T-0139: seed миссии от часов. mix32 от свёрнутых clock/no/level/done/prev. */
uint32_t wah_mission_seed_mix(uint64_t clock_ms, uint32_t mission_no,
                              uint32_t level, uint32_t missions_done,
                              uint32_t prev_seed)
{
    uint32_t h = (uint32_t)((clock_ms >> 32) ^ clock_ms);

    h ^= mission_no * 0x9E3779B1u;
    h ^= level * 0x85EBCA6Bu;
    h ^= missions_done * 0xC2B2AE35u;
    h ^= prev_seed;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return (h != 0u) ? h : 0x9E3779B9u;
}

/* T-0139: тайл годится для перестановки ловушки при миграции. */
static int trap_migrate_tile_ok(const wah_mission *m, int x, int y, int px,
                                int py)
{
    int i;

    if (trap_excluded(m, x, y, (int)m->trap_start_x, (int)m->trap_start_y)) {
        return 0;
    }
    {
        int dx = x - px;
        int dy = y - py;

        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        if (dx + dy < WAH_MISSION_TRAP_MIGRATE_DIST) {
            return 0;
        }
    }
    for (i = 0; i < (int)m->goal_point_count; i++) {
        if ((int)m->goal_point_x[i] == x && (int)m->goal_point_y[i] == y) {
            return 0;
        }
    }
    for (i = 0; i < (int)m->trap_count; i++) {
        if (m->trap_armed[i] && (int)m->trap_x[i] == x &&
            (int)m->trap_y[i] == y) {
            return 0;
        }
    }
    for (i = 0; i < (int)m->mob_count; i++) {
        if (m->mobs[i].alive && (int)m->mobs[i].x == x &&
            (int)m->mobs[i].y == y) {
            return 0;
        }
    }
    return 1;
}

int wah_mission_migrate_traps(wah_mission *m, int px, int py)
{
    static uint8_t cand_x[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    static uint8_t cand_y[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    uint8_t armed[WAH_MISSION_MAX_TRAPS];
    uint8_t orig_x[WAH_MISSION_MAX_TRAPS];
    uint8_t orig_y[WAH_MISSION_MAX_TRAPS];
    const wah_map_def *def;
    int W;
    int H;
    int armed_n = 0;
    int k2;
    int i;
    int n = 0;
    int done = 0;

    if (m == NULL || m->def == NULL || m->def->rows == NULL) {
        return 0;
    }
    if (m->mission_done || m->failed) {
        return 0;
    }
    def = m->def;
    W = (int)def->width;
    H = (int)def->height;
    if (W * H > (int)sizeof(cand_x)) {
        return 0;
    }
    k2 = 1 + (int)m->mission_no / 6;
    if (k2 > (int)WAH_MISSION_MAX_TRAPS) {
        k2 = (int)WAH_MISSION_MAX_TRAPS;
    }
    for (i = 0; i < (int)m->trap_count; i++) {
        if (m->trap_armed[i]) {
            armed[armed_n++] = (uint8_t)i;
        }
    }
    if (armed_n == 0) {
        return 0;
    }
    if (k2 > armed_n) {
        k2 = armed_n;
    }
    /* Снимаем k2 случайных ещё не сработавших ловушек. */
    for (i = 0; i < k2; i++) {
        int j = i + (int)(ms_rand(m) % (uint32_t)(armed_n - i));
        uint8_t tmp = armed[i];

        armed[i] = armed[j];
        armed[j] = tmp;
        m->trap_armed[armed[i]] = 0u;
        orig_x[i] = m->trap_x[armed[i]];
        orig_y[i] = m->trap_y[armed[i]];
    }
    for (i = 0; i < W * H; i++) {
        int x = i % W;
        int y = i / W;
        int skip = 0;
        int j;

        if (!trap_migrate_tile_ok(m, x, y, px, py)) {
            continue;
        }
        /* Снятая ловушка не возвращается на свой старый тайл. */
        for (j = 0; j < k2; j++) {
            if (x == (int)orig_x[j] && y == (int)orig_y[j]) {
                skip = 1;
                break;
            }
        }
        if (skip) {
            continue;
        }
        cand_x[n] = (uint8_t)x;
        cand_y[n] = (uint8_t)y;
        n++;
    }
    for (i = 0; i < k2 && n > 0; i++) {
        int j = (int)(ms_rand(m) % (uint32_t)n);
        int ti = (int)armed[i];

        m->trap_x[ti] = cand_x[j];
        m->trap_y[ti] = cand_y[j];
        m->trap_armed[ti] = 1u;
        cand_x[j] = cand_x[n - 1];
        cand_y[j] = cand_y[n - 1];
        n--;
        done++;
    }
    /* Не хватило плиток — снятые ловушки возвращаем на место. */
    for (i = done; i < k2; i++) {
        int ti = (int)armed[i];

        m->trap_x[ti] = orig_x[i];
        m->trap_y[ti] = orig_y[i];
        m->trap_armed[ti] = 1u;
    }
    return done;
}

/* T-0105: цели-точки. */
int wah_mission_goal_points_total(const wah_mission *m)
{
    return (m != NULL) ? (int)m->goal_point_count : 0;
}

int wah_mission_goal_points_done(const wah_mission *m)
{
    return (m != NULL) ? (int)m->goal_point_done_count : 0;
}

int wah_mission_goal_examine_total(const wah_mission *m)
{
    int i;
    int n = 0;

    if (m == NULL) {
        return 0;
    }
    for (i = 0; i < (int)m->goal_point_count; i++) {
        if (m->goal_point_type[i] == WAH_GOAL_POINT_EXAMINE) {
            n++;
        }
    }
    return n;
}

int wah_mission_goal_examine_done(const wah_mission *m)
{
    int i;
    int n = 0;

    if (m == NULL) {
        return 0;
    }
    for (i = 0; i < (int)m->goal_point_count; i++) {
        if (m->goal_point_type[i] == WAH_GOAL_POINT_EXAMINE &&
            m->goal_point_done[i]) {
            n++;
        }
    }
    return n;
}

int wah_mission_goal_point_at(const wah_mission *m, int x, int y)
{
    int i;

    if (m == NULL) {
        return -1;
    }
    for (i = 0; i < (int)m->goal_point_count; i++) {
        if ((int)m->goal_point_x[i] == x && (int)m->goal_point_y[i] == y) {
            return i;
        }
    }
    return -1;
}

void wah_mission_clear_goals(wah_mission *m)
{
    if (m == NULL) {
        return;
    }
    m->goal_point_count = 0u;
    m->goal_point_done_count = 0u;
    memset(m->goal_point_x, 0, sizeof(m->goal_point_x));
    memset(m->goal_point_y, 0, sizeof(m->goal_point_y));
    memset(m->goal_point_type, 0, sizeof(m->goal_point_type));
    memset(m->goal_point_done, 0, sizeof(m->goal_point_done));
}

int wah_mission_objectives_total(const wah_mission *m)
{
    int n;

    if (m == NULL) {
        return 0;
    }
    n = (int)m->goal_point_count;
    switch (m->goal) {
    case WAH_GOAL_SEAL_EXIT:
        n += 1;
        break;
    case WAH_GOAL_MARKERS_EXIT:
        n += (int)m->markers_need;
        break;
    case WAH_GOAL_OBJECT_EXIT:
        n += 1;
        break;
    default:
        break;
    }
    return n;
}

int wah_mission_objectives_done(const wah_mission *m)
{
    int n;

    if (m == NULL) {
        return 0;
    }
    n = (int)m->goal_point_done_count;
    switch (m->goal) {
    case WAH_GOAL_SEAL_EXIT:
        if (m->sealed) {
            n += 1;
        }
        break;
    case WAH_GOAL_MARKERS_EXIT:
        n += (int)m->markers_taken;
        break;
    case WAH_GOAL_OBJECT_EXIT:
        if (m->object_taken) {
            n += 1;
        }
        break;
    default:
        break;
    }
    return n;
}

/* T-0105: тайл годится под цель-точку? Проходимый (не '#', '!', '^'), не
 * start, манхэттен от старта >= 8, не exit-зона, не засада. */
static int goal_point_tile_ok(const wah_mission *m, int x, int y, int sx, int sy)
{
    const wah_map_def *def = m->def;
    int dx;
    int dy;
    int i;
    char t;

    if (def == NULL || def->rows == NULL) {
        return 0;
    }
    if (x < 0 || y < 0 || x >= (int)def->width || y >= (int)def->height) {
        return 0;
    }
    t = def->rows[y * (int)def->width + x];
    if (t == '#' || t == '!' || t == '^') {
        return 0;
    }
    dx = x - sx;
    dy = y - sy;
    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    if (dx + dy < WAH_MISSION_GOAL_MIN_DIST) {
        return 0;
    }
    for (i = 0; i < (int)def->zone_count; i++) {
        const wah_map_zone *z = &def->zones[i];
        if (z->kind != WAH_MAP_ZONE_EXIT || z->w == 0u || z->h == 0u) {
            continue;
        }
        if (x >= (int)z->x && x < (int)z->x + (int)z->w &&
            y >= (int)z->y && y < (int)z->y + (int)z->h) {
            return 0;
        }
    }
    for (i = 0; i < (int)m->trap_count; i++) {
        if (m->trap_armed[i] && (int)m->trap_x[i] == x &&
            (int)m->trap_y[i] == y) {
            return 0;
        }
    }
    return 1;
}

static int goal_point_far_enough(const wah_mission *m, int x, int y)
{
    int i;

    for (i = 0; i < (int)m->goal_point_count; i++) {
        int dx = x - (int)m->goal_point_x[i];
        int dy = y - (int)m->goal_point_y[i];

        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        if (dx + dy < WAH_MISSION_GOAL_MIN_GAP) {
            return 0;
        }
    }
    return 1;
}

static int object_is_goal_target(const wah_mission *m, int idx)
{
    if (m->goal == WAH_GOAL_MARKERS_EXIT && idx < (int)m->markers_need) {
        return 1;
    }
    if (m->goal == WAH_GOAL_OBJECT_EXIT && idx == 0) {
        return 1;
    }
    return 0;
}

void wah_mission_setup_goals(wah_mission *m, int sx, int sy)
{
    static uint8_t cand_x[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    static uint8_t cand_y[WAH_MAP_MAX_DIM * WAH_MAP_MAX_DIM];
    const wah_map_def *def;
    uint8_t types[WAH_MISSION_MAX_GOALS];
    int ex;
    int on;
    int off;
    int total = 0;
    int i;
    int n = 0;
    int W;
    int H;

    if (m == NULL) {
        return;
    }
    wah_mission_clear_goals(m);
    def = m->def;
    if (def == NULL || def->rows == NULL) {
        return;
    }
    wah_mission_goal_plan((int)m->mission_no, &ex, &on, &off);
    while (ex-- > 0 && total < WAH_MISSION_MAX_GOALS) {
        types[total++] = WAH_GOAL_POINT_EXAMINE;
    }
    while (on-- > 0 && total < WAH_MISSION_MAX_GOALS) {
        types[total++] = WAH_GOAL_POINT_SWITCH_ON;
    }
    while (off-- > 0 && total < WAH_MISSION_MAX_GOALS) {
        types[total++] = WAH_GOAL_POINT_SWITCH_OFF;
    }
    if (total == 0) {
        return;
    }
    /* objects[] карты — основа: занимаем под точки, если годятся. */
    for (i = 0; i < (int)def->object_count && m->goal_point_count < total; i++) {
        int ox = (int)def->objects[i].x;
        int oy = (int)def->objects[i].y;

        if (object_is_goal_target(m, i)) {
            continue;
        }
        if (!goal_point_tile_ok(m, ox, oy, sx, sy)) {
            continue;
        }
        if (!goal_point_far_enough(m, ox, oy)) {
            continue;
        }
        m->goal_point_x[m->goal_point_count] = (uint8_t)ox;
        m->goal_point_y[m->goal_point_count] = (uint8_t)oy;
        m->goal_point_type[m->goal_point_count] = types[m->goal_point_count];
        m->goal_point_done[m->goal_point_count] = 0u;
        m->goal_point_count++;
    }
    if (m->goal_point_count >= total) {
        return;
    }
    /* Не хватает — добираем с проходимых тайлов (случайно, без повторов). */
    W = (int)def->width;
    H = (int)def->height;
    if (W * H > (int)sizeof(cand_x)) {
        return;
    }
    for (i = 0; i < W * H; i++) {
        int x = i % W;
        int y = i / W;

        if (!goal_point_tile_ok(m, x, y, sx, sy)) {
            continue;
        }
        cand_x[n] = (uint8_t)x;
        cand_y[n] = (uint8_t)y;
        n++;
    }
    while (m->goal_point_count < total && n > 0) {
        int j = (int)(ms_rand(m) % (uint32_t)n);
        int gx = (int)cand_x[j];
        int gy = (int)cand_y[j];

        cand_x[j] = cand_x[n - 1];
        cand_y[j] = cand_y[n - 1];
        n--;
        if (!goal_point_far_enough(m, gx, gy)) {
            continue;
        }
        m->goal_point_x[m->goal_point_count] = (uint8_t)gx;
        m->goal_point_y[m->goal_point_count] = (uint8_t)gy;
        m->goal_point_type[m->goal_point_count] = types[m->goal_point_count];
        m->goal_point_done[m->goal_point_count] = 0u;
        m->goal_point_count++;
    }
}

/* T-0100: спавн засадников вплотную к игроку (1; 2 при mission_no >= 4). */
int wah_mission_ambush_spawn(wah_mission *m, int px, int py)
{
    static const int adx[4] = { 0, 1, 0, -1 };
    static const int ady[4] = { -1, 0, 1, 0 };
    int want;
    int got = 0;
    int k;
    int slot;

    if (m == NULL || m->def == NULL) {
        return 0;
    }
    want = wah_bal_ambush((int)m->mission_no); /* T-0139/T-0142: 1/2/3/4 */
    if (want > budget_left(m)) {
        want = budget_left(m); /* T-0142: засада тоже из бюджета B(m) */
    }
    for (k = 0; k < 4 && got < want; k++) {
        int nx = px + adx[k];
        int ny = py + ady[k];
        int i;

        if (nx < 0 || ny < 0 || nx >= (int)m->def->width ||
            ny >= (int)m->def->height) {
            continue;
        }
        if (m->def->rows[ny * (int)m->def->width + nx] == '#') {
            continue;
        }
        if (mob_at(m, nx, ny) >= 0) {
            continue;
        }
        /* Не занимать тайл другим засадником (уже добавленным): T-0142 —
         * слоты переиспользуются, поэтому скан по всему массиву. */
        for (i = 0; i < (int)WAH_MAP_MAX_ALIENS; i++) {
            if (m->mobs[i].alive && (int)m->mobs[i].x == nx &&
                (int)m->mobs[i].y == ny) {
                nx = -1;
                break;
            }
        }
        if (nx < 0) {
            continue;
        }
        slot = slot_alloc(m);
        if (slot < 0) {
            break;
        }
        mob_put(m, slot, nx, ny);
        m->spawn_total++; /* T-0142: бюджет B(m) */
        got++;
    }
    /* Свободных соседних нет — ближайший свободный тайл по BFS. */
    while (got < want) {
        int tx = 0;
        int ty = 0;

        if (!nearest_open_tile(m, px, py, px, py, &tx, &ty)) {
            break;
        }
        slot = slot_alloc(m);
        if (slot < 0) {
            break;
        }
        mob_put(m, slot, tx, ty);
        m->spawn_total++; /* T-0142: бюджет B(m) */
        got++;
    }
    if (got <= 0) {
        return 0;
    }
    m->ambush_left = (uint8_t)got;
    m->ambush_active = 1u;
    m->ambushes_sprung++;
    return got;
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
    if (m->failed) {
        return;
    }
    /* T-0139: засада отбита — часть ловушек уходит с насиженных точек. */
    if (m->ambush_migrate_pending) {
        m->ambush_migrate_pending = 0u;
        (void)wah_mission_migrate_traps(m, px, py);
    }
    /* T-0140 (TZ_V9 §2): провала «ВРЕМЯ ВЫШЛО» больше нет — time_left_ms
     * остался только счётчиком времени в миссии для экрана итогов. */
    if (!m->ambush_active && m->time_left_ms > 0.0) {
        m->time_left_ms -= dt_ms;
        if (m->time_left_ms < 0.0) {
            m->time_left_ms = 0.0;
        }
    }
    /* T-0143: Патриарх побеждён — финал миссии 20 пройден. */
    if (m->mission_no == WAH_MISSION_COUNT && m->patriarch_spawned &&
        wah_patriarch_victory(&m->patriarch)) {
        m->mission_done = 1u;
        m->phase = WAH_WAVE_IDLE;
        return;
    }
    /* Цель миссии: выход открыт — и боец в exit-зоне. */
    if (wah_mission_exit_open(m) && wah_mission_exit_zone_hit(m->def, px, py)) {
        m->mission_done = 1u;
        m->phase = WAH_WAVE_IDLE;
        return;
    }
    /* T-0143: финальная дуэль в зале — волны/засады сюда не лезут. */
    if (m->mission_no == WAH_MISSION_COUNT && m->patriarch_spawned) {
        return;
    }
    /* T-0115: пока засадники живы — фаза волны и её таймеры не тикают. */
    if (m->ambush_active) {
        return;
    }
    switch (m->phase) {
    case WAH_WAVE_IDLE:
        /* T-0140: волны — только по шкале ТРЕВОГА (100), таймера-стены нет. */
        m->timer_ms = 0.0;
        if (m->alarm >= WAH_ALARM_MAX) {
            if (m->alarm_skip_wave) {
                m->alarm_skip_wave = 0u; /* ОТКЛЮЧИТЬ терминал: волна не пришла */
                m->alarm = 0.0;
            } else if (!wave_wake(m, px, py)) {
                m->alarm = 0.0; /* T-0142: бюджет B(m) исчерпан — волн больше нет */
            }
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
            m->hunt_ms = 0.0;
            m->phase = (m->wave_alive == 0u) ? WAH_WAVE_CLEAR : WAH_WAVE_HUNT;
        }
        break;
    case WAH_WAVE_HUNT:
        if (m->wave_alive == 0u) {
            m->phase = WAH_WAVE_CLEAR;
            break;
        }
        /* T-0095: таймаут волны — 25 с без убийств в HUNT: мобы убраны,
         * волна считается закрытой (иначе зависшая волна вешает миссию). */
        m->hunt_ms += dt_ms;
        if (m->hunt_ms >= WAH_WAVE_HUNT_TIMEOUT_MS) {
            int i;
            for (i = 0; i < (int)m->mob_count; i++) {
                m->mobs[i].alive = 0u;
            }
            m->wave_alive = 0u;
            m->hunt_ms = 0.0;
            m->wave_timeouts++;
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
            (void)wah_mission_migrate_traps(m, px, py); /* T-0139: после зачистки */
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
    /* T-0105: цель-точка — [B] на тайле, одноразово. */
    i = wah_mission_goal_point_at(m, x, y);
    if (i >= 0) {
        if (m->goal_point_done[i]) {
            return 0;
        }
        m->goal_point_done[i] = 1u;
        m->goal_point_done_count++;
        /* T-0140: точка +10; эффект по виду точки. */
        (void)wah_mission_alarm_add(m, WAH_ALARM_POINT);
        switch ((int)m->goal_point_type[i]) {
        case WAH_GOAL_POINT_EXAMINE: {
            int k;
            int next = -1;

            (void)wah_mission_alarm_add(m, -WAH_ALARM_EXAMINE_DEC); /* −15 */
            for (k = i + 1; k < (int)m->goal_point_count; k++) {
                if (!m->goal_point_done[k]) {
                    next = k;
                    break;
                }
            }
            for (k = 0; next < 0 && k < (int)m->goal_point_count; k++) {
                if (!m->goal_point_done[k]) {
                    next = k;
                }
            }
            m->goal_mark = (next >= 0) ? (uint8_t)next : (uint8_t)WAH_GOAL_MARK_NONE;
            break;
        }
        case WAH_GOAL_POINT_SWITCH_ON:
            m->exit_forced = 1u; /* терминал включён — выход открыт */
            break;
        case WAH_GOAL_POINT_SWITCH_OFF:
            (void)wah_mission_alarm_add(m, -WAH_ALARM_SWITCH_OFF_DEC); /* −30 */
            m->alarm_skip_wave = 1u; /* следующая волна не придёт */
            break;
        default:
            break;
        }
        return 1;
    }
    if (m->goal == WAH_GOAL_SEAL_EXIT) {
        if (m->sealed) {
            return 0;
        }
        if (map_tile_at(m->def, x, y) == '!') {
            m->sealed = 1u;
            m->seal_count = m->seal_need;
            if (m->mission_no == WAH_MISSION_COUNT) {
                patriarch_spawn(m); /* T-0143: финал — улей взят, Патриарх в зале */
            }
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
                    /* T-0143: улей-комната одноразовая (маска зон), в финале
                     * их 4 — Патриарх появляется после всех. */
                    if (zi < 16) {
                        if ((m->seal_mask & (uint16_t)(1u << (unsigned)zi)) != 0u) {
                            return 0;
                        }
                        m->seal_mask |= (uint16_t)(1u << (unsigned)zi);
                    }
                    m->seal_count++;
                    if (m->seal_count >= m->seal_need) {
                        m->seal_count = m->seal_need;
                        m->sealed = 1u;
                        if (m->mission_no == WAH_MISSION_COUNT) {
                            patriarch_spawn(m);
                        }
                    }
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
    m->kills++;
    (void)wah_mission_alarm_add(m, WAH_ALARM_KILL); /* T-0140: убийство +0.5 */
    m->hunt_ms = 0.0; /* T-0095: убийство сбрасывает таймер волны */
    if (m->wave_alive > 0u) {
        m->wave_alive--;
    }
    /* T-0100: засадник убит — когда живы все, ходьба снова открыта. */
    if (m->ambush_active) {
        if (m->ambush_left > 0u) {
            m->ambush_left--;
        }
        if (m->ambush_left == 0u) {
            m->ambush_active = 0u;
            m->ambush_migrate_pending = 1u; /* T-0139: отбитая засада */
        }
    }
    if (m->wave_alive == 0u && m->wave_spawned >= m->wave_total &&
        m->phase == WAH_WAVE_HUNT) {
        m->phase = WAH_WAVE_CLEAR;
    }
    return 1;
}

/* T-0146 (TZ_V10 §1D): реликвия тира 4 по номеру миссии — миссии 11..20,
 * по одной на миссию; миссии 1..10 без реликвии (-1). */
int wah_mission_relic_index(uint8_t mission_no)
{
    switch (mission_no) {
    case 11u: return 31; /* Фрагмент доспеха Данте */
    case 12u: return 32; /* Перо из крыла Примарха */
    case 13u: return 39; /* Реликвия Первого Капитана */
    case 14u: return 37; /* Кристалл Астрономикона */
    case 15u: return 38; /* Хроника Девятого легиона */
    case 16u: return 35; /* Знамя Осады Терры */
    case 17u: return 33; /* Энкармин-осколок */
    case 18u: return 34; /* Посмертная маска Героя */
    case 19u: return 36; /* Саркофаг Фуриозо */
    case 20u: return 30; /* Слеза Сангвиния */
    default: return -1;
    }
}

/* T-0146: шанс реликвии за миссию 11..20: pity 25/50/75/100 % по числу
 * неудачных попыток (missionRelicTries[m-1]) + бонусы реликвий «шанс найти
 * реликвию в миссиях» (п.п.), итог ≤ 100. */
int wah_mission_relic_chance(const wah_progress *p, uint8_t mission_no)
{
    int tries;
    int chance;

    if (p == NULL || mission_no < 11u || mission_no > 20u) {
        return 0;
    }
    tries = (int)p->missionRelicTries[mission_no - 1u];
    if (tries > 3) {
        tries = 3;
    }
    chance = 25 * (tries + 1);
    chance += wah_relic_chance_sum(p, WCH_RP_RELIC_FIND_MISSION_PCT);
    if (chance > 100) {
        chance = 100;
    }
    return chance;
}

int wah_mission_grant_reward(wah_mission *m, struct wah_game *g,
                             wah_mission_reward *out)
{
    int no;
    int req;
    int xp;
    int relic = -1;

    if (out != NULL) {
        out->req = 0;
        out->xp = 0;
        out->relic = -1;
    }
    if (m == NULL || g == NULL || !m->mission_done || m->reward_done) {
        return 0;
    }
    m->reward_done = 1u;
    no = (int)m->mission_no;
    if (no < 1) {
        no = 1;
    }
    if (no > WAH_MISSION_COUNT) {
        no = WAH_MISSION_COUNT;
    }
    /* T-0095: реквизиция 20..80 за миссию, по номеру. */
    req = 20 + 12 * (no - 1);
    g->progress.requisitionPoints += (uint32_t)req;
    /* T-0113: XP миссий 25/50/80/120/170/250 (первая — 25, иначе гринд);
     * миссия проще вылазки. Выдача через штатное XP с множителями. */
    {
        /* T-0141: те же 25..250 за 1..6, дальше рост по таблице до 2140. */
        static const uint16_t mission_xp[WAH_MISSION_COUNT] = {
            25u, 50u, 80u, 120u, 170u, 250u,
            320u, 400u, 490u, 590u, 700u, 820u,
            950u, 1090u, 1240u, 1400u, 1570u, 1750u, 1940u, 2140u
        };
        xp = (int)wah_progression_award_xp(g, (uint32_t)mission_xp[no - 1]);
    }
    /* T-0146 (TZ_V10 §1D): реликвия тира 4 за миссии 11..20, по одной на
     * миссию; шанс 25/50/75/100 % с pity (missionRelicTries[20] в сейве);
     * уже есть — не падает и счётчик не трогаем; после выпадения — сброс. */
    m->reward_relic_guaranteed = 0u;
    m->reward_relic_roll = 0u;
    {
        int ridx = wah_mission_relic_index((uint8_t)no);

        if (ridx >= 0 && !wah_relic_has(&g->progress, (uint8_t)ridx)) {
            int chance = wah_mission_relic_chance(&g->progress, (uint8_t)no);
            uint32_t roll = ms_rand(m) % 100u + 1u;

            m->reward_relic_roll = (uint8_t)roll;
            if (chance >= 100) {
                m->reward_relic_guaranteed = 1u;
            }
            if (roll <= (uint32_t)chance) {
                wah_progression_add_relic(g, (uint8_t)ridx);
                relic = ridx;
                g->progress.missionRelicTries[no - 1] = 0u;
            } else if (g->progress.missionRelicTries[no - 1] < 3u) {
                g->progress.missionRelicTries[no - 1]++;
            }
        }
    }
    /* TH как в бою: +0.05 TH за фраг (T-0112, SRC_FRAG). T-0117: сброс RG за победу отменён. */
    if (m->kills > 0u) {
        wah_curse_add_thirst_centi_src(g, (int)m->kills * 5, WAH_CURSE_SRC_FRAG);
    }
    if (out != NULL) {
        out->req = req;
        out->xp = xp;
        out->relic = relic;
    }
    return 1;
}
