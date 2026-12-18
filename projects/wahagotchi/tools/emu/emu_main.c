#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "emu.h"
#include "assets_v3_data.h"
#include "assets_v3_drop_pod_data.h"
#include "assets_v3_extra_data.h"
#include "combat.h"
#include "content.h"
#include "curse.h"
#include "font6x8.h"
#include "patrol.h"
#include "save.h"
#include "tick.h"

#define WAH_PRINTF(...) printf(__VA_ARGS__)

static double wall_ms(void)
{
    static Uint64 freq = 0;
    if (freq == 0) {
        freq = SDL_GetPerformanceFrequency();
        if (freq == 0) {
            freq = 1000;
        }
    }
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)freq;
}

static int key_to_button(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP:
    case SDLK_LEFT:
        return EMU_BTN_A;
    case SDLK_DOWN:
    case SDLK_RIGHT:
        return EMU_BTN_C;
    case SDLK_SPACE:
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return EMU_BTN_B;
    default:
        return -1;
    }
}

static void pump_events(Emu *e, int *quit)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            if (quit != NULL) {
                *quit = 1;
            }
        } else if (ev.type == SDL_KEYDOWN) {
            int b;
            if (ev.key.repeat) {
                continue;
            }
            if (ev.key.keysym.sym == SDLK_ESCAPE) {
                if (quit != NULL) {
                    *quit = 1;
                }
                continue;
            }
            b = key_to_button(ev.key.keysym.sym);
            if (b >= 0 && e != NULL) {
                emu_button_down(e, b);
            }
        } else if (ev.type == SDL_KEYUP) {
            int b = key_to_button(ev.key.keysym.sym);
            if (b >= 0 && e != NULL) {
                emu_button_up(e, b);
            }
        }
    }
}

static void present(Emu *e, SDL_Renderer *ren, SDL_Texture *tex)
{
    SDL_UpdateTexture(tex, NULL, e->fb, EMU_W * (int)sizeof(uint16_t));
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

static void pace_frame(double *next_due, double target_ms)
{
    double now = wall_ms();
    if (*next_due > now) {
        double remain = *next_due - now;
        if (remain > 12.0) {
            SDL_Delay((Uint32)(remain - 10.0));
        }
        while (wall_ms() < *next_due) {
            /* короткое ожидание до дедлайна */
        }
    }
    *next_due += target_ms;
    now = wall_ms();
    if (*next_due < now - target_ms) {
        *next_due = now + target_ms;
    }
}

/* ==== Самотест v3 (через те же SDL-события клавиатуры) ==== */

typedef struct {
    Emu *e;
    double dt;
    int fails;
    int checks;
    unsigned long frames;
    const char *shots;
    int shot_no;
} TestCtx;

static void t_check(TestCtx *t, int cond, const char *msg)
{
    t->checks++;
    if (!cond) {
        fprintf(stderr, "SELFTEST FAIL: %s (state=%s page=%d)\n", msg,
                fsm_state_name(t->e->g.state), t->e->page);
        t->fails++;
    }
}

static void shot_emu(TestCtx *t, Emu *e, const char *name)
{
    char path[700];
    if (t->shots == NULL || t->shots[0] == '\0') {
        return;
    }
    e->toast_until_ms = 0.0; /* чистый кадр для отчёта/приёмки */
    emu_render(e);
    snprintf(path, sizeof(path), "%s/%02d_%s.bmp", t->shots, t->shot_no++, name);
    emu_save_bmp(e, path);
}

static void t_shot(TestCtx *t, const char *name)
{
    shot_emu(t, t->e, name);
}

static void t_push_key(SDL_Keycode key, int down)
{
    SDL_Event ev;
    SDL_zero(ev);
    ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.keysym.sym = key;
    ev.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    ev.key.repeat = 0;
    (void)SDL_PushEvent(&ev);
}

static void t_pump(TestCtx *t)
{
    int q = 0;
    pump_events(t->e, &q);
}

static void t_tap(TestCtx *t, SDL_Keycode key)
{
    t_push_key(key, 1);
    t_push_key(key, 0);
    t_pump(t);
}

static void t_frames(TestCtx *t, int n, int do_render)
{
    int i;
    for (i = 0; i < n; i++) {
        t_pump(t);
        emu_update(t->e, t->dt);
        t->frames++;
        if (do_render) {
            emu_render(t->e);
        }
    }
}

static void t_hold(TestCtx *t, SDL_Keycode key, double ms)
{
    int frames = (int)(ms / t->dt) + 2;
    int i;
    t_push_key(key, 1);
    t_pump(t);
    for (i = 0; i < frames; i++) {
        t_pump(t);
        emu_update(t->e, t->dt);
        t->frames++;
    }
    t_push_key(key, 0);
    t_pump(t);
}

static void clear_radar_blips(wah_game *g)
{
    int i;
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        memset(&g->radar.blips[i], 0, sizeof(g->radar.blips[i]));
    }
    g->radar.blip_count = 0u;
    g->radar.next_spawn_ms = 100000000u;
    g->radar.boss_at_ms = 0u;
    g->radar.boss_spawned = 1u;
}

static void set_blip(wah_game *g, int idx, uint8_t kind, uint8_t ring, uint16_t hp,
                     uint16_t angle, uint8_t lit, uint32_t lit_age)
{
    wah_blip *b = &g->radar.blips[idx];
    memset(b, 0, sizeof(*b));
    b->active = 1u;
    b->kind = kind;
    b->ring = ring;
    b->phase = (kind == WAH_BLIP_PATRIARCH) ? 1u : 0u;
    b->hp = hp;
    b->max_hp = hp;
    b->angle = angle;
    b->lit = lit;
    b->lit_age_ms = lit_age;
    b->next_move_ms = g->radar.elapsed_ms + 100000000u;
}

static int radar_has_purple(const Emu *e)
{
    int n = 0;
    int i;
    for (i = 0; i < EMU_W * EMU_H; i++) {
        uint16_t p = e->fb[i];
        int r = (int)((p >> 11) & 31u);
        int g = (int)((p >> 5) & 63u);
        int b = (int)(p & 31u);
        if (b >= 20 && r >= 8 && r <= 24 && g <= 24 && b > g + 10) {
            n++;
        }
    }
    return n;
}

/* T-0058: пиксели дроп-пода (красно-оранжевые) в центре кадра заставки. */
static int splash_pod_pixels(const Emu *e)
{
    int n = 0;
    int x;
    int y;
    for (y = EMU_SPLASH_POD_Y + 20; y < EMU_SPLASH_POD_Y + EMU_SPLASH_POD_H - 20; y += 2) {
        for (x = EMU_SPLASH_POD_X + 20; x < EMU_SPLASH_POD_X + EMU_SPLASH_POD_W - 20; x += 2) {
            uint16_t p = e->fb[y * EMU_W + x];
            int r = (int)((p >> 11) & 31u);
            int g = (int)((p >> 5) & 63u);
            if (r >= 10 && r > g + 4) {
                n++;
            }
        }
    }
    return n;
}

/* T-0058: зелёный заголовок «ВЫСАДКА» в верхней полосе (0..20). */
static int splash_title_pixels(const Emu *e)
{
    int n = 0;
    int x;
    int y;
    for (y = 0; y < 21; y++) {
        for (x = 0; x < EMU_W; x++) {
            uint16_t p = e->fb[y * EMU_W + x];
            int r = (int)((p >> 11) & 31u);
            int g = (int)((p >> 5) & 63u);
            int b = (int)(p & 31u);
            if (g >= 45 && r <= 12 && b <= 14) {
                n++;
            }
        }
    }
    return n;
}

/* T-0058: текст подсказки/строки легиона в нижней полосе (216..239). */
static int splash_bottom_pixels(const Emu *e)
{
    int n = 0;
    int x;
    int y;
    for (y = 216; y < EMU_H; y++) {
        for (x = 0; x < EMU_W; x++) {
            if (e->fb[y * EMU_W + x] != 0u) {
                n++;
            }
        }
    }
    return n;
}

/* T-0058: светлые пиксели вспышки фазы 3 (> ~50 % белого). */
static int splash_bright_pixels(const Emu *e)
{
    int n = 0;
    int i;
    for (i = 0; i < EMU_W * EMU_H; i++) {
        uint16_t p = e->fb[i];
        int r = (int)((p >> 11) & 31u);
        int g = (int)((p >> 5) & 63u);
        int b = (int)(p & 31u);
        if (r >= 12 && g >= 24 && b >= 12) {
            n++;
        }
    }
    return n;
}

/* T-0059: не-фоновые пиксели в прямоугольнике (свечи-алтарь 3/7 РИТУАЛ). */
static int candles_zone_pixels(const Emu *e, int x0, int y0, int x1, int y1)
{
    int n = 0;
    int x;
    int y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x < 0 || x >= EMU_W || y < 0 || y >= EMU_H) {
                continue;
            }
            if (e->fb[y * EMU_W + x] != EMU_COL_BG) {
                n++;
            }
        }
    }
    return n;
}

/* Группа свечей справа внизу рамки 3/7 (x=178..215, y=100..147). */
static int candles_cluster_pixels(const Emu *e)
{
    return candles_zone_pixels(e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                               EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                               EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1);
}

/* Одиночная свеча слева внизу: верх пламени (y=93..100 — строки, свободные
 * и от текста карточки-подменю, и от заголовка/таймера). */
static int candle_single_pixels(const Emu *e)
{
    return candles_zone_pixels(e, EMU_CANDLE_SINGLE_X - 3, 93,
                               EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3, 100);
}

/* T-0064: пиксели цвета в прямоугольнике фреймбуфера. */
static int fb_count_col(const Emu *e, int x0, int y0, int x1, int y1, uint16_t c)
{
    int n = 0;
    int x;
    int y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x < 0 || x >= EMU_W || y < 0 || y >= EMU_H) {
                continue;
            }
            if (e->fb[y * EMU_W + x] == c) {
                n++;
            }
        }
    }
    return n;
}

/* T-0064: сумма Y-координат пикселей цвета (-1, если пикселей нет). */
static int fb_sum_y_col(const Emu *e, int x0, int y0, int x1, int y1, uint16_t c)
{
    int n = 0;
    int sum = 0;
    int x;
    int y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x < 0 || x >= EMU_W || y < 0 || y >= EMU_H) {
                continue;
            }
            if (e->fb[y * EMU_W + x] == c) {
                n++;
                sum += y;
            }
        }
    }
    return n > 0 ? sum : -1;
}

/* T-0064: число различающихся пикселей прямоугольника между текущим кадром
 * и снимком snap (снимок — 96x112 окно персонажа). */
static int fb_diff_snap(const Emu *e, int x0, int y0, const uint16_t *snap, int sy0, int sy1)
{
    int n = 0;
    int x;
    int y;
    for (y = sy0; y < sy1; y++) {
        for (x = 0; x < 96; x++) {
            if (e->fb[(y0 + y) * EMU_W + x0 + x] != snap[y * 96 + x]) {
                n++;
            }
        }
    }
    return n;
}

static void fb_take_snap(const Emu *e, int x0, int y0, uint16_t *snap)
{
    int x;
    int y;
    for (y = 0; y < 112; y++) {
        for (x = 0; x < 96; x++) {
            snap[y * 96 + x] = e->fb[(y0 + y) * EMU_W + x0 + x];
        }
    }
}

static void save_and_reload_check(TestCtx *t, const char *save_path)
{
    Emu e;
    Emu e2;
    char status[64];
    char path[700];
    TestCtx tt;

    memset(&tt, 0, sizeof(tt));
    tt.e = &e;
    tt.dt = t->dt;
    tt.shots = t->shots;
    tt.shot_no = t->shot_no;

    emu_init(&e, 4242u, save_path, 1);
    t_frames(&tt, 20, 0);
    t_check(t, e.g.state == ST_TITLE, "save/load: после загрузки ST_TITLE");
    t_tap(&tt, SDLK_SPACE);
    t_check(t, e.g.state == ST_MAIN, "save/load: заголовок -> MAIN");
    e.page = EMU_PAGE_SORTIE;
    game_set_time_scale(&e.g, 60u, e.epoch);
    t_tap(&tt, SDLK_SPACE);
    t_tap(&tt, SDLK_SPACE);
    t_tap(&tt, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(t, e.g.state == ST_SORTIE, "save/load: вылазка запущена");
    {
        int guard = 0;
        while (e.g.state == ST_SORTIE && guard++ < 400) {
            t_frames(&tt, 1, 0);
        }
    }
    t_check(t, e.g.state == ST_RESULT, "save/load: вылазка завершена");
    t_tap(&tt, SDLK_SPACE);
    t_check(t, e.g.state == ST_MAIN, "save/load: итоги закрыты");
    (void)emu_save(&e);
    t_check(t, e.had_save != 0, "save/load: сейв записан");
    emu_init(&e2, 1u, save_path, 0);
    t_check(t, e2.had_save != 0, "save/load: сейв прочитан");
    fsm_title_status(&e2.g, status, sizeof(status));
    t_check(t, strstr(status, "Ур.") != NULL, "save/load: статус заголовка с уровнем");
    emu_finish_boot(&e2);
    t_check(t, e2.g.state == ST_TITLE, "save/load: TITLE после чтения сейва");
    t_push_key(SDLK_LEFT, 1);
    t_push_key(SDLK_LEFT, 0);
    t_push_key(SDLK_RIGHT, 1);
    t_push_key(SDLK_RIGHT, 0);
    t_pump(&tt);
    t_check(t, e2.g.state == ST_TITLE, "save/load: A/C на заголовке заблокированы");
    e2.now_ms = 100.0;
    emu_render(&e2);
    if (t->shots != NULL && t->shots[0] != '\0') {
        snprintf(path, sizeof(path), "%s/%02d_title_saved.bmp", t->shots, tt.shot_no++);
        emu_save_bmp(&e2, path);
    }
    t->shot_no = tt.shot_no;
    t->frames += tt.frames;
}

static int run_selftest(const char *shots_dir, uint64_t seed)
{
    TestCtx t;
    Emu e;
    char save_path[700];
    char buf[256];

    memset(&t, 0, sizeof(t));
    t.e = &e;
    t.dt = 1000.0 / 30.0;
    t.shots = shots_dir;
    t.shot_no = 0;
    t.fails = 0;
    t.checks = 0;

    if (shots_dir != NULL && shots_dir[0] != '\0') {
#if defined(_WIN32)
        (void)_mkdir(shots_dir);
#else
        (void)mkdir(shots_dir, 0755);
#endif
        snprintf(save_path, sizeof(save_path), "%s/selftest_save.sav", shots_dir);
        (void)remove(save_path);
    } else {
        save_path[0] = '\0';
    }

    if (SDL_Init(SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SELFTEST FAIL: SDL_Init(EVENTS): %s\n", SDL_GetError());
        return 1;
    }

    /* ==== A. STATE_TITLE, карусель, 7 страниц, подэкраны, timeScale 60x ==== */
    emu_init(&e, seed, save_path[0] != '\0' ? save_path : NULL, 1);
    t_check(&t, e.g.state == ST_BOOT, "A: старт в ST_BOOT");
    t_frames(&t, 22, 1);
    t_check(&t, e.g.state == ST_TITLE, "A: ST_BOOT -> STATE_TITLE");
    t_shot(&t, "title");
    t_tap(&t, SDLK_LEFT);
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.g.state == ST_TITLE, "A: [A]/[C] на заголовке заблокированы");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "A: [B] на заголовке -> ST_MAIN");
    t_check(&t, e.page == 0, "A: старт карусели на 1/7");
    t_shot(&t, "bridge");

    /* v3.3: шкалы ЗДОР/БРОНЯ/ЖАЖДА/ЯРОСТЬ без % и без тумблера; подсказка не обрезана */
    t_check(&t, strcmp(EMU_SCALE_HP, "ЗДОР") == 0 && strcmp(EMU_SCALE_AR, "БРОНЯ") == 0 &&
                  strcmp(EMU_SCALE_TH, "ЖАЖДА") == 0 && strcmp(EMU_SCALE_RG, "ЯРОСТЬ") == 0,
            "A: локализация 4 шкал");
    t_check(&t, strchr(EMU_SCALE_HP, '%') == NULL && strchr(EMU_SCALE_RG, '%') == NULL,
            "A: шкалы без %");
    t_check(&t, emu_utf8_chars(EMU_HINT_BRIDGE) * 6 <= EMU_W,
            "A: подсказка Мостика не обрезана");
    t_check(&t, strstr(EMU_HINT_BRIDGE, "[A/C] МЕНЮ") != NULL &&
                  strstr(EMU_HINT_BRIDGE, "[B] ПРИКАЗ") != NULL,
            "A: подсказка [A/C] МЕНЮ  [B] ПРИКАЗ");
    t_check(&t, strcmp(EMU_SORTIE_TITLE_SHORT, "ВЫСАДКА") == 0 &&
                  strcmp(EMU_SORTIE_TITLE_FULL, "ВЫСАДКА НА СКИТАЛЬЦА") == 0,
            "A: название 2/7 ВЫСАДКА НА СКИТАЛЬЦА / ВЫСАДКА");
    t_check(&t, EMU_RADAR_TOP_H <= EMU_RADAR_CY - EMU_RADAR_R &&
                  EMU_RADAR_BOTTOM_Y > EMU_RADAR_CY + EMU_RADAR_R,
            "A: HUD радара строго вне круга 176x176");
    /* v3.3: анимации — только на новых спрайтах T-0053 (42 = 7 рангов × 6 состояний) */
    t_check(&t, WAH_V3_SPRITES_COUNT == 42 && WAH_V3_SPRITE_RANKS == 7 &&
                  WAH_V3_SPRITE_STATES == 6,
            "A: спрайты T-0053: 42 = 7 рангов × 6 состояний");
    t_check(&t, WAH_V3_EXTRA_COUNT == 9 &&
                  wah_v3_extra[WAH_V3_EXTRA_EMBLEM_BA].w == 72 &&
                  wah_v3_extra[WAH_V3_EXTRA_EMBLEM_BA].h == 72 &&
                  wah_v3_extra[WAH_V3_EXTRA_BANNER_LEFT].w == 32 &&
                  wah_v3_extra[WAH_V3_EXTRA_SERVO_ARM].w == 68 &&
                  wah_v3_extra[WAH_V3_EXTRA_SERVO_ARM_MIRROR].w == 68 &&
                  wah_v3_extra[WAH_V3_EXTRA_SERVITOR_HUMAN].w == 40,
            "A: T-0057 декор — 9 доп-ассетов (эмблема 72x72, знамёна 32x55, руки 68x128)");
    t_check(&t, emu_bridge_sprite_state(&e) == 0 && emu_bridge_sprite_index(&e) == 0 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_SPRITES_COUNT,
            "A: Мостик — покой на новом спрайте calm (rank 0, state 0)");
    {
        uint16_t hp0 = e.g.marine.hp;
        uint8_t th0 = e.g.marine.thirst;
        uint8_t rg0 = e.g.marine.rage;
        e.g.marine.thirst = 66u;
        t_check(&t, emu_bridge_sprite_state(&e) == 3,
                "A: ЖАЖДА > 65% -> новый спрайт thirst");
        e.g.marine.thirst = th0;
        e.g.marine.rage = 100u;
        t_check(&t, emu_bridge_sprite_state(&e) == 4,
                "A: ЯРОСТЬ == 100% -> новый спрайт rage");
        e.g.marine.rage = rg0;
        e.g.marine.hp = 1u;
        t_check(&t, emu_bridge_sprite_state(&e) == 5,
                "A: ЗДОР < 25% макс. -> новый спрайт wounded");
        e.g.marine.hp = hp0;
    }
    t_check(&t, emu_bridge_sprite_state(&e) == 0, "A: крит. состояния сняты -> снова calm");

    /* Короткое [B] на Мостике: Приказ дня (активен) -> назад; долгое [B] — сон */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_ORDER, "A: короткое [B] на Мостике -> карточка Приказ дня");
    e.g.progress.dailyQuestProgress = 40u;
    t_frames(&t, 2, 0);
    t_shot(&t, "order");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] из приказа -> ST_MAIN");
    e.g.progress.dailyQuestClaimed = 1u;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "A: приказ сдан — карточка не открывается");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_SLEEP, "A: долгое [B] на Мостике -> сон");
    t_shot(&t, "sleep");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.g.state == ST_TITLE, "A: любое нажатие в сне -> STATE_TITLE");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "A: заголовок снова -> ST_MAIN");

    /* 7 страниц по кругу */
    {
        int p;
        static const char *const PAGE_SHOTS[EMU_PAGE_COUNT] = {
            "bridge_page", "sortie", "ritual", "dossier",
            "reliquary", "chronicle", "cogitator"
        };
        t_check(&t, e.page == 0, "A: снова 1/7");
        for (p = 1; p < EMU_PAGE_COUNT; p++) {
            t_tap(&t, SDLK_RIGHT);
            t_check(&t, e.page == p, "A: [C] листает карусель вперёд");
            t_shot(&t, PAGE_SHOTS[p]);
        }
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == 0, "A: 7/7 -> 1/7 по кругу");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 1, "A: 1/7 -> 7/7 по кругу");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 2, "A: [A] листает назад");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 1, "A: 6/7 -> 7/7");
    }

    /* Когитатор: timeScale 1x -> 60x, индикатор [60x] на Мостике */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_COGITATOR,
            "A: 7/7 Когитатор -> список");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.cog_cursor == 2, "A: курсор на ВРЕМЯ");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, game_time_scale(&e.g) == 60u, "A: ВРЕМЯ переключено на 60x");
    t_check(&t, fsm_indicator_60x(&e.g) == 1, "A: fsm_indicator_60x == 1");
    t_shot(&t, "cogitator_60x");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_COGITATOR,
            "A: долгое [B] из списка -> карусель");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.page == 0, "A: 7/7 -> 1/7");
    t_frames(&t, 2, 0);
    t_shot(&t, "bridge_60x");
    /* обратно 1x */
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.page == EMU_PAGE_COGITATOR, "A: 1/7 -> 7/7 (A)");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, game_time_scale(&e.g) == 1u, "A: ВРЕМЯ переключено на 1x");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: назад в карусель");

    /* T-0057: 2/7 в 5 фазах серво-рук (цикл 90° -> прямая -> 90°, касание на кадре 2) */
    {
        double keep_now = e.now_ms;
        int keep_page = e.page;
        int k;
        e.page = EMU_PAGE_SORTIE;
        for (k = 0; k < 5; k++) {
            char nm[32];
            e.now_ms = 20.0 + (double)k * 167.0;
            snprintf(nm, sizeof(nm), "assembly_%d", k);
            t_shot(&t, nm);
        }
        e.now_ms = keep_now;
        e.page = keep_page;
    }

    /* Подэкраны: Вылазка, Ритуал, Реликварий, Хроника, сброс */
    t_tap(&t, SDLK_LEFT); /* на 1/7 через 7/7? page=6 -> left = 5? проверим ниже */
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE,
            "A: ВЫСАДКА -> модальное окно РАДАР/ПАТРУЛЬ");
    t_check(&t, emu_sortie_choice_count() == 6, "A: в модалисте 6 пунктов (3+3)");
    {
        EmuSortieOpt o0;
        EmuSortieOpt o2;
        t_check(&t, emu_sortie_choice_get(&e, 0, &o0) && o0.available && o0.val == 2 &&
                      !o0.is_patrol, "A: Скауту доступно 2 МИН");
        t_check(&t, emu_sortie_choice_get(&e, 2, &o2) && !o2.available && o2.val == 5,
                "A: 5 МИН серое/недоступно Скауту");
    }
    t_check(&t, e.sortie_cursor == 0, "A: курсор модалиста на 2 МИН");
    /* T-0058: в модалке 2/7 без подтверждения [B] заставка «ВЫСАДКА» не стартует */
    t_check(&t, emu_splash_phase(&e) == 0 && !emu_splash_active(&e),
            "S: в модалке 2/7 без подтверждения заставки нет");
    t_frames(&t, 45, 0); /* 1.5 с в модалке */
    t_check(&t, e.g.state == ST_LIST && emu_splash_phase(&e) == 0 &&
                  e.g.marine.activeActionType == WAH_ACTION_NONE,
            "S: 1.5 с в модалке без [B] — ни заставки, ни миссии");
    t_shot(&t, "sortie_modal");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_cursor == 3, "A: [C] перескочил серые 3/5 МИН на ПАТРУЛЬ 1 Ч");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.sortie_cursor == 0, "A: [A] вернул курсор на 2 МИН");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] назад из ВЫСАДКИ");
    t_check(&t, emu_splash_phase(&e) == 0 && !emu_splash_active(&e) &&
                  e.g.marine.activeActionType == WAH_ACTION_NONE,
            "S: отмена в модалке — заставки нет");

    e.page = EMU_PAGE_RITUAL;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_RITUAL,
            "A: Ритуал -> крупный селектор");
    t_check(&t, e.ritual_card == 0 && emu_ritual_active_kind(&e) == 0,
            "A: Ритуал старт — селектор, карточка закрыта");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.ritual_cursor == 1, "A: [A/C] переключает 4 подраздела");
    t_shot(&t, "ritual_selector");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.ritual_cursor == 0, "A: [A] назад по подразделам");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_card == 1, "A: [B] -> карточка-подменю ритуала");
    t_shot(&t, "ritual_card");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_LIST && e.ritual_card == 0,
            "A: долгое [B] из карточки -> к селектору");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] назад из Ритуала");

    e.page = EMU_PAGE_RELIQUARY;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_RELIQUARY,
            "A: Реликварий -> список");
    t_check(&t, e.relic_cursor == 0 && e.relic_tab == 0, "A: Реликварий старт курсора");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.relic_cursor == 1, "A: Реликварий [C] курсор");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.relic_tab == 1 && e.relic_cursor == 0, "A: Реликварий [B] вкладка II");
    t_shot(&t, "reliquary_list");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] выход из Реликвария");

    e.page = EMU_PAGE_CHRONICLE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_CHRONICLE,
            "A: Хроника -> список");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.chron_tab == 1, "A: Хроника -> Мемориал");
    t_shot(&t, "chronicle_memorial");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.chron_tab == 2, "A: Хроника -> Достижения");
    t_shot(&t, "chronicle_achievements");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.chron_tab == 0, "A: Хроника -> Лог (цикл)");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] выход из Хроники");

    /* Когитатор: сброс (два B) */
    {
        Emu r;
        TestCtx rt;
        memset(&rt, 0, sizeof(rt));
        rt.e = &r;
        rt.dt = t.dt;
        rt.shots = NULL;
        emu_init(&r, seed + 9u, NULL, 1);
        t_frames(&rt, 22, 0);
        t_check(&t, r.g.state == ST_TITLE, "A: сброс-сцена TITLE");
        t_tap(&rt, SDLK_SPACE);
        t_check(&t, r.g.state == ST_MAIN, "A: сброс-сцена MAIN");
        r.g.progress.requisitionPoints = 123u;
        r.page = EMU_PAGE_COGITATOR;
        t_tap(&rt, SDLK_SPACE);
        t_check(&t, r.g.state == ST_LIST, "A: сброс: Когитатор список");
        t_tap(&rt, SDLK_LEFT); /* 0 -> 3 (СБРОС) */
        t_check(&t, r.cog_cursor == 3, "A: сброс: курсор на СБРОС");
        t_tap(&rt, SDLK_SPACE);
        t_check(&t, r.g.progress.requisitionPoints == 123u, "A: сброс: первое B - подтверждение");
        t_tap(&rt, SDLK_SPACE);
        t_check(&t, r.g.progress.requisitionPoints == 0u, "A: сброс: прогресс обнулён");
        t_check(&t, r.g.state == ST_TITLE && r.had_save == 0, "A: сброс -> TITLE");
    }

    WAH_PRINTF("selftest: A pages=7 title=ok timescale=ok reset=ok shots=%d\n", t.shot_no);

    /* ==== B. Активная вылазка: крит, попадание, промах, клин, прочистка, эвакуация, итоги ==== */
    emu_init(&e, seed + 1u, NULL, 1);
    emu_finish_boot(&e);
    t_check(&t, e.g.state == ST_TITLE, "B: TITLE");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "B: MAIN");
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST, "B: список Вылазки");
    t_check(&t, emu_sortie_option_count(&e) == 2, "B: Скауту доступны актив 2 мин и патруль 1 ч");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
            "B: вылазка стартовала");
    t_check(&t, e.g.radar.duration_ms == 120000u, "B: длительность 2 мин = 120000 мс");
    t_check(&t, e.g.radar.beam_period_ms == 5000u && WAH_RADAR_BEAM_MS == 5000u,
            "B: луч x2 — период 5.0 с");
    t_check(&t, e.g.radar.fade_ms == WAH_RADAR_FADE_MS && WAH_RADAR_FADE_MS == 1800u,
            "B: затухание блипов 1.8 с");
    /* v3.3: фиолетовые круги, 4 микро-шага на кольцо, инвиз при движении */
    clear_radar_blips(&e.g);
    set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 45u, 1u, 0u);
    e.g.radar.blip_count = 1u;
    e.g.radar.blips[0].micro = 0u;
    e.g.radar.blips[0].lit_age_ms = 0u;
    e.g.radar.blips[0].next_move_ms = e.g.radar.elapsed_ms + e.g.radar.beam_period_ms / 4u;
    emu_render(&e);
    t_check(&t, radar_has_purple(&e) > 0, "B: метки целей — фиолетовые круги #9B30FF");
    t_shot(&t, "radar_purple");
    t_frames(&t, 38, 0);
    t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].ring == 0u &&
                  e.g.radar.blips[0].micro == 1u,
            "B: микро-шаг 1/4 кольца (1)");
    t_frames(&t, 38, 0);
    t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].ring == 0u &&
                  e.g.radar.blips[0].micro == 2u,
            "B: микро-шаг 1/4 кольца (2)");
    t_check(&t, e.g.radar.blips[0].lit_age_ms >= e.g.radar.fade_ms &&
                  wah_radar_visible_count(&e.g) == 0u,
            "B: блип невидим после 1.8 с, но жив и движется");
    t_frames(&t, 76, 0);
    t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].ring == 1u &&
                  e.g.radar.blips[0].micro == 0u,
            "B: 4 микро-шага = следующее кольцо (16/12)");
    t_check(&t, wah_radar_visible_count(&e.g) >= 1u, "B: пересвет на новом кольце");
    clear_radar_blips(&e.g);
    e.g.radar.elapsed_ms = 400u;
    e.g.radar.heat = 25u;
    e.g.radar.beam_angle = 65u;
    set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 25u, 1u, 0u);
    set_blip(&e.g, 1, WAH_BLIP_SWARM, 1u, 50u, 120u, 1u, 300u);
    set_blip(&e.g, 2, WAH_BLIP_JUMPER, 1u, 25u, 200u, 1u, 500u);
    set_blip(&e.g, 3, WAH_BLIP_SHOOTER, 1u, 25u, 300u, 1u, 700u);
    e.g.radar.blip_count = 4u;
    t_frames(&t, 1, 0);
    t_shot(&t, "radar");

    /* Патриарх: крупный красный блип, фаза 2, полоса HP босса */
    clear_radar_blips(&e.g);
    set_blip(&e.g, 0, WAH_BLIP_PATRIARCH, 0u, 100u, 150u, 1u, 0u);
    e.g.radar.blips[0].phase = 2u;
    e.g.radar.blips[0].hp = 70u;
    e.g.radar.blip_count = 1u;
    e.g.radar.heat = 55u;
    t_frames(&t, 1, 0);
    t_check(&t, e.g.radar.blips[0].kind == WAH_BLIP_PATRIARCH &&
                  e.g.radar.blips[0].phase == 2u &&
                  wah_radar_visible_count(&e.g) >= 1u,
            "B: Патриарх (фаза 2) видим на радаре");
    t_shot(&t, "radar_patriarch");

    /* Крит: свежий блип в окне крита */
    clear_radar_blips(&e.g);
    set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 25u, 1u, 0u);
    e.g.radar.blip_count = 1u;
    e.g.radar.heat = 0u;
    {
        uint16_t kills_before = e.g.radar.kills;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.kills == (uint16_t)(kills_before + 1u), "B: крит убил одиночку");
        t_check(&t, strstr(e.flash_text, "КРИТ") != NULL, "B: вспышка КРИТ");
    }
    t_shot(&t, "radar_crit");

    /* Обычное попадание (вне окна крита, но видим) */
    clear_radar_blips(&e.g);
    set_blip(&e.g, 0, WAH_BLIP_SWARM, 0u, 50u, 25u, 1u, 500u);
    e.g.radar.blip_count = 1u;
    e.g.radar.heat = 0u;
    {
        uint16_t kills_before = e.g.radar.kills;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].hp < 50u,
                "B: обычное попадание ранило стаю");
        t_check(&t, e.g.radar.kills == kills_before, "B: стая ещё жива");
        t_check(&t, strstr(e.flash_text, "ПОПАДАНИЕ") != NULL, "B: вспышка ПОПАДАНИЕ");
    }

    /* Промах: нет видимых блипов -> нагрев +10, RG +3 */
    clear_radar_blips(&e.g);
    e.g.radar.auspex_ms = 0u;
    {
        uint16_t heat_before = e.g.radar.heat;
        uint8_t rage_before = e.g.marine.rage;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.heat == (uint16_t)(heat_before + 10u), "B: промах: нагрев +10");
        t_check(&t, e.g.marine.rage >= (uint8_t)(rage_before + 3u), "B: промах: RG +3");
        t_check(&t, strstr(e.flash_text, "ПРОМАХ") != NULL, "B: вспышка ПРОМАХ");
    }

    /* Клин: доводим нагрев до 100 промахами */
    {
        int guard = 0;
        while (!e.g.radar.jammed && guard++ < 20) {
            t_tap(&t, SDLK_SPACE);
        }
        t_check(&t, e.g.radar.jammed == 1u && e.g.radar.heat == 100u,
                "B: нагрев 100 -> клин JAM");
        t_frames(&t, 15, 0);
        t_shot(&t, "radar_jam");
        /* 3x [A] — прочистка клина у Скаута */
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.g.radar.jammed == 1u && e.g.radar.jam_clicks == 1u,
                "B: [A] 1/3 клина");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.g.radar.jammed == 1u && e.g.radar.jam_clicks == 2u,
                "B: [A] 2/3 клина");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.g.radar.jammed == 0u && e.g.radar.heat == 0u,
                "B: 3x[A] прочистили клин");
        t_check(&t, strstr(e.flash_text, "КЛИН") != NULL, "B: вспышка КЛИН ПРОЧИЩЕН");
    }

    /* [A] при перегреве: -50% тепла, блок 1 с */
    e.g.radar.heat = 60u;
    e.g.radar.shoot_block_until_ms = 0u;
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.g.radar.heat == 30u, "B: [A] сброс тепла -50%");
    t_check(&t, e.g.radar.shoot_block_until_ms > e.g.radar.elapsed_ms, "B: [A] блок стрельбы");
    e.g.radar.heat = 0u;

    /* Эвакуация: удержание [C] 3 с */
    {
        double t0 = e.now_ms;
        t_hold(&t, SDLK_RIGHT, 3200.0);
        (void)t0;
        t_check(&t, e.g.state == ST_RESULT, "B: эвакуация -> ST_RESULT");
        t_check(&t, e.g.report.kind == WAH_REPORT_EVAC && e.g.report.evac == 1u,
                "B: отчёт EVAC");
        t_check(&t, e.g.report.req == 0u, "B: эвакуация без реквизиции");
        t_check(&t, e.g.report.xp > 0u, "B: эвакуация 30% XP");
        t_shot(&t, "result_evac");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN && e.g.report.valid == 0u,
                "B: итоги эвакуации закрыты");
    }

    /* Обычное завершение (timeScale 60: 2 мин = 2 с) -> ИТОГИ ЗАЧИСТКИ */
    game_set_time_scale(&e.g, 60u, e.epoch);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE, "B: вторая вылазка (60x)");
    t_check(&t, e.g.radar.duration_ms == 2000u, "B: 60x: вылазка 2 с");
    {
        int guard = 0;
        while (e.g.state == ST_SORTIE && guard++ < 300) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, e.g.state == ST_RESULT, "B: вылазка -> ST_RESULT");
        t_check(&t, e.g.report.kind == WAH_REPORT_SORTIE && e.g.report.evac == 0u,
                "B: отчёт SORTIE");
        t_check(&t, e.g.report.req > 0u && e.g.report.xp > 0u,
                "B: XP и реквизиция начислены");
        t_shot(&t, "result_sortie");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "B: итоги -> ST_MAIN");
    }
    WAH_PRINTF("selftest: B radar crit/miss/jam/clear/evac/sortie=ok\n");

    /* ==== C. Патруль 1 ч + оффлайн-симуляция ==== */
    emu_init(&e, seed + 2u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "C: MAIN");
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_cursor == 3, "C: выбор патруля 1 ч (через серые радар-пункты)");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_PATROL_AWAY, "C: патруль стартовал");
    t_check(&t, e.g.marine.activeActionType == WAH_ACTION_PATROL &&
                  e.g.marine.actionParam == 1u, "C: активный патруль 1 ч");
    t_shot(&t, "patrol_away");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN && e.page == 0, "C: [B] с патруля -> Мостик");
    e.g.progress.dailyQuestClaimed = 1u;
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_SLEEP, "C: долгое [B] -> сон (оффлайн)");
    {
        uint8_t thirst_before = e.g.marine.thirst;
        emu_advance_offline(&e, 3601u);
        t_check(&t, e.g.report.valid == 1u && e.g.report.kind == WAH_REPORT_PATROL,
                "C: оффлайн завершил патруль");
        t_check(&t, e.g.marine.thirst > thirst_before, "C: оффлайн-тик TH +2%/30 мин");
        t_check(&t, e.g.marine.activeActionType == WAH_ACTION_RESULT,
                "C: отчёт о патруле активен");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.g.state == ST_TITLE, "C: пробуждение -> STATE_TITLE");
        t_shot(&t, "title_after_patrol");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_RESULT, "C: [B] с заголовка -> отчёт патруля");
        t_check(&t, e.g.report.duration_h == 1u && e.g.report.kills >= 1u,
                "C: отчёт патруля 1 ч, фраги");
        t_check(&t, e.g.report.req > 0u && e.g.report.xp > 0u,
                "C: патруль дал XP и реквизицию");
        t_shot(&t, "result_patrol");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "C: патруль итоги -> ST_MAIN");
    }
    WAH_PRINTF("selftest: C patrol offline=ok xp=%u req=%u\n", (unsigned)e.g.report.xp,
               (unsigned)e.g.report.req);

    /* ==== D. Ритуал (4 пункта) ==== */
    emu_init(&e, seed + 3u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.g.progress.requisitionPoints = 100u;
    e.g.marine.hp = 50u;
    e.g.marine.armor = 20u;
    e.g.marine.thirst = 60u;
    e.g.marine.rage = 5u;
    e.page = EMU_PAGE_RITUAL;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.ritual_card == 0, "D: Ритуал — селектор 4 подразделов");
    /* T-0059: свечи-алтарь только у «МОЛИТВА» (селектор 3/7). */
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — на 1 РЕМОНТ свечей нет");
    t_shot(&t, "t0059_ritual_other");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 1 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — на 2 АПОТЕКАРИОН свечей нет");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 2 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — на 3 КРАСНАЯ ЧАША свечей нет");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 3 && candles_cluster_pixels(&e) > 80 &&
                  candle_single_pixels(&e) > 20,
            "D: T-0059 — на 4 МОЛИТВА свечи видны (группа справа, одиночная слева)");
    t_shot(&t, "t0059_ritual_pray");
    {
        static uint16_t snap[EMU_W * 8];
        int i;
        int differ = 0;
        double saved_ms = e.now_ms;
        for (i = 0; i < EMU_W * 8; i++) {
            snap[i] = e.fb[(EMU_CANDLE_CLUSTER_Y + i / EMU_W) * EMU_W + i % EMU_W];
        }
        e.now_ms = saved_ms + 167.0;
        emu_render(&e);
        for (i = 0; i < EMU_W * 8; i++) {
            if (e.fb[(EMU_CANDLE_CLUSTER_Y + i / EMU_W) * EMU_W + i % EMU_W] != snap[i]) {
                differ++;
            }
        }
        e.now_ms = saved_ms;
        emu_render(&e);
        t_check(&t, differ > 0,
                "D: T-0059 — мерцание: верхушка пламени сдвигается за 167 мс");
    }
    t_tap(&t, SDLK_LEFT);
    t_tap(&t, SDLK_LEFT);
    t_tap(&t, SDLK_LEFT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 0 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — возврат на 1 РЕМОНТ: свечи снова скрыты");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_card == 1, "D: карточка Ремонта с эффектами/ценой");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — в карточке-подменю свечи не рисуются поверх");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_quick_kind == 1 && e.g.marine.armor == 20u,
            "D: Ремонт — таймер 3 с пошёл, эффект по завершении");
    t_check(&t, emu_ritual_remaining_ms(&e) > 2500.0 && emu_ritual_remaining_ms(&e) <= 3000.0,
            "D: Ремонт — ОСТАЛОСЬ ~00:03");
    t_check(&t, emu_ritual_active_kind(&e) == 1, "D: активен ритуал #1");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — активный Ремонт (kind=1): свечей нет");
    t_shot(&t, "ritual_active");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_cursor == 0 && e.ritual_card == 0,
            "D: пока идёт таймер — остальные 3 серые/недоступны");
    t_frames(&t, 100, 0); /* 3.33 с */
    t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.armor == 30u &&
                  e.g.progress.requisitionPoints == 90u,
            "D: Ремонт завершён: +10 AR за 10 рекв.");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.ritual_cursor == 1, "D: после таймера выбор снова доступен");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_quick_kind == 2 && e.g.marine.hp == 50u,
            "D: Апотекарион — таймер 3 с");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — активный Апотекарион (kind=2): свечей нет");
    t_frames(&t, 100, 0);
    t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.hp == 60u &&
                  e.g.progress.requisitionPoints == 70u,
            "D: Апотекарион +10 HP за 20 рекв.");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_quick_kind == 3 && e.g.marine.thirst == 60u,
            "D: Красная чаша — таймер 3 с, TH пока 60");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — активная Красная чаша (kind=3): свечей нет");
    t_frames(&t, 100, 0);
    t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.thirst == 40u &&
                  e.g.progress.requisitionPoints == 50u && e.g.marine.rage == 10u,
            "D: Красная чаша TH-20, RG+5, 20 рекв.");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    emu_render(&e);
    t_check(&t, e.ritual_card == 1 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — карточка Молитвы: свечи не рисуются поверх (перекрыты)");
    t_shot(&t, "t0059_card");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.marine.activeActionType == WAH_ACTION_RITUAL_ART &&
                  emu_ritual_active_kind(&e) == 4,
            "D: Молитва — таймер 15–30 мин пошёл");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.ritual_cursor == 3 && e.ritual_card == 0,
            "D: Молитва активна — остальные серые/недоступны");
    t_check(&t, emu_ritual_remaining_ms(&e) > 0.0, "D: таймер Молитвы тикает");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) > 80 && candle_single_pixels(&e) > 20,
            "D: T-0059 — активная Молитва (kind=4): свечи видны и не гаснут");
    t_shot(&t, "t0059_pray_active");
    t_shot(&t, "ritual_prayer");
    {
        uint8_t th_before = e.g.marine.thirst;
        emu_advance_offline(&e, 1900u);
        t_check(&t, e.g.marine.activeActionType == WAH_ACTION_NONE,
                "D: молитва завершилась по таймеру");
        t_check(&t, e.g.progress.ritualArtCount == 1u, "D: счётчик молитв = 1");
        t_check(&t, e.g.marine.thirst < th_before, "D: молитва снизила TH");
    }
    t_frames(&t, 1, 0);
    t_shot(&t, "ritual_selector_done");
    WAH_PRINTF("selftest: D ritual 4/4=ok\n");

    /* ==== E. Уровни/ранги, условие Сангвинарной гвардии, Дредноут ==== */
    emu_init(&e, seed + 4u, NULL, 1);
    emu_finish_boot(&e);
    wah_progression_add_xp(&e.g, 250u);
    t_check(&t, e.g.marine.level == 3u && e.g.marine.rank == WAH_RANK_DEVASTATOR,
            "E: 250 XP -> уровень 3, Опустошитель");
    t_check(&t, e.g.marine.armor == 100u, "E: Опустошитель — полная шкала AR");
    wah_progression_add_xp(&e.g, 12500u - 250u);
    t_check(&t, e.g.marine.level == 18u, "E: 12500 XP -> уровень 18");
    t_check(&t, e.g.marine.rank == WAH_RANK_TERMINATOR,
            "E: без реликвий IV тира на 12500 XP остаётся Терминатор");
    (void)wah_relic_unlock(&e.g.progress, 30u);
    (void)wah_relic_unlock(&e.g.progress, 31u);
    (void)wah_relic_unlock(&e.g.progress, 32u); /* Перо из крыла Примарха #33 */
    t_check(&t, wah_progression_guard_eligible(&e.g) == 1,
            "E: 3 реликвии IV тира + Перо — условие Гвардии выполнено");
    wah_progression_update_rank(&e.g);
    t_check(&t, e.g.marine.rank == WAH_RANK_SANGUINARY_GUARD,
            "E: переход в Сангвинарную гвардию");
    e.g.state = ST_MAIN;
    e.page = EMU_PAGE_BRIDGE;
    e.now_ms = 100.0;
    t_shot(&t, "sanguinary_guard");
    {
        Emu b;
        emu_init(&b, seed + 5u, NULL, 1);
        b.g.marine.hadBlackRage = 1u;
        (void)wah_relic_unlock(&b.g.progress, 30u);
        (void)wah_relic_unlock(&b.g.progress, 31u);
        (void)wah_relic_unlock(&b.g.progress, 32u);
        t_check(&t, wah_progression_guard_path_open(&b.g) == 0 &&
                      wah_progression_guard_eligible(&b.g) == 0,
                "E: после срыва путь в Гвардию закрыт навсегда");
        wah_progression_add_xp(&b.g, 12500u);
        t_check(&t, b.g.marine.rank == WAH_RANK_TERMINATOR,
                "E: с hadBlackRage Гвардия недостижима");
    }

    /* Дредноут на Терминаторе (Саркофаг Фуриозо — 100%) */
    emu_init(&e, seed + 6u, NULL, 1);
    e.g.marine.rank = WAH_RANK_TERMINATOR;
    e.g.marine.level = 15u;
    e.g.marine.xp = 8000u;
    e.g.marine.hp = 100u;
    e.g.marine.armor = 100u;
    e.g.marine.rage = 60u;
    (void)wah_relic_unlock(&e.g.progress, 36u); /* #37 Саркофаг Фуриозо */
    emu_finish_boot(&e);
    t_hold(&t, SDLK_SPACE, 1100.0); /* TITLE: долгое B не действует, остаёмся TITLE */
    t_check(&t, e.g.state == ST_TITLE, "E: долгое B на заголовке не действует");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "E: TITLE -> MAIN (Терминатор)");
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST, "E: список Вылазки (Терминатор)");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE, "E: вылазка Терминатора стартовала");
    clear_radar_blips(&e.g);
    e.g.marine.hp = 5u;
    e.g.marine.armor = 0u;
    set_blip(&e.g, 0, WAH_BLIP_SINGLE, 2u, 30u, 90u, 0u, 9999u);
    e.g.radar.blips[0].micro = 3u;
    e.g.radar.blips[0].next_move_ms = e.g.radar.elapsed_ms + e.g.radar.beam_period_ms / 4u;
    e.g.radar.blip_count = 1u;
    {
        int guard = 0;
        while (e.g.marine.rank != WAH_RANK_DREADNOUGHT_FURIOSO && guard++ < 120) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, e.g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO,
                "E: HP 0 на Терминаторе -> Дредноут Фуриозо (RG>=50)");
        t_check(&t, e.g.marine.hp == 100u && e.g.marine.armor == 100u,
                "E: Дредноут восстановил HP/AR до 100%");
        t_check(&t, e.g.pendingDeath == 0u, "E: спасение в Дредноута — не смерть");
    }
    e.g.state = ST_MAIN;
    e.page = EMU_PAGE_BRIDGE;
    e.g.marine.activeActionType = WAH_ACTION_NONE;
    e.now_ms = 100.0;
    t_shot(&t, "dreadnought");
    WAH_PRINTF("selftest: E levels/ranks/guard/dreadnought=ok\n");

    /* ==== F. Срыв -> Рота Смерти -> 3 вылазки -> смерть -> Мемориал -> новый Скаут ==== */
    emu_init(&e, seed + 7u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "F: MAIN");
    {
        char old_name[WAH_NAME_MAX];
        uint8_t mem_before = e.g.memorialCount;
        uint32_t dead_before = e.g.progress.deadMarinesCount;
        int result = WAH_RAGE_CALM;
        int guard = 0;
        int run;
        snprintf(old_name, sizeof(old_name), "%s", e.g.marine.name);
        while (result != WAH_RAGE_FELL && guard++ < 100) {
            e.g.marine.rage = 100u;
            result = wah_curse_on_rage(&e.g);
        }
        t_check(&t, result == WAH_RAGE_FELL, "F: срыв при RG 100 -> Рота Смерти");
        t_check(&t, e.g.marine.rank == WAH_RANK_DEATH_COMPANY &&
                      e.g.marine.deathCompanyRuns == 3u, "F: Рота Смерти, счётчик 3");
        t_check(&t, game_ritual_repair(&e.g) == -1, "F: в Роте Смерти лечение заблокировано");
        e.now_ms = 100.0;
        e.page = EMU_PAGE_BRIDGE;
        t_shot(&t, "death_company");
        game_set_time_scale(&e.g, 60u, e.epoch);
        for (run = 0; run < 3; run++) {
            int fg = 0;
            e.page = EMU_PAGE_SORTIE;
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.state == ST_LIST, "F: список Вылазки в Роте");
            e.sortie_cursor = 0;
            t_tap(&t, SDLK_SPACE);
            t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
            t_check(&t, e.g.state == ST_SORTIE, "F: вылазка Роты стартовала");
            while (e.g.state == ST_SORTIE && fg++ < 300) {
                t_frames(&t, 1, 0);
            }
            if (run < 2) {
                t_check(&t, e.g.state == ST_RESULT, "F: вылазка Роты завершена (отчёт)");
                t_check(&t, e.g.marine.rank == WAH_RANK_DEATH_COMPANY,
                        "F: после вылазки всё ещё Рота Смерти");
                t_check(&t, e.g.marine.deathCompanyRuns == (uint8_t)(2 - run),
                        "F: счётчик вылазок Роты уменьшается");
                t_tap(&t, SDLK_SPACE);
                t_check(&t, e.g.state == ST_MAIN, "F: отчёт Роты закрыт");
            }
        }
        t_check(&t, e.g.state == ST_DEATH, "F: 3-я вылазка -> ST_DEATH");
        t_check(&t, e.g.pendingDeath == 1u && e.g.deathCause == WAH_DEATH_DEATH_COMPANY,
                "F: причина гибели — Рота Смерти");
        t_check(&t, e.g.memorialCount == (uint8_t)(mem_before + 1u),
                "F: запись в Мемориале");
        t_check(&t, e.g.progress.deadMarinesCount == dead_before + 1u,
                "F: счётчик павших увеличен");
        if (e.g.memorialCount > 0u) {
            const wah_memorial_entry *me = &e.g.memorial[e.g.memorialCount - 1u];
            t_check(&t, strcmp(me->name, old_name) == 0, "F: в Мемориале имя павшего");
        }
        t_check(&t, e.g.marine.rank == WAH_RANK_SCOUT && e.g.marine.level == 1u &&
                      e.g.marine.xp == 0u, "F: новый Скаут создан");
        t_shot(&t, "death");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MEMORIAL, "F: ST_DEATH -> ST_MEMORIAL");
        t_shot(&t, "memorial");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_NEW_RECRUIT, "F: Мемориал -> ST_NEW_RECRUIT");
        t_shot(&t, "new_recruit");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN && e.g.newRecruit == 0u &&
                      e.g.pendingDeath == 0u, "F: новый Скаут -> ST_MAIN");
        t_shot(&t, "new_scout_main");
        snprintf(buf, sizeof(buf), "F: old=%s new=%s", old_name, e.g.marine.name);
        (void)buf;
    }
    WAH_PRINTF("selftest: F death-company 3-runs -> death -> memorial -> scout=ok\n");

    /* ==== G. Парирование Штурмовика (окно 0.4 с, [B]) ==== */
    emu_init(&e, seed + 8u, NULL, 1);
    e.g.marine.rank = WAH_RANK_STORMTROOPER;
    e.g.marine.level = 6u;
    e.g.marine.xp = 1100u;
    e.g.marine.hp = 100u;
    e.g.marine.armor = 100u;
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE, "G: вылазка Штурмовика");
    clear_radar_blips(&e.g);
    set_blip(&e.g, 0, WAH_BLIP_SINGLE, 2u, 30u, 90u, 0u, 9999u);
    e.g.radar.blips[0].micro = 3u;
    e.g.radar.blips[0].next_move_ms = e.g.radar.elapsed_ms + e.g.radar.beam_period_ms / 4u;
    e.g.radar.blip_count = 1u;
    {
        int guard = 0;
        while (!e.g.radar.parry_active && guard++ < 150) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, e.g.radar.parry_active == 1u, "G: касание центра -> окно парирования");
        t_shot(&t, "radar_parry");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.parry_active == 0u && e.g.radar.kills >= 1u,
                "G: [B] в окне 0.4 с — парирование");
        t_check(&t, strstr(e.flash_text, "ПАРИРОВАНИЕ") != NULL, "G: вспышка ПАРИРОВАНИЕ");
    }
    WAH_PRINTF("selftest: G stormtrooper parry=ok\n");

    /* ==== S. T-0058: заставка «ВЫСАДКА» (дроп-под) перед стартом миссии ==== */
    t_check(&t, wah_v3_drop_pod.w == 140 && wah_v3_drop_pod.h == 193 &&
                  wah_v3_drop_pod.transparent == 0 && wah_v3_drop_pod.palette != NULL &&
                  wah_v3_drop_pod.pixels != NULL &&
                  WAH_V3_DROP_POD_W == 140 && WAH_V3_DROP_POD_H == 193,
            "S: ассет дроп-пода 140x193 (4bpp, 16 цветов, индекс 0 прозрачный)");
    t_check(&t, strcmp(EMU_SPLASH_TITLE, "ВЫСАДКА") == 0 &&
                  strstr(EMU_SPLASH_HINT, "[B]") != NULL &&
                  emu_utf8_chars(EMU_SPLASH_TITLE) * 12 <= EMU_W &&
                  emu_utf8_chars(EMU_SPLASH_SUB) * 6 <= EMU_W &&
                  emu_utf8_chars(EMU_SPLASH_HINT) * 6 <= EMU_W &&
                  EMU_SPLASH_POD_X + EMU_SPLASH_POD_W <= EMU_W &&
                  EMU_SPLASH_POD_Y > 21 &&
                  EMU_SPLASH_POD_Y + EMU_SPLASH_POD_H <= 216 &&
                  EMU_SPLASH_MS >= 2200.0 && EMU_SPLASH_MS <= 2600.0,
            "S: тексты заставки влезают, под 140x193 не перекрыт полосами, ~2.3 с");

    emu_init(&e, seed + 11u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "S: MAIN");
    t_check(&t, emu_splash_phase(&e) == 0 && !emu_splash_active(&e),
            "S: на Мостике заставки нет");
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST, "S: модалка 2/7 ВЫСАДКА НА СКИТАЛЬЦА");
    t_frames(&t, 10, 0);
    t_check(&t, emu_splash_phase(&e) == 0 && e.g.state == ST_LIST,
            "S: в модалке без [B] заставка не стартует");
    {
        uint32_t ep0 = e.epoch;
        uint8_t th0 = e.g.marine.thirst;
        uint8_t rg0 = e.g.marine.rage;
        uint8_t hp0 = e.g.marine.hp;
        double start0;
        int guard;

        t_tap(&t, SDLK_SPACE); /* подтверждение: РАДАР 2 МИН */
        t_check(&t, emu_splash_active(&e) && emu_splash_phase(&e) == 1,
                "S: [B] в модалке -> заставка «ВЫСАДКА», фаза 1");
        t_check(&t, e.g.state == ST_LIST && e.g.marine.activeActionType == WAH_ACTION_NONE &&
                      e.g.radar.status != WAH_RADAR_ACTIVE && e.splash_start_count == 0u,
                "S: до конца заставки миссия не стартовала, fsm_start_* не вызван");
        start0 = e.splash_start_ms;
        t_tap(&t, SDLK_LEFT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, emu_splash_active(&e) && e.splash_start_ms == start0 &&
                      e.g.state == ST_LIST && e.sortie_cursor == 0,
                "S: [A]/[C] на заставке игнорируются");

        t_frames(&t, 9, 0); /* ~0.3 с: под входит сверху */
        t_check(&t, emu_splash_phase(&e) == 1, "S: фаза 1 — вход сверху");
        emu_render(&e);
        t_check(&t, splash_title_pixels(&e) > 150 && splash_bottom_pixels(&e) > 60 &&
                      splash_pod_pixels(&e) > 300,
                "S: фаза 1 — кадр: заголовок ВЫСАДКА, подсказка, дроп-под в кадре");
        t_shot(&t, "splash_enter");
        t_check(&t, e.epoch == ep0 && e.g.marine.thirst == th0 && e.g.marine.rage == rg0 &&
                      e.g.marine.hp == hp0,
                "S: фаза 1 — таймеры/голод/жажда/ярость не тикают");

        t_frames(&t, 10, 0); /* ~0.63 с: центр */
        t_check(&t, emu_splash_phase(&e) == 2, "S: фаза 2 — центр/тряска");
        emu_render(&e);
        t_check(&t, splash_pod_pixels(&e) > 700 && splash_title_pixels(&e) > 150 &&
                      splash_bottom_pixels(&e) > 60,
                "S: фаза 2 — дроп-под по центру, заголовок и подсказка на месте");
        t_shot(&t, "splash_center");
        t_frames(&t, 14, 0); /* ~1.1 с: искры/выхлоп у основания */
        t_check(&t, emu_splash_phase(&e) == 2 && e.splash_start_count == 0u,
                "S: фаза 2 — центр с искрами, fsm_start_* ещё не вызван");
        emu_render(&e);
        t_check(&t, splash_pod_pixels(&e) > 700, "S: фаза 2 (искры) — под в кадре");
        t_shot(&t, "splash_sparks");
        t_check(&t, e.epoch == ep0 && e.g.marine.thirst == th0 && e.g.marine.rage == rg0,
                "S: фаза 2 — тик ядра не идёт");

        t_frames(&t, 19, 0); /* ~1.73 с: пик вспышки */
        t_check(&t, emu_splash_phase(&e) == 3, "S: фаза 3 — вспышка/затухание");
        emu_render(&e);
        t_check(&t, splash_bright_pixels(&e) > 20000,
                "S: фаза 3 — вспышка (кадр светлеет)");
        t_shot(&t, "splash_flash");
        t_check(&t, e.g.state == ST_LIST && e.splash_start_count == 0u && e.epoch == ep0,
                "S: фаза 3 — миссия ещё не стартовала, таймеры стоят");

        guard = 0;
        while (emu_splash_active(&e) && guard++ < 40) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, !emu_splash_active(&e) && e.g.state == ST_SORTIE &&
                      e.g.radar.status == WAH_RADAR_ACTIVE,
                "S: авто-переход — после заставки стартовал радар");
        t_check(&t, e.splash_start_count == 1u, "S: fsm_start_sortie вызван ровно один раз");
        t_check(&t, e.g.radar.duration_ms == 120000u, "S: радар 2 мин = 120000 мс");
        t_check(&t, e.epoch == ep0, "S: за заставку epoch не вырос (тик ядра не шёл)");
        t_shot(&t, "splash_radar_after");
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_SORTIE && e.splash_start_count == 1u &&
                      !emu_splash_active(&e),
                "S: повторный [B] не запускает миссию дважды");
    }

    /* [B]-скип в фазе 1: миссия стартует сразу, ровно один раз */
    emu_init(&e, seed + 12u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST, "S: модалка перед [B]-скипом");
    t_tap(&t, SDLK_SPACE);
    t_frames(&t, 4, 0);
    t_check(&t, emu_splash_active(&e) && emu_splash_phase(&e) == 1,
            "S: скип — заставка идёт, фаза 1");
    {
        uint32_t ep0 = e.epoch;
        t_tap(&t, SDLK_SPACE); /* [B] скип */
        t_check(&t, !emu_splash_active(&e) && e.g.state == ST_SORTIE &&
                      e.g.radar.status == WAH_RADAR_ACTIVE,
                "S: [B]-скип -> сразу радар");
        t_check(&t, e.splash_start_count == 1u, "S: [B]-скип — fsm_start_sortie один раз");
        t_check(&t, e.epoch == ep0, "S: [B]-скип — epoch не менялся");
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_SORTIE && e.splash_start_count == 1u &&
                      !emu_splash_active(&e),
                "S: [B] после скипа не запускает второй раз");
    }

    /* Долгое [B] на заставке: пока держишь — ничего не отменяется и не стартует раньше,
     * отпускание [B] = скип, ровно один запуск */
    emu_init(&e, seed + 14u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, emu_splash_active(&e), "S: заставка для долгого [B]");
    {
        int i;
        int guard;
        t_push_key(SDLK_SPACE, 1);
        t_pump(&t);
        for (i = 0; i < 32; i++) { /* ~1.07 с удержания: длинный [B] сработал бы на 1.0 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, emu_splash_active(&e) && emu_splash_phase(&e) == 2 &&
                      e.g.state == ST_LIST && e.splash_start_count == 0u,
                "S: долгое [B] на заставке игнорируется (не отмена и не старт)");
        t_push_key(SDLK_SPACE, 0);
        t_pump(&t);
        t_check(&t, !emu_splash_active(&e) && e.g.state == ST_SORTIE &&
                      e.splash_start_count == 1u,
                "S: отпускание [B] после удержания — скип, старт один раз");
        guard = 0;
        while (guard++ < 20) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, e.g.state == ST_SORTIE && e.splash_start_count == 1u &&
                      !emu_splash_active(&e),
                "S: после скипа заставка не возвращается");
    }

    /* timeScale 60x не ускоряет и не ломает заставку (реальные мс эмулятора) */
    emu_init(&e, seed + 13u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    game_set_time_scale(&e.g, 60u, e.epoch);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, emu_splash_active(&e) && emu_splash_phase(&e) == 1,
            "S: 60x — заставка стартовала");
    {
        uint32_t ep0 = e.epoch;
        double start0 = e.splash_start_ms;
        int guard = 0;
        int elapsed_frames = 0;
        while (emu_splash_active(&e) && guard++ < 120) {
            t_frames(&t, 1, 0);
            elapsed_frames++;
        }
        t_check(&t, !emu_splash_active(&e) && e.g.state == ST_SORTIE &&
                      e.splash_start_count == 1u,
                "S: 60x — авто-переход после заставки, один fsm_start_*");
        t_check(&t, e.splash_start_ms == start0 && elapsed_frames >= 68 &&
                      elapsed_frames <= 72,
                "S: 60x — заставка идёт ~2.3 с реального времени (69-70 кадров)");
        t_check(&t, e.epoch == ep0, "S: 60x — тик ядра за заставку не ускорен");
        t_check(&t, e.g.radar.duration_ms == 2000u, "S: 60x — вылазка 2 мин = 2000 мс");
    }

    /* ПАТРУЛЬ: заставка перед fsm_start_patrol, [B]-скип, один запуск */
    emu_init(&e, seed + 15u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_cursor == 3, "S: выбран ПАТРУЛЬ 1 Ч");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, emu_splash_active(&e) && e.splash_is_patrol == 1 && e.splash_val == 1,
            "S: подтверждение ПАТРУЛЯ -> заставка «ВЫСАДКА»");
    t_check(&t, e.g.state == ST_LIST && e.g.marine.activeActionType == WAH_ACTION_NONE,
            "S: патруль ещё не стартовал");
    t_frames(&t, 16, 0); /* ~0.53 с — фаза 2 */
    t_check(&t, e.g.marine.activeActionType == WAH_ACTION_NONE && emu_splash_phase(&e) == 2,
            "S: таймер патруля не тикает на заставке");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, !emu_splash_active(&e) && e.g.state == ST_PATROL_AWAY &&
                  e.g.marine.activeActionType == WAH_ACTION_PATROL &&
                  e.g.marine.actionParam == 1u,
            "S: [B]-скип -> патруль 1 ч стартовал");
    t_check(&t, e.splash_start_count == 1u, "S: fsm_start_patrol вызван один раз");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN && !emu_splash_active(&e) &&
                  e.splash_start_count == 1u,
            "S: повторный [B] — без второго запуска");
    WAH_PRINTF("selftest: S splash drop-pod (3 phases, skip, 60x, patrol)=ok\n");

    /* ==== H. Сейв/загрузка и статус заголовка ==== */
    if (save_path[0] != '\0') {
        (void)remove(save_path);
        save_and_reload_check(&t, save_path);
    }
    WAH_PRINTF("selftest: H save/load title-status=ok\n");

    /* ==== M. T-0064: живые пиксель-анимации 6 состояний космодесантника ==== */
    emu_init(&e, seed + 21u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE,
            "M: MAIN на 1/7 МОСТИК");

    /* Тайминги кадров по ТЗ (мс) и номер кадра. */
    t_check(&t, EMU_ANIM_IDLE_MS == 700 && EMU_ANIM_REPAIR_MS == 250 &&
                  EMU_ANIM_PRAY_MS == 900 && EMU_ANIM_THIRST_MS == 180 &&
                  EMU_ANIM_RAGE_MS == 150 && EMU_ANIM_WOUND_MS == 800,
            "M: периоды кадров 700/250/900/180/150/800 мс");
    t_check(&t, emu_marine_anim_frame(0, 0.0) == 0 &&
                  emu_marine_anim_frame(0, 699.0) == 0 &&
                  emu_marine_anim_frame(0, 700.0) == 1 &&
                  emu_marine_anim_frame(0, 1400.0) == 0,
            "M: покой — 2 кадра, смена каждые 700 мс");
    t_check(&t, emu_marine_anim_frame(1, 0.0) == 0 &&
                  emu_marine_anim_frame(1, 250.0) == 1 &&
                  emu_marine_anim_frame(1, 500.0) == 2 &&
                  emu_marine_anim_frame(1, 750.0) == 0,
            "M: ремонт — 3 кадра по 250 мс");
    t_check(&t, emu_marine_anim_frame(2, 899.0) == 0 &&
                  emu_marine_anim_frame(2, 900.0) == 1 &&
                  emu_marine_anim_frame(2, 1800.0) == 0,
            "M: молитва — 2 кадра по 900 мс");
    t_check(&t, emu_marine_anim_frame(3, 0.0) == 0 &&
                  emu_marine_anim_frame(3, 180.0) == 1 &&
                  emu_marine_anim_frame(3, 360.0) == 2 &&
                  emu_marine_anim_frame(3, 540.0) == 0,
            "M: жажда — 3 кадра по 180 мс");
    t_check(&t, emu_marine_anim_frame(4, 0.0) == 0 &&
                  emu_marine_anim_frame(4, 150.0) == 1 &&
                  emu_marine_anim_frame(4, 300.0) == 2 &&
                  emu_marine_anim_frame(4, 450.0) == 0,
            "M: ярость — 3 кадра по 150 мс");
    t_check(&t, emu_marine_anim_frame(5, 799.0) == 0 &&
                  emu_marine_anim_frame(5, 800.0) == 1 &&
                  emu_marine_anim_frame(5, 1600.0) == 0,
            "M: ранение — 2 кадра по 800 мс");

    /* Приоритет состояний: ритуал > Рота Смерти > ярость > ранение > жажда > покой. */
    {
        uint16_t maxhp = wah_max_hp(&e.g.progress, &e.g.marine);
        uint16_t keep_hp = e.g.marine.hp;
        uint8_t keep_ar = e.g.marine.armor;
        uint8_t keep_th = e.g.marine.thirst;
        uint8_t keep_rg = e.g.marine.rage;
        uint8_t keep_rank = e.g.marine.rank;
        uint16_t low;

        t_check(&t, emu_bridge_sprite_state(&e) == 0, "M: покой по умолчанию");
        low = (uint16_t)((unsigned)maxhp * 30u / 100u);
        if (low > 0u) {
            low--;
        }
        e.g.marine.hp = low;
        t_check(&t, emu_bridge_sprite_state(&e) == 5,
                "M: ЗДОР < 30% макс. -> критическое ранение");
        e.g.marine.hp = (uint16_t)((unsigned)maxhp * 30u / 100u + 1u);
        t_check(&t, emu_bridge_sprite_state(&e) == 0,
                "M: ЗДОР ~30% — ещё не ранение");
        e.g.marine.hp = keep_hp;
        e.g.marine.armor = 0u;
        t_check(&t, emu_bridge_sprite_state(&e) == 5,
                "M: БРОНЯ == 0 -> критическое ранение");
        e.g.marine.armor = keep_ar;
        e.g.marine.thirst = 66u;
        t_check(&t, emu_bridge_sprite_state(&e) == 3,
                "M: ЖАЖДА > 65 -> приступ красной жажды");
        e.g.marine.thirst = 65u;
        t_check(&t, emu_bridge_sprite_state(&e) == 0,
                "M: ЖАЖДА == 65 — ещё не приступ");
        e.g.marine.thirst = 80u;
        e.g.marine.armor = 0u;
        t_check(&t, emu_bridge_sprite_state(&e) == 5,
                "M: приоритет: ранение > жажда");
        e.g.marine.armor = keep_ar;
        e.g.marine.rage = 100u;
        t_check(&t, emu_bridge_sprite_state(&e) == 4,
                "M: приоритет: ярость > жажда");
        e.g.marine.rage = 99u;
        e.g.marine.thirst = keep_th;
        t_check(&t, emu_bridge_sprite_state(&e) == 0,
                "M: ЯРОСТЬ 99 — ещё не ярость");
        e.g.marine.rage = keep_rg;
        e.ritual_quick_kind = 1;
        e.ritual_quick_until_ms = e.now_ms + 3000.0;
        t_check(&t, emu_ritual_active_kind(&e) == 1 && emu_bridge_sprite_state(&e) == 1,
                "M: ритуал 1 РЕМОНТ -> кузня");
        e.ritual_quick_kind = 2;
        t_check(&t, emu_ritual_active_kind(&e) == 2 && emu_bridge_sprite_state(&e) == 1,
                "M: ритуал 2 АПОТЕКАРИОН -> кузня/медблок");
        e.ritual_quick_kind = 3;
        t_check(&t, emu_ritual_active_kind(&e) == 3 && emu_bridge_sprite_state(&e) == 2,
                "M: ритуал 3 КРАСНАЯ ЧАША -> молитва/чаша");
        e.ritual_quick_kind = 0;
        e.ritual_quick_until_ms = 0.0;
        e.g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
        t_check(&t, emu_ritual_active_kind(&e) == 4 && emu_bridge_sprite_state(&e) == 2,
                "M: ритуал 4 МОЛИТВА -> молитва");
        e.g.marine.armor = 0u;
        e.g.marine.rage = 100u;
        t_check(&t, emu_bridge_sprite_state(&e) == 2,
                "M: приоритет: ритуал > ярость/ранение");
        e.g.marine.activeActionType = WAH_ACTION_NONE;
        e.g.marine.armor = keep_ar;
        e.g.marine.rage = keep_rg;
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        t_check(&t, emu_bridge_sprite_state(&e) == 4,
                "M: Рота Смерти -> состояние ярости");
        e.g.marine.hp = 1u;
        e.g.marine.armor = 0u;
        e.g.marine.thirst = 90u;
        t_check(&t, emu_bridge_sprite_state(&e) == 4,
                "M: приоритет: Рота Смерти > ранение/жажда");
        e.g.marine.rank = keep_rank;
        e.g.marine.hp = keep_hp;
        e.g.marine.armor = keep_ar;
        e.g.marine.thirst = keep_th;
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        t_check(&t, emu_bridge_sprite_state(&e) == 4,
                "M: Дредноут — как раньше (state 4)");
        e.g.marine.rank = keep_rank;
    }

    /* Покой (Idle): 2 кадра, вдох — сдвиг верха, ноги неподвижны, визор ярче. */
    {
        static uint16_t snap[96 * 112];
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_VISOR_GREEN) == 0,
                "M: покой кадр 1 — визор базового цвета");
        t_shot(&t, "t0064_bridge_idle_1");
        fb_take_snap(&e, 4, 53, snap);
        e.now_ms = 710.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_VISOR_GREEN) > 0,
                "M: покой кадр 2 (вдох) — визор ярче #55FF55");
        t_check(&t, fb_diff_snap(&e, 4, 53, snap, 0, 62) > 200,
                "M: покой кадр 2 — верх (Y < 62) сдвинут вверх на 1 px");
        t_check(&t, fb_diff_snap(&e, 4, 53, snap, 62, 112) == 0,
                "M: покой кадр 2 — ноги (Y >= 62) неподвижны");
        t_shot(&t, "t0064_bridge_idle_2");
    }

    /* Ремонт в кузне: 3 кадра — вспышка сварки, искры, тлеющее пятно. */
    {
        static uint16_t snap[96 * 112];
        e.ritual_quick_kind = 1;
        e.ritual_quick_until_ms = 5000.0;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_WELD_WHITE) == 4,
                "M: ремонт кадр 1 — вспышка сварки 2x2 #FFFFFF");
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_BLUE) > 20 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_RED_BRIGHT) > 4,
                "M: ремонт кадр 1 — техно-сервитор справа (корпус + сенсор)");
        t_shot(&t, "t0064_bridge_repair_1");
        fb_take_snap(&e, 4, 53, snap);
        e.now_ms = 260.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_WELD_WHITE) == 0 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_SPARK_GOLD) == 2 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_SPARK_ORANGE) == 3,
                "M: ремонт кадр 2 — 5 искр #FFD700/#FF6600, вспышки нет");
        t_check(&t, fb_diff_snap(&e, 4, 53, snap, 14, 28) > 0,
                "M: ремонт кадр 2 — рука сервитора опущена к броне");
        t_shot(&t, "t0064_bridge_repair_2");
        e.now_ms = 510.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_EMBER_RED) == 6,
                "M: ремонт кадр 3 — искры темнеют #CC3300 + тлеющее пятно 1x1");
        t_shot(&t, "t0064_bridge_repair_3");
        e.ritual_quick_kind = 0;
        e.ritual_quick_until_ms = 0.0;
    }

    /* Молитва / Искусство: луч Примарха (24 -> 28 px), кадило и дым. */
    {
        int gold0;
        int gold1;
        int smoke0;
        int smoke1;
        int ysum0;
        int ysum1;
        e.g.marine.activeActionType = WAH_ACTION_RITUAL_ART;
        e.g.marine.actionEndEpoch = e.epoch + 600u;
        e.now_ms = 10.0;
        emu_render(&e);
        gold0 = fb_count_col(&e, 4, 53, 99, 164, EMU_COL_BEAM_GOLD);
        smoke0 = fb_count_col(&e, 4, 53, 99, 164, EMU_COL_SMOKE_GREY);
        ysum0 = fb_sum_y_col(&e, 4, 53, 99, 164, EMU_COL_SMOKE_GREY);
        t_check(&t, gold0 > 400, "M: молитва кадр 1 — луч Примарха #FFD700 (сетка 1x1, 24 px)");
        t_check(&t, smoke0 == 4 && fb_count_col(&e, 4, 53, 99, 164, EMU_COL_WHITE) > 20,
                "M: молитва кадр 1 — сервочереп-кадило и 4 px дыма #A0A0A0");
        t_shot(&t, "t0064_bridge_pray_1");
        e.now_ms = 910.0;
        emu_render(&e);
        gold1 = fb_count_col(&e, 4, 53, 99, 164, EMU_COL_BEAM_GOLD);
        smoke1 = fb_count_col(&e, 4, 53, 99, 164, EMU_COL_SMOKE_GREY);
        ysum1 = fb_sum_y_col(&e, 4, 53, 99, 164, EMU_COL_SMOKE_GREY);
        t_check(&t, gold1 > gold0, "M: молитва кадр 2 — луч шире (28 px против 24)");
        t_check(&t, smoke1 == 4 && ysum1 == ysum0 - 8,
                "M: молитва кадр 2 — дым поднялся на 2 px вверх и 1 px вбок");
        t_shot(&t, "t0064_bridge_pray_2");
        e.g.marine.activeActionType = WAH_ACTION_NONE;
        e.g.marine.actionEndEpoch = 0u;
    }

    /* Подвариант «Красная чаша» (kind=3, RITUAL_QUICK_SEC = 3 с). */
    {
        static uint16_t snap[96 * 112];
        e.ritual_quick_kind = 3;
        e.ritual_quick_until_ms = 5000.0;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_CHALICE_RED) == 3 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_GOLD_BRIGHT) >= 70,
                "M: Красная чаша — золотая чаша 10x12 и 3 алых пикселя #FF1A1A");
        t_shot(&t, "t0064_bridge_chalice_1");
        fb_take_snap(&e, 4, 53, snap);
        e.now_ms = 910.0;
        emu_render(&e);
        t_check(&t, fb_diff_snap(&e, 4, 53, snap, 0, 112) > 50,
                "M: Красная чаша — анимация молитвы идёт (кадр 2 отличается)");
        t_shot(&t, "t0064_bridge_chalice_2");
        e.ritual_quick_kind = 0;
        e.ritual_quick_until_ms = 0.0;
    }

    /* Приступ Красной Жажды: дрожь верха -1/0/+1, визоры #FF0000, аура. */
    {
        static uint16_t snap[96 * 112];
        e.g.marine.thirst = 80u;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_EYE_RED) >= 8,
                "M: жажда кадр 1 — визоры перекрашены в #FF0000");
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_AURA_RED) +
                          fb_count_col(&e, 4, 53, 99, 164, EMU_COL_AURA_BRIGHT) == 5,
                "M: жажда кадр 1 — аура 5 кроваво-красных пикселей");
        t_shot(&t, "t0064_bridge_thirst_1");
        fb_take_snap(&e, 4, 53, snap);
        e.now_ms = 190.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_BLIK_RED) == 2 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_EYE_RED) >= 8,
                "M: жажда кадр 2 — 2 красных пикселя-блика от визоров");
        t_shot(&t, "t0064_bridge_thirst_2");
        e.now_ms = 370.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_AURA_RED) +
                          fb_count_col(&e, 4, 53, 99, 164, EMU_COL_AURA_BRIGHT) == 5,
                "M: жажда кадр 3 — аура поднялась, 5 пикселей");
        t_check(&t, fb_diff_snap(&e, 4, 53, snap, 62, 112) == 0,
                "M: жажда — ноги (Y >= 62) неподвижны");
        t_shot(&t, "t0064_bridge_thirst_3");
        e.g.marine.thirst = 20u;
    }

    /* Чёрная ярость / Рота Смерти: palette swap, кресты X, замах/удар/помехи. */
    {
        e.g.marine.rage = 100u;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_CROSS_RED) > 20,
                "M: ярость кадр 1 — алые косые кресты X на нагруднике/наплечниках");
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_RGB565(213, 36, 41)) == 0 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_RGB565(255, 90, 90)) == 0 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_IRON_LIGHT) > 50,
                "M: ярость — красные оттенки брони заменены на угольные на лету");
        t_shot(&t, "t0064_bridge_rage_1");
        e.now_ms = 160.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_AURA_BRIGHT) == 2 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_CROSS_RED) > 20,
                "M: ярость кадр 2 (удар) — дуговой след замаха 4 px перед оружием");
        t_shot(&t, "t0064_bridge_rage_2");
        e.now_ms = 310.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_WHITE) == 3,
                "M: ярость кадр 3 — вокс-помехи 6 px (3 белых) вокруг шлема");
        t_shot(&t, "t0064_bridge_rage_3");
        e.g.marine.rage = 0u;
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_CROSS_RED) > 20 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_IRON_LIGHT) > 50,
                "M: Рота Смерти — та же анимация ярости с угольной бронёй и крестами");
        t_shot(&t, "t0064_bridge_dc");
        e.g.marine.rank = WAH_RANK_SCOUT;
    }

    /* Критическое ранение: верх опущен, КЗ, кровь вниз на 4 px. */
    {
        uint16_t maxhp = wah_max_hp(&e.g.progress, &e.g.marine);
        int y0;
        int y1;
        e.g.marine.hp = (uint16_t)((unsigned)maxhp * 20u / 100u);
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_ARC_BLUE) == 2 &&
                      fb_count_col(&e, 4, 53, 99, 164, EMU_COL_WHITE) > 4,
                "M: ранение кадр 1 — короткое замыкание #00BFFF/#FFFFFF у наплечника");
        y0 = fb_sum_y_col(&e, 4, 53, 99, 164, EMU_COL_BLOOD_RED);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_BLOOD_RED) == 1 && y0 > 0,
                "M: ранение кадр 1 — алый пиксель крови #CC0000");
        t_shot(&t, "t0064_bridge_wound_1");
        e.now_ms = 810.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 4, 53, 99, 164, EMU_COL_ARC_BLUE) == 0,
                "M: ранение кадр 2 — короткое замыкание погасло");
        y1 = fb_sum_y_col(&e, 4, 53, 99, 164, EMU_COL_BLOOD_RED);
        t_check(&t, y1 == y0 + 4, "M: ранение кадр 2 — кровь сместилась вниз на 4 px");
        t_shot(&t, "t0064_bridge_wound_2");
        e.g.marine.hp = 100u;
    }

    /* 3/7 РИТУАЛ: анимации 4 подразделов (чаша — у КРАСНОЙ ЧАШИ). */
    {
        e.g.state = ST_LIST;
        e.page = EMU_PAGE_RITUAL;
        e.ritual_card = 0;
        e.ritual_cursor = 0;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 72, 34, 167, 145, EMU_COL_WELD_WHITE) == 4,
                "M: 3/7 РИТУАЛ 1 РЕМОНТ — вспышка сварки в крупной анимации");
        t_shot(&t, "t0064_ritual_repair");
        e.ritual_cursor = 1;
        e.now_ms = 260.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 72, 34, 167, 145, EMU_COL_SPARK_GOLD) +
                          fb_count_col(&e, 72, 34, 167, 145, EMU_COL_SPARK_ORANGE) == 5,
                "M: 3/7 РИТУАЛ 2 АПОТЕКАРИОН — искры сварки (кадр 2)");
        t_shot(&t, "t0064_ritual_apothecary");
        e.ritual_cursor = 2;
        e.now_ms = 10.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 72, 34, 167, 145, EMU_COL_CHALICE_RED) == 3 &&
                      fb_count_col(&e, 72, 34, 167, 145, EMU_COL_GOLD_BRIGHT) >= 70,
                "M: 3/7 РИТУАЛ 3 КРАСНАЯ ЧАША — золотая чаша 10x12 и 3 алых пикселя");
        t_shot(&t, "t0064_ritual_chalice");
        e.ritual_cursor = 3;
        e.now_ms = 910.0;
        emu_render(&e);
        t_check(&t, fb_count_col(&e, 72, 34, 167, 145, EMU_COL_BEAM_GOLD) > 400 &&
                      fb_count_col(&e, 72, 34, 167, 145, EMU_COL_SMOKE_GREY) == 4 &&
                      fb_count_col(&e, 72, 34, 167, 145, EMU_COL_CHALICE_RED) == 0,
                "M: 3/7 РИТУАЛ 4 МОЛИТВА — луч Примарха и дым кадила (28 px)");
        t_shot(&t, "t0064_ritual_pray");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.ritual_cursor = 0;
    }
    WAH_PRINTF("selftest: M T-0064 marine anim 6 states (idle/repair/pray+chalice/thirst/rage/DC/wound)=ok\n");

    WAH_PRINTF("selftest: %s (fails=%d, checks=%d, frames=%lu, screenshots=%d)\n",
               t.fails == 0 ? "PASS" : "FAIL", t.fails, t.checks, t.frames, t.shot_no);
    SDL_Quit();
    return t.fails == 0 ? 0 : 1;
}

/* ==== Замер FPS ==== */

static int run_benchmark(double seconds, uint64_t seed)
{
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    SDL_RendererInfo info;
    Emu e;
    double start;
    double frame_start;
    double cpu_sum = 0.0;
    double cpu_max = 0.0;
    double elapsed;
    unsigned long frames = 0;
    double target = 1000.0 / (double)EMU_FPS;
    int i;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "benchmark: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    win = SDL_CreateWindow("wahagotchi emu benchmark", SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, EMU_W * EMU_SCALE, EMU_H * EMU_SCALE,
                           SDL_WINDOW_HIDDEN);
    if (win == NULL) {
        fprintf(stderr, "benchmark: окно: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (ren == NULL) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (ren == NULL) {
        fprintf(stderr, "benchmark: рендерер: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, EMU_W,
                            EMU_H);
    if (tex == NULL) {
        fprintf(stderr, "benchmark: текстура: %s\n", SDL_GetError());
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    emu_init(&e, seed, NULL, 1);
    emu_finish_boot(&e);
    e.g.state = ST_SORTIE;
    e.page = EMU_PAGE_SORTIE;
    wah_radar_start(&e.g, 5u, e.epoch);
    clear_radar_blips(&e.g);
    for (i = 0; i < 5; i++) {
        uint8_t kind = (uint8_t)i;
        uint8_t ring = (i == 2 || i == 3) ? 1u : 0u;
        set_blip(&e.g, i, kind, ring, (kind == WAH_BLIP_PATRIARCH) ? 100u : 30u,
                 (uint16_t)(i * 65 + 15), 1u, (uint32_t)(i * 120));
    }
    e.g.radar.blip_count = 5u;
    e.g.radar.auspex_ms = 1000000u;
    e.g.radar.heat = 40u;
    e.g.radar.beam_angle = 40u;

    start = wall_ms();
    {
        double next_due = start + target;
        while (wall_ms() - start < seconds * 1000.0) {
            frame_start = wall_ms();
            emu_update(&e, target);
            emu_render(&e);
            present(&e, ren, tex);
            elapsed = wall_ms() - frame_start;
            cpu_sum += elapsed;
            if (elapsed > cpu_max) {
                cpu_max = elapsed;
            }
            frames++;
            pace_frame(&next_due, target);
        }
    }
    elapsed = wall_ms() - start;
    (void)SDL_GetRendererInfo(ren, &info);
    WAH_PRINTF("benchmark: screen=%dx%d x%d, renderer=%s, seconds=%.2f, frames=%lu, fps=%.2f, "
               "avg_frame_ms=%.3f, max_frame_ms=%.3f\n",
               EMU_W, EMU_H, EMU_SCALE, info.name != NULL ? info.name : "?", elapsed / 1000.0,
               frames, (double)frames * 1000.0 / elapsed,
               frames > 0 ? cpu_sum / (double)frames : 0.0, cpu_max);

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

/* ==== CLI и основной цикл ==== */

static void print_help(const char *argv0)
{
    printf("Вахагочи — SDL2-эмулятор v3 (240x240 x3, 7 страниц, радар v3)\n");
    printf("Запуск: %s [опции]\n", argv0);
    printf("Опции:\n");
    printf("  --seed N          зерно генератора (по умолчанию 20261217)\n");
    printf("  --save PATH       файл сейва (по умолчанию wahagotchi_emu.sav)\n");
    printf("  --reset           начать без сейва (старый сейв удаляется)\n");
    printf("  --speed X         множитель игрового времени (по умолчанию 1.0)\n");
    printf("  --selftest        автотест v3 через SDL-события клавиатуры\n");
    printf("  --shots DIR       папка для снимков BMP в самотесте\n");
    printf("  --benchmark SEC   замер FPS (скрытое окно 720x720)\n");
    printf("  --help            эта справка\n");
    printf("Клавиши (три кнопки):\n");
    printf("  [A] VOL-  : Left / Up   (карусель назад, в списке влево/вверх, сброс тепла на радаре)\n");
    printf("  [B] BOOT  : Space/Enter (выбор/действие/выстрел; долгое >=1 c — Приказ дня/сон/назад)\n");
    printf("  [C] VOL+  : Right/Down  (карусель вперёд, в списке вправо/вниз, Ауспекс/эвакуация на радаре)\n");
    printf("  Esc       : выход из эмулятора\n");
}

int main(int argc, char **argv)
{
    uint64_t seed = 20261217u;
    const char *save_path = "wahagotchi_emu.sav";
    int fresh = 0;
    int do_selftest = 0;
    int do_bench = 0;
    double bench_sec = 3.0;
    double speed = -1.0;
    const char *shots = "";
    int i;
    Emu e;

    (void)setvbuf(stdout, NULL, _IONBF, 0);
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (uint64_t)strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--save") == 0 && i + 1 < argc) {
            save_path = argv[++i];
        } else if (strcmp(argv[i], "--reset") == 0) {
            fresh = 1;
        } else if (strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
            speed = strtod(argv[++i], NULL);
        } else if (strcmp(argv[i], "--selftest") == 0) {
            do_selftest = 1;
        } else if (strcmp(argv[i], "--shots") == 0 && i + 1 < argc) {
            shots = argv[++i];
        } else if (strcmp(argv[i], "--benchmark") == 0) {
            do_bench = 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                bench_sec = strtod(argv[++i], NULL);
            }
        } else {
            fprintf(stderr, "Неизвестная опция: %s (--help)\n", argv[i]);
            return 2;
        }
    }

    SDL_SetMainReady();
    if (do_selftest) {
        return run_selftest(shots, seed);
    }
    if (do_bench) {
        if (bench_sec <= 0.1) {
            bench_sec = 0.1;
        }
        return run_benchmark(bench_sec, seed);
    }

    if (fresh && save_path != NULL && save_path[0] != '\0') {
        (void)remove(save_path);
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    {
        SDL_Window *win;
        SDL_Renderer *ren;
        SDL_Texture *tex;
        double last_wall;
        int quit = 0;
        win = SDL_CreateWindow("Wahagotchi emu v3 240x240 x3", SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED, EMU_W * EMU_SCALE, EMU_H * EMU_SCALE,
                               SDL_WINDOW_SHOWN);
        if (win == NULL) {
            fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            SDL_Quit();
            return 1;
        }
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
        if (ren == NULL) {
            ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        }
        if (ren == NULL) {
            fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 1;
        }
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, EMU_W,
                                EMU_H);
        if (tex == NULL) {
            fprintf(stderr, "SDL_CreateTexture: %s\n", SDL_GetError());
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 1;
        }
        emu_init(&e, seed, save_path, fresh);
        if (speed > 0.0) {
            e.time_mult = speed;
        }
        last_wall = wall_ms();
        {
            double next_due = last_wall + 1000.0 / (double)EMU_FPS;
            while (!quit) {
                double now;
                double dt;
                pump_events(&e, &quit);
                if (quit) {
                    break;
                }
                now = wall_ms();
                dt = now - last_wall;
                last_wall = now;
                if (dt < 0.0) {
                    dt = 0.0;
                }
                if (dt > 100.0) {
                    dt = 100.0;
                }
                emu_update(&e, dt);
                emu_render(&e);
                present(&e, ren, tex);
                pace_frame(&next_due, 1000.0 / (double)EMU_FPS);
            }
        }
        (void)emu_save(&e);
        SDL_DestroyTexture(tex);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
    }
    SDL_Quit();
    return 0;
}
