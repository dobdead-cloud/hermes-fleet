/* T-0082: тесты ходьбы по карте (правила TZ_V6 §T-0082). */
#include <stdio.h>
#include <string.h>

#include "mapwalk.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

/* Синтетическая карта 20x20: рамка стен, пол, дверь в (5,3), кнопка-цель. */
static wah_map_def make_map(void)
{
    static char rows[20 * 20 + 1];
    wah_map_def m;
    int x;
    int y;

    for (y = 0; y < 20; y++) {
        for (x = 0; x < 20; x++) {
            rows[y * 20 + x] = (x == 0 || y == 0 || x == 19 || y == 19) ? '#' : '.';
        }
    }
    rows[3 * 20 + 5] = '+'; /* дверь справа от старта (4,3) */
    rows[3 * 20 + 16] = '!';
    rows[5 * 20 + 4] = '^';
    rows[20 * 20] = '\0';
    memset(&m, 0, sizeof(m));
    m.id = "test";
    m.width = 20u;
    m.height = 20u;
    m.rows = rows;
    m.marine_count = 1u;
    m.marines[0].x = 4u;
    m.marines[0].y = 3u;
    m.marines[0].dir = WAH_MAP_DIR_E;
    m.alien_count = 1u;
    m.aliens[0].x = 15u;
    m.aliens[0].y = 12u;
    m.aliens[0].dir = WAH_MAP_DIR_W;
    return m;
}

int main(void)
{
    wah_map_def def;
    wah_walk w;

    def = make_map();
    CHECK(wah_walk_init(&w, &def) == 1);
    CHECK(w.x == 4u && w.y == 3u);
    CHECK(w.dir == WAH_MAP_DIR_E);
    CHECK(w.door_count == 1u && w.door_x[0] == 5u && w.door_y[0] == 3u);
    CHECK(wah_walk_door_closed(&w, 5, 3) == 0); /* дверь открыта по умолчанию */
    CHECK(wah_walk_tile(&w, 0, 0) == '#');
    CHECK(wah_walk_tile(&w, -1, 0) == '#');
    CHECK(wah_walk_tile(&w, 20, 3) == '#');
    CHECK(wah_walk_passable(&w, 1, 1) == 1);
    CHECK(wah_walk_passable(&w, 0, 1) == 0);
    CHECK(wah_walk_passable(&w, 5, 3) == 1); /* дверь проходима, пока открыта */

    /* Поворот на 90°: вправо E->S->W->N->E, влево N->W. */
    CHECK(wah_walk_turn(&w, 1) == 1 && w.dir == WAH_MAP_DIR_S);
    CHECK(wah_walk_turn(&w, 1) == 1 && w.dir == WAH_MAP_DIR_W);
    CHECK(wah_walk_turn(&w, 1) == 1 && w.dir == WAH_MAP_DIR_N);
    CHECK(wah_walk_turn(&w, 1) == 1 && w.dir == WAH_MAP_DIR_E);
    CHECK(wah_walk_turn(&w, -1) == 1 && w.dir == WAH_MAP_DIR_N);
    CHECK(wah_walk_turn(&w, -1) == 1 && w.dir == WAH_MAP_DIR_W);
    CHECK(wah_walk_turn(&w, -1) == 1 && w.dir == WAH_MAP_DIR_S);
    CHECK(wah_walk_turn(&w, -1) == 1 && w.dir == WAH_MAP_DIR_E);

    /* Стена не пропускает: разворачиваемся на север — там пол (4,2), на запад —
     * пол, а стены по краям. Идём к стене от (4,3): путь вверх. */
    w.x = 4u;
    w.y = 1u;
    w.from_x = 4u;
    w.from_y = 1u;
    w.to_x = 4u;
    w.to_y = 1u;
    w.dir = WAH_MAP_DIR_N;
    CHECK(wah_walk_blocked(&w) == 1); /* (4,0) — стена */
    CHECK(wah_walk_press_b(&w) == WAH_WALK_B_BLOCKED);
    CHECK(w.stepping == 0u);

    /* Шаг вперёд: 0.35 с, во время шага ввод блокирован. */
    w.dir = WAH_MAP_DIR_E; /* перед бойцом (5,1) — пол */
    CHECK(wah_walk_step(&w, 0) == 1);
    CHECK(w.stepping == 1u);
    CHECK(w.step_ms == WAH_MAP_STEP_MS);
    CHECK(wah_walk_turn(&w, 1) == 0);      /* ввод блокирован */
    CHECK(wah_walk_turn(&w, -1) == 0);
    CHECK(wah_walk_step(&w, 0) == 0);
    CHECK(wah_walk_step(&w, 1) == 0);
    CHECK(wah_walk_press_b(&w) == WAH_WALK_B_BLOCKED);
    CHECK(w.x == 4u && w.y == 1u); /* позиция сменится по завершении */
    wah_walk_update(&w, 175.0);    /* половина шага */
    CHECK(w.stepping == 1u);
    CHECK(wah_walk_px_x(&w) == (int)(4.5 * WAH_MAP_TILE + WAH_MAP_TILE / 2.0)); /* центр между тайлами */
    wah_walk_update(&w, 175.0); /* ещё 175 -> 350 мс */
    CHECK(w.stepping == 0u);
    CHECK(w.x == 5u && w.y == 1u);

    /* Шаг назад медленнее (550 мс) и возвращает на прежний тайл. */
    CHECK(wah_walk_step(&w, 1) == 1);
    CHECK(w.step_ms == WAH_MAP_STEP_BACK_MS);
    CHECK(w.step_ms > WAH_MAP_STEP_MS);
    wah_walk_update(&w, 350.0);
    CHECK(w.stepping == 1u); /* за 350 мс назад не успел */
    wah_walk_update(&w, 200.0);
    CHECK(w.stepping == 0u);
    CHECK(w.x == 4u && w.y == 1u);
    CHECK(w.dir == WAH_MAP_DIR_E); /* направление при шаге назад не меняется */

    /* Дверь: открытая — проходима; закрытая блокирует; [B] у двери — открыть/закрыть. */
    w.x = 4u;
    w.y = 3u;
    w.from_x = 4u;
    w.from_y = 3u;
    w.to_x = 4u;
    w.to_y = 3u;
    w.stepping = 0u;
    w.dir = WAH_MAP_DIR_E; /* впереди (5,3) — дверь */
    CHECK(wah_walk_passable(&w, 5, 3) == 1);
    CHECK(wah_walk_press_b(&w) == WAH_WALK_B_STEP); /* открытая дверь — шаг в неё */
    wah_walk_update(&w, 350.0);
    CHECK(w.x == 5u && w.y == 3u);
    /* T-0095: [B] на тайле двери — шаг вперёд, дверь не переключается. */
    CHECK(wah_walk_press_b(&w) == WAH_WALK_B_STEP);
    CHECK(w.stepping == 1u && wah_walk_door_closed(&w, 5, 3) == 0);
    wah_walk_update(&w, 350.0);
    CHECK(w.x == 6u && w.y == 3u);
    /* Закрыть за собой — отдельным действием (wah_walk_close_door). */
    CHECK(wah_walk_step(&w, 1) == 1);
    wah_walk_update(&w, 550.0);
    CHECK(w.x == 5u && w.y == 3u);
    CHECK(wah_walk_close_door(&w) == 1);
    CHECK(wah_walk_door_closed(&w, 5, 3) == 1);
    CHECK(wah_walk_close_door(&w) == 0); /* уже закрыта */
    /* T-0095: закрытая дверь впереди — [B] открывает и шагает одним нажатием. */
    w.x = 4u;
    w.y = 3u;
    w.from_x = 4u;
    w.from_y = 3u;
    w.to_x = 4u;
    w.to_y = 3u;
    w.stepping = 0u;
    w.dir = WAH_MAP_DIR_E;
    w.door_closed[0] = 1u;
    CHECK(wah_walk_passable(&w, 5, 3) == 0);
    CHECK(wah_walk_blocked(&w) == 1);
    CHECK(wah_walk_press_b(&w) == WAH_WALK_B_DOOR_STEP);
    CHECK(wah_walk_door_closed(&w, 5, 3) == 0);
    CHECK(w.stepping == 1u);
    wah_walk_update(&w, 350.0);
    CHECK(w.x == 5u && w.y == 3u);

    /* Камера: центр на бойце и прижимается к краям (20 тайлов = 320 px). */
    w.x = 4u;
    w.y = 3u;
    w.from_x = 4u;
    w.from_y = 3u;
    w.to_x = 4u;
    w.to_y = 3u;
    w.stepping = 0u;
    wah_walk_camera(&w);
    CHECK(w.cam_x == 0); /* 4*T + T/2 - VIEW_PX/2 < 0 -> прижата к левому краю */
    CHECK(w.cam_y == 0);
    w.x = 12u;
    w.y = 10u;
    w.from_x = 12u;
    w.from_y = 10u;
    w.to_x = 12u;
    w.to_y = 10u;
    wah_walk_camera(&w);
    CHECK(w.cam_x == 12 * WAH_MAP_TILE + WAH_MAP_TILE / 2 - WAH_MAP_VIEW_PX / 2); /* центр */
    CHECK(w.cam_y == 10 * WAH_MAP_TILE + WAH_MAP_TILE / 2 - WAH_MAP_VIEW_PX / 2);
    w.x = 18u;
    w.y = 18u;
    w.from_x = 18u;
    w.from_y = 18u;
    w.to_x = 18u;
    w.to_y = 18u;
    wah_walk_camera(&w);
    CHECK(w.cam_x == 20 * WAH_MAP_TILE - WAH_MAP_VIEW_PX); /* прижата к правому краю */
    CHECK(w.cam_y == 20 * WAH_MAP_TILE - WAH_MAP_VIEW_PX);

    printf("test_mapwalk OK\n");
    return 0;
}
