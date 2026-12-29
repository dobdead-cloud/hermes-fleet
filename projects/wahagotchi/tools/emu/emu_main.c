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
#include "assets_v3_gen_data.h"
#include "assets_v3_drop_pod_data.h"
#include "assets_v3_extra_data.h"
#include "assets_v3_frame_data.h"
#include "combat.h"
#include "content.h"
#include "curse.h"
#include "font6x8.h"
#include "maps_embed.h"
#include "patrol.h"
#include "save.h"
#include "sound.h"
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
    e->nav_anim_dir = 0;     /* T-0130: без шторки перехода на снимке */
    emu_render(e);
    snprintf(path, sizeof(path), "%s/%02d_%s.bmp", t->shots, t->shot_no++, name);
    emu_save_bmp(e, path);
}

static void t_shot(TestCtx *t, const char *name)
{
    shot_emu(t, t->e, name);
}

/* T-0094: кадр с тостом (shot_emu гасит тост ради чистого кадра). */
static void t_shot_toast(TestCtx *t, const char *name)
{
    char path[700];
    if (t->shots == NULL || t->shots[0] == '\0') {
        return;
    }
    emu_render(t->e);
    snprintf(path, sizeof(path), "%s/%02d_%s.bmp", t->shots, t->shot_no++, name);
    emu_save_bmp(t->e, path);
}

/* T-0118: есть ли строка в сводке реликвий. */
static int t_sum_has(const wah_relic_summary *s, const char *text)
{
    int i;
    for (i = 0; i < (int)s->line_count; i++) {
        if (strcmp(s->lines[i], text) == 0) {
            return 1;
        }
    }
    return 0;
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

/* T-0141: прокрутить реальное время одним шагом (таймеры ритуалов в ×1 —
 * 60 с игры = 60 с реальных; покадрово это 3600 кадров). */
static void t_skip_ms(TestCtx *t, double ms)
{
    emu_update(t->e, ms);
    t->frames++;
}

/* T-0144/T-0148: ручной выстрел в selftest — ставим ползунок в точность acc
 * (позиция в %), жмём [B]. 1 — выстрел прошёл (shots вырос).
 * Окна T-0148: ИДЕАЛ ±7, попадание ±23, зацеп ±40. */
static double t_aim_frac(int acc)
{
    switch (acc) {
    case WAH_AIM_IDEAL:
        return 50.0; /* центр — ИДЕАЛ (±7 %) */
    case WAH_AIM_HIT:
        return 62.0; /* |pos-50| = 12 — попадание (±23 %) */
    case WAH_AIM_GRAZE:
        return 78.0; /* 28 — зацеп (±40 %) */
    default:
        return 92.0; /* 42 — промах */
    }
}

static int t_fire(TestCtx *t, int acc)
{
    uint32_t s0 = t->e->battle.shots;

    t->e->battle.aim_ms = WAH_BATTLE_AIM_MS * t_aim_frac(acc) / 100.0;
    t_tap(t, SDLK_SPACE);
    return t->e->battle.shots > s0 ? 1 : 0;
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

/* T-0102: плашка на карте — снимается [C] ПРОДОЛЖИТЬ ([B] на ней не работает). */
static void t_plaque_c(TestCtx *t)
{
    t_tap(t, SDLK_RIGHT);
}

/* T-0125: ВЫСАДКА — список из 3 пунктов (0 МИССИИ, 1 ЗАЧИСТКА, 2 ПОИСК).
 * Из ST_MAIN на странице ВЫСАДКА: [B] открывает список, [C] — выбор пункта,
 * [B] — войти в экран режима (радар/патрули). */
static void t_sortie_pick_mode(TestCtx *t, int list_item)
{
    int i;

    for (i = 0; i < list_item; i++) {
        t_tap(t, SDLK_RIGHT);
    }
    t_tap(t, SDLK_SPACE);
}

/* T-0079d: ритуал-испытание — дождаться, пока маркер войдёт в зону текущего
 * импульса, и ударить [B]. Если импульс уже битый — сначала дождаться
 * следующего. */
static void trial_hit_frame(TestCtx *t)
{
    Emu *e = t->e;
    int imp;
    double zc;
    int guard = 0;

    imp = emu_ritual_trial_impulse(e);
    while (e->trial_active && emu_ritual_trial_impulse(e) == imp &&
           e->trial_resolved[imp] && guard < 200) {
        emu_update(e, t->dt);
        t->frames++;
        guard++;
    }
    if (!e->trial_active) {
        return;
    }
    imp = emu_ritual_trial_impulse(e);
    zc = emu_ritual_trial_zone_c(e, imp);
    guard = 0;
    while (e->trial_active && emu_ritual_trial_impulse(e) == imp && guard < 200) {
        double pos = emu_ritual_trial_pos(e);
        double d = pos - zc;
        if (d < 0.0) {
            d = -d;
        }
        if (d <= 0.06) {
            break;
        }
        emu_update(e, t->dt);
        t->frames++;
        guard++;
    }
    if (e->trial_active) {
        t_tap(t, SDLK_SPACE);
    }
}

/* T-0079d: пропустить текущий импульс испытания (не жать [B]) — промах. */
static void trial_skip_impulse(TestCtx *t)
{
    Emu *e = t->e;
    int imp = emu_ritual_trial_impulse(e);
    int guard = 0;

    while (e->trial_active && emu_ritual_trial_impulse(e) == imp && guard < 200) {
        emu_update(e, t->dt);
        t->frames++;
        guard++;
    }
}

/* T-0079d: дождаться конца испытания (непройденные импульсы = промахи). */
static void trial_wait_end(TestCtx *t)
{
    Emu *e = t->e;
    int guard = 0;

    while (e->trial_active && guard < 200) {
        emu_update(e, t->dt);
        t->frames++;
        guard++;
    }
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

/* T-0104: навести луч на блип (idx >= 0) и дать полный магазин. */
static void radar_aim(Emu *e, int idx)
{
    if (idx >= 0 && idx < (int)WAH_MAX_BLIPS) {
        e->g.radar.beam_angle = e->g.radar.blips[idx].angle;
    }
    e->g.radar.ammo = e->g.radar.ammo_max;
    e->g.radar.reload_until_ms = 0u;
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

/* T-0098: красные пиксели вспышки урона в центре радара (радиус 14). */
static int radar_center_red_px(const Emu *e)
{
    int n = 0;
    int dx;
    int dy;

    for (dy = -14; dy <= 14; dy++) {
        for (dx = -14; dx <= 14; dx++) {
            uint16_t p;
            int r;
            int g;
            int b;

            if (dx * dx + dy * dy > 14 * 14) {
                continue;
            }
            p = e->fb[(EMU_RADAR_CY + dy) * EMU_W + EMU_RADAR_CX + dx];
            r = (int)((p >> 11) & 31u);
            g = (int)((p >> 5) & 63u);
            b = (int)(p & 31u);
            if (r >= 24 && g <= 12 && b <= 12) {
                n++;
            }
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

/* T-0059: пиксели в прямоугольнике, отличные от EMU_COL_BG (карточка-подменю:
 * фон очищается в EMU_COL_BG, поэтому свечей там быть не должно). */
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

/* T-0090: число пикселей заданного цвета в прямоугольнике (фокус рамки
 * реликвии на СБОРе — яркая/тусклая). */
static int zone_color_pixels(const Emu *e, int x0, int y0, int x1, int y1,
                             uint16_t color)
{
    int n = 0;
    int x;
    int y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x < 0 || x >= EMU_W || y < 0 || y >= EMU_H) {
                continue;
            }
            if (e->fb[y * EMU_W + x] == color) {
                n++;
            }
        }
    }
    return n;
}

/* T-0110: пиксель рамки из RLE-потока (0xFFFF — прозрачный). */
static uint16_t frame_pixel_at(const WahFrameImage *img, int x, int y)
{
    int pos = 0;
    int i;
    int want;

    if (img == NULL || img->rle == NULL || img->palette == NULL || x < 0 || y < 0 ||
        x >= (int)img->w || y >= (int)img->h) {
        return 0xFFFFu;
    }
    want = y * (int)img->w + x;
    for (i = 0; i + 1 < (int)img->rle_len; i += 2) {
        int n = (int)img->rle[i];
        uint8_t idx = img->rle[i + 1];
        if (want < pos + n) {
            return (idx == img->transparent) ? 0xFFFFu : img->palette[idx];
        }
        pos += n;
    }
    return 0xFFFFu;
}

/* T-0059: цвета пламени из палитр ассетов свечей (уникальны относительно
 * 12 фонов T-0066 — маска пламени с учётом фона). */
#define SELFTEST_CLUSTER_FLAME 0xF734u
#define SELFTEST_SINGLE_FLAME 0xFC2Cu

/* T-0070: пиксель фонового ассета (16bpp raw RGB565 little-endian). */
static uint16_t bg_asset_pixel(const WahV3GenImage *img, int x, int y)
{
    const uint8_t *p;
    if (img == NULL || img->pixels == NULL || img->bpp != 16 || img->w <= 0 || img->h <= 0) {
        return EMU_COL_BG;
    }
    p = img->pixels + ((size_t)y * (size_t)img->w + (size_t)x) * 2u;
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* T-0070: число непрозрачных пикселей ассета (0 — пустой/битый). */
static int img_opaque_pixels(const WahV3GenImage *img)
{
    int n = 0;
    int x;
    int y;
    if (img == NULL || img->pixels == NULL || img->w == 0 || img->h == 0) {
        return 0;
    }
    if (img->bpp == 16) {
        return img->transparent == 0xFF ? (int)img->w * (int)img->h : 0;
    }
    if (img->bpp != 8 || img->palette == NULL) {
        return 0;
    }
    for (y = 0; y < (int)img->h; y++) {
        const uint8_t *src = img->pixels + (size_t)y * (size_t)img->w;
        for (x = 0; x < (int)img->w; x++) {
            if (src[x] != img->transparent) {
                n++;
            }
        }
    }
    return n;
}

/* T-0070: различаются ли пиксели двух gen-ассетов одинакового размера. */
static int img_pixels_differ(const WahV3GenImage *a, const WahV3GenImage *b)
{
    size_t bytes;
    if (a == NULL || b == NULL || a->pixels == NULL || b->pixels == NULL ||
        a->w != b->w || a->h != b->h || a->bpp != b->bpp) {
        return 0;
    }
    bytes = (size_t)a->w * (size_t)a->h * (a->bpp == 16 ? 2u : 1u);
    return memcmp(a->pixels, b->pixels, bytes) != 0;
}

/* T-0066: фон ритуала (та же логика, что в render_ritual). */
static int ritual_bg_id(const Emu *e)
{
    int act = emu_ritual_active_kind(e);
    int cursor = e->ritual_cursor;
    int kind;
    if (cursor < 0 || cursor > 3) {
        cursor = 0;
    }
    kind = (act != 0) ? act : (cursor + 1);
    if (kind == 2) {
        return WAH_V3_GEN_BG_APOTHECARY;
    }
    if (kind == 3) {
        return WAH_V3_GEN_BG_CHALICE;
    }
    if (kind >= 4) {
        return WAH_V3_GEN_BG_CHAPEL;
    }
    return WAH_V3_GEN_BG_FORGE;
}

/* T-0066: фон id совпал с кадром на участке без UI (x=0..12, y=21..155). */
static int bg_region_matches_id(const Emu *e, int id)
{
    const WahV3GenImage *img;
    int x;
    int y;
    if (id < 0 || id >= WAH_V3_GEN_BG_COUNT) {
        return 0;
    }
    img = &wah_v3_gen_bg[id];
    if (img->pixels == NULL || img->bpp != 16 || img->w != EMU_W || img->h != EMU_H) {
        return 0;
    }
    for (y = 21; y <= 155; y++) {
        for (x = 0; x <= 12; x++) {
            if (e->fb[y * EMU_W + x] != bg_asset_pixel(img, x, y)) {
                return 0;
            }
        }
    }
    return 1;
}

/* T-0066: на участке без UI ровно один фон, и это id. */
static int bg_region_only(const Emu *e, int id)
{
    int i;
    int n = 0;
    int found = -1;
    for (i = 0; i < WAH_V3_GEN_BG_COUNT; i++) {
        if (bg_region_matches_id(e, i)) {
            n++;
            found = i;
        }
    }
    return n == 1 && found == id;
}

/* T-0059: отличия прямоугольника от фонового ассета (без свечей — 0). */
static int candle_zone_vs_bg(const Emu *e, int bg_id, int x0, int y0, int x1, int y1)
{
    const WahV3GenImage *img;
    int n = 0;
    int x;
    int y;
    if (bg_id < 0 || bg_id >= WAH_V3_GEN_BG_COUNT) {
        return -1;
    }
    img = &wah_v3_gen_bg[bg_id];
    if (img->pixels == NULL || img->bpp != 16) {
        return -1;
    }
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x < 0 || x >= EMU_W || y < 0 || y >= EMU_H) {
                continue;
            }
            if (e->fb[y * EMU_W + x] != bg_asset_pixel(img, x, y)) {
                n++;
            }
        }
    }
    return n;
}

/* Группа свечей справа внизу рамки 3/7 (x=178..215, y=100..147). */
static int candles_cluster_pixels(const Emu *e)
{
    return candle_zone_vs_bg(e, ritual_bg_id(e), EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                             EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                             EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1);
}

/* Одиночная свеча слева внизу: x=23..53, y=90..147 (запас ±3 px по краям). */
static int candle_single_pixels(const Emu *e)
{
    return candle_zone_vs_bg(e, ritual_bg_id(e), EMU_CANDLE_SINGLE_X - 3,
                             EMU_CANDLE_SINGLE_Y, EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3,
                             EMU_CANDLE_SINGLE_Y + EMU_CANDLE_SINGLE_H - 1);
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
    t_tap(&tt, SDLK_SPACE);
    t_tap(&tt, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&tt, SDLK_SPACE);
    t_tap(&tt, SDLK_SPACE);
    t_tap(&tt, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(t, e.g.state == ST_SORTIE, "save/load: вылазка запущена");
    e.g.radar.duration_ms = e.g.radar.elapsed_ms + 200u; /* T-0132: вылазка ×1, не ждать 2 мин */
    {
        int guard = 0;
        while (e.g.state == ST_SORTIE && guard++ < 400) {
            t_frames(&tt, 1, 0);
        }
    }
    t_check(t, e.g.state == ST_RESULT, "save/load: вылазка завершена");
    t_tap(&tt, SDLK_SPACE);
    t_check(t, e.g.state == ST_RESULT, "save/load: T-0101 [B] на итогах не работает");
    t_tap(&tt, SDLK_RIGHT);
    if (e.rankup_active) {
        t_tap(&tt, SDLK_RIGHT); /* T-0079b/T-0101: окно «НОВЫЙ РАНГ» -> [C] ПРИНЯТЬ СЛУЖБУ */
    }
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

/* T-0082: поставить бойца на тайл (проверки геометрии карты в самотесте). */
static void selftest_place(wah_walk *w, int x, int y, int dir)
{
    w->x = (uint8_t)x;
    w->y = (uint8_t)y;
    w->from_x = (uint8_t)x;
    w->from_y = (uint8_t)y;
    w->to_x = (uint8_t)x;
    w->to_y = (uint8_t)y;
    w->dir = (uint8_t)(dir & 3);
    w->stepping = 0u;
    w->step_back = 0u;
    w->step_t = 0.0;
    w->step_ms = 0.0;
    wah_walk_camera(w);
}

/* T-0084: посадить генокрада в миссию (самотест боя на карте). */
static void bt_put(Emu *e, int idx, int x, int y)
{
    wah_mission *m = &e->mission;

    m->mobs[idx].alive = 1u;
    m->mobs[idx].x = (uint8_t)x;
    m->mobs[idx].y = (uint8_t)y;
    if ((int)m->mob_count < idx + 1) {
        m->mob_count = (uint8_t)(idx + 1);
    }
    m->wave_total = m->mob_count;
    m->wave_spawned = m->mob_count;
    m->wave_alive = m->mob_count;
    m->phase = WAH_WAVE_HUNT;
    m->timer_ms = 100000.0;
    if ((int)e->battle.mob_seen < idx + 1) {
        e->battle.mob_seen = (uint8_t)(idx + 1);
    }
    e->battle.hp[idx] = WAH_BATTLE_MOB_HP;
    e->battle.step_ms[idx] = 0.0;
    e->battle.atk_ms[idx] = 0.0;
    e->battle.vis[idx] = 0u;
    e->battle.vis_ms[idx] = 0.0;
    e->battle.door_bx[idx] = -1;
    e->battle.door_by[idx] = -1;
}

/* T-0100: вход в карту для старых блоков самотеста — без скрытых ловушек
 * (ловушки и засады проверяются отдельным блоком Y на чистой карте). */
static int st_map_start(Emu *e, const wah_map_def *def)
{
    int ok = emu_map_start(e, def);
    if (ok) {
        e->mission.trap_count = 0u;
        wah_mission_clear_goals(&e->mission); /* T-0105: старые блоки — без точек */
    }
    return ok;
}

/* T-0105: пройти все цели-точки миссии напрямую (самотест). */
static void st_goals_complete(Emu *e)
{
    int i;

    for (i = 0; i < (int)e->mission.goal_point_count; i++) {
        if (!e->mission.goal_point_done[i]) {
            (void)wah_mission_interact(&e->mission,
                                       (int)e->mission.goal_point_x[i],
                                       (int)e->mission.goal_point_y[i]);
        }
    }
}

/* T-0105: встать на проходимый тайл рядом с целью-точкой (для скрина цели). */
static void st_place_near_goal(Emu *e, int idx)
{
    static const int odx[8] = { -2, 2, -3, 3, -1, 1, 0, 0 };
    static const int ody[8] = { 0, 0, 0, 0, -2, 2, -3, 3 };
    const wah_map_def *def = e->walk.def;
    int gx = (int)e->mission.goal_point_x[idx];
    int gy = (int)e->mission.goal_point_y[idx];
    int k;

    for (k = 0; k < 8; k++) {
        int nx = gx + odx[k];
        int ny = gy + ody[k];

        if (def == NULL || nx <= 0 || ny <= 0 ||
            nx >= (int)def->width - 1 || ny >= (int)def->height - 1) {
            continue;
        }
        if (def->rows[ny * (int)def->width + nx] == '.') {
            selftest_place(&e->walk, nx, ny, 0);
            return;
        }
    }
    selftest_place(&e->walk, gx, gy, 0);
}

static int run_selftest(const char *shots_dir, uint64_t seed)
{
    TestCtx t;
    Emu e;
    char save_path[700];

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
    emu_mission_seed_override((uint32_t)(seed ^ 0x9E3779B9u)); /* T-0139: seed миссии фиксирован */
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
    t_check(&t, emu_utf8_chars(EMU_HINT_TOP) * 6 <= EMU_W &&
                  emu_utf8_chars(EMU_HINT_SUB) * 6 <= EMU_W &&
                  emu_utf8_chars(EMU_HINT_BRIDGE) * 6 <= EMU_W &&
                  emu_utf8_chars(EMU_HINT_BRIDGE_DOSSIER) * 6 <= EMU_W,
            "A: подсказки навигации не обрезаны (верх/подэкран/Мостик)");
    t_check(&t, strcmp(EMU_HINT_TOP, "") == 0 &&
                  strcmp(EMU_HINT_SUB, "A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД") == 0 &&
                  strstr(EMU_HINT_BRIDGE, "[B]") != NULL &&
                  strstr(EMU_HINT_BRIDGE_DOSSIER, "ДОСЬЕ") != NULL,
            "A: T-0130/T-0135 подсказки: верх пуст (вместо текста счётчик «[A] N/6 [C]»), подэкран «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД»");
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
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT,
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

    /* T-0088/T-0125: короткое [B] на Мостике — Приказ дня (когда есть прогресс
     * и не сдан); иначе (доп. 24.12, владелец) — открывается ДОСЬЕ, без тоста.
     * Доступа в миссии с Мостика нет. Долгое [B] — сон. */
    e.g.progress.dailyQuestProgress = 40u;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_ORDER, "A: короткое [B] на Мостике -> карточка Приказ дня");
    t_frames(&t, 2, 0);
    t_shot(&t, "order");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] из приказа -> ST_MAIN");
    e.g.progress.dailyQuestClaimed = 1u;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.mission_menu_active == 0 &&
                  e.mission_brief_active == 0 && e.page == EMU_PAGE_BRIDGE &&
                  e.dossier_open == 1 && e.dossier_scroll == 0 &&
                  emu_nav_depth(&e) == 1,
            "A: T-0130 приказ сдан — [B] на Мостике открывает ДОСЬЕ (подэкран Мостика)");
    t_check(&t, strstr(e.toast, "В РАЗДЕЛЕ ВЫСАДКА") == NULL,
            "A: T-0125 [B] на Мостике — без тоста про ВЫСАДКУ");
    t_frames(&t, 2, 0);
    t_shot(&t, "t0125_bridge_dossier");
    t_hold(&t, SDLK_SPACE, 1100.0); /* T-0130: долгое [B] в Досье — назад на Мостик */
    t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE && e.dossier_open == 0,
            "A: T-0130 долгое [B] в Досье — назад на Мостик");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_SLEEP, "A: долгое [B] на Мостике -> сон");
    t_shot(&t, "sleep");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.g.state == ST_TITLE, "A: любое нажатие в сне -> STATE_TITLE");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "A: заголовок снова -> ST_MAIN");
    e.g.progress.dailyQuestProgress = 0u;

    /* T-0125/T-0130: 6 разделов по кругу (КАМПАНИЯ и ДОСЬЕ убраны из меню) */
    {
        int p;
        static const char *const PAGE_SHOTS[EMU_PAGE_COUNT] = {
            "bridge_page", "sortie", "ritual",
            "reliquary", "chronicle", "cogitator"
        };
        t_check(&t, EMU_PAGE_COUNT == 6, "A: T-0130 меню из 6 разделов");
        t_check(&t, e.page == 0, "A: снова 1/6");
        for (p = 1; p < EMU_PAGE_COUNT; p++) {
            t_tap(&t, SDLK_RIGHT);
            t_check(&t, e.page == p, "A: [C] листает карусель вперёд");
            t_shot(&t, PAGE_SHOTS[p]);
        }
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == 0, "A: 6/6 -> 1/6 по кругу");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 1, "A: 1/6 -> 6/6 по кругу");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 2, "A: [A] листает назад");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_COUNT - 1, "A: 5/6 -> 6/6");
    }

    /* Когитатор: T-0132 «УСКОРЕНИЕ ×5» (1 ↔ 5), маркер [X5] на Мостике */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_COGITATOR,
            "A: 7/7 Когитатор -> список");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.cog_cursor == 2, "A: курсор на УСКОРЕНИЕ");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, game_time_scale(&e.g) == 5u, "A: УСКОРЕНИЕ переключено на X5");
    t_check(&t, fsm_indicator_x5(&e.g) == 1, "A: fsm_indicator_x5 == 1");
    t_check(&t, strstr(e.toast, "УСКОРЕНИЕ: X5") != NULL, "A: тост «УСКОРЕНИЕ: X5»");
    t_shot(&t, "cogitator_x5");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_COGITATOR,
            "A: долгое [B] из списка -> карусель");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.page == 0, "A: 7/7 -> 1/7");
    t_frames(&t, 2, 0);
    t_shot(&t, "bridge_x5");
    /* обратно X1 */
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.page == EMU_PAGE_COGITATOR, "A: 1/7 -> 7/7 (A)");
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, game_time_scale(&e.g) == 1u, "A: УСКОРЕНИЕ переключено на X1");
    t_check(&t, strstr(e.toast, "УСКОРЕНИЕ: X1") != NULL, "A: тост «УСКОРЕНИЕ: X1»");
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

    /* T-0125: ВЫСАДКА — список из 3 пунктов: МИССИИ / ЗАЧИСТКА СКИТАЛЬЦА / ПОИСКОВАЯ МИССИЯ */
    t_tap(&t, SDLK_LEFT); /* на 1/7 через 7/7? page=6 -> left = 5? проверим ниже */
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE,
            "A: ВЫСАДКА -> список пунктов");
    t_check(&t, e.sortie_screen == 0 && e.sortie_list_cursor == 0,
            "A: T-0125 ВЫСАДКА — экран 0, первый пункт МИССИИ");
    t_check(&t, EMU_SORTIE_LIST_COUNT == 3, "A: T-0125 в ВЫСАДКЕ 3 пункта");
    t_shot(&t, "sortie_list");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_list_cursor == 1, "A: T-0125 [C] -> ЗАЧИСТКА СКИТАЛЬЦА");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_list_cursor == 2, "A: T-0125 [C] -> ПОИСКОВАЯ МИССИЯ");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.sortie_list_cursor == 1, "A: T-0125 [A] -> назад к ЗАЧИСТКЕ");
    t_check(&t, emu_sortie_choice_count() == 4, "A: T-0097 — в режимах 4 пункта (1 зачистка + 3 поиска)");
    t_check(&t, emu_sortie_mode_available(&e, 0) && emu_sortie_mode_available(&e, 1),
            "A: Скауту доступны оба режима");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 1 && e.sortie_mode == 0 &&
                  e.sortie_cursor == 0,
            "A: [B] на ЗАЧИСТКЕ -> экран миссии радара");
    {
        EmuSortieOpt o0;
        EmuSortieOpt o2;
        EmuSortieOpt o3;
        t_check(&t, emu_sortie_choice_get(&e, 0, &o0) && o0.available && o0.val == 2 &&
                      !o0.is_patrol, "A: T-0097 — одна зачистка 2 МИН доступна Скауту");
        t_check(&t, emu_sortie_choice_get(&e, 3, &o3) && o3.is_patrol && o3.val == 3,
                "A: 3-й поиск — РЕЛИКВАРИЙ 3 ч");
        t_check(&t, emu_sortie_choice_get(&e, 2, &o2) && o2.is_patrol && !o2.available &&
                      o2.val == 2, "A: поиск 2 ч серый Скауту");
        t_check(&t, strcmp(o0.label, "ЗАТОПЛЕННЫЕ ТРЮМЫ") == 0 &&
                      emu_utf8_chars(o0.label) * 6 <= 132,
                "A: имя зачистки влезает в плашку целиком");
    }
    /* T-0058: на экране миссий без подтверждения [B] заставка «ВЫСАДКА» не стартует */
    t_check(&t, emu_splash_phase(&e) == 0 && !emu_splash_active(&e),
            "S: на экране 2 без подтверждения заставки нет");
    t_frames(&t, 45, 0); /* 1.5 с в меню миссий */
    t_check(&t, e.g.state == ST_LIST && emu_splash_phase(&e) == 0 &&
                  e.g.marine.activeActionType == WAH_ACTION_NONE,
            "S: 1.5 с на экране 2 без [B] — ни заставки, ни миссии");
    t_shot(&t, "sortie_modal");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_cursor == 0, "A: [C] — серые 3/5 МИН пропущены, курсор на 2 МИН");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0 && e.sortie_list_cursor == 1,
            "A: долгое [B] с экрана миссий -> назад к списку ВЫСАДКИ (ЗАЧИСТКА)");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_list_cursor == 2, "A: T-0125 выбран ПОИСК (пункт 3)");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.sortie_screen == 1 && e.sortie_mode == 1 && e.sortie_cursor == 1,
            "A: экран поиска — ЭВАКУАЦИЯ (1 Ч)");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.sortie_cursor == 1, "A: серые 2/3 Ч поиска пропущены");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.g.state == ST_MAIN, "A: долгое [B] назад из ВЫСАДКИ");
    t_check(&t, emu_splash_phase(&e) == 0 && !emu_splash_active(&e) &&
                  e.g.marine.activeActionType == WAH_ACTION_NONE,
            "S: отмена в меню — заставки нет");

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

    /* ==== R. T-0079b: «УРОВЕНЬ +1» в сводке и окно «НОВЫЙ РАНГ» ==== */
    emu_init(&e, seed + 31u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "R: MAIN для окна ранга");
    {
        /* T-0079b (ревью): на старте игры экран Скаута — «НАСЛЕДНИК», а не «НОВЫЙ РЕКРУТ». */
        int keep_state = e.g.state;
        e.g.state = ST_NEW_RECRUIT;
        e.g.progress.deadMarinesCount = 0u;
        emu_render(&e);
        t_shot(&t, "heir_start");
        e.g.state = keep_state;
    }
    e.g.state = ST_RESULT;
    e.g.report.valid = 1u;
    e.g.report.kind = WAH_REPORT_SORTIE;
    e.g.report.xp = 120u;
    e.g.report.kills = 4u;
    e.g.marine.level = 2u;
    e.g.marine.rank = WAH_RANK_SCOUT;
    e.mission_tracked = 1;
    e.mission_level0 = 2;
    e.mission_rank0 = WAH_RANK_SCOUT;
    e.rankup_active = 0;
    emu_render(&e);
    /* результат вылазки: уровень 2 -> 3, Скаут -> Опустошитель */
    e.g.marine.level = 3u;
    e.g.marine.rank = WAH_RANK_DEVASTATOR;
    emu_render(&e);
    t_shot(&t, "result_levelup");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_RESULT && e.rankup_active == 0,
            "R: T-0101 [B] в сводке вылазки ничего не делает");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.rankup_active == 1 && e.rankup_rank == (int)WAH_RANK_DEVASTATOR,
            "R: T-0101 [C] в сводке при смене ранга -> окно «НОВЫЙ РАНГ»");
    t_check(&t, e.rankup_phrase == 0 || e.rankup_phrase == 1,
            "R: выбрана одна из двух фраз (0/1)");
    t_check(&t, e.g.state == ST_RESULT, "R: сводка не закрыта, пока окно ранга открыто");
    emu_render(&e);
    t_shot(&t, "rankup_new");
    t_hold(&t, SDLK_SPACE, 1100.0);
    t_check(&t, e.rankup_active == 1 && e.g.state == ST_RESULT,
            "R: долгое [B] на окне ранга не закрывает его");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.rankup_active == 1 && e.g.state == ST_RESULT,
            "R: T-0101 [B] на окне ранга не работает");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, !e.rankup_active && e.g.state == ST_MAIN,
            "R: T-0101 [C] ПРИНЯТЬ СЛУЖБУ -> Мостик");
    /* T-0079d: карточка дозор-события — выбор A/C, подтверждение B, ДАЛЕЕ */
    e.card_active = 1;
    e.card_event = 0;
    e.card_choice = 0;
    e.card_done = 0;
    e.card_res[0] = '\0';
    emu_render(&e);
    t_shot(&t, "event_card");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.card_choice == 1, "D: [C] на карточке события -> выбор 2");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.card_choice == 0, "D: [A] на карточке события -> выбор 1");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.card_done == 1 && e.card_res[0] != '\0',
            "D: [B] подтвердил выбор — строка итога есть");
    emu_render(&e);
    t_shot(&t, "event_result");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.card_active == 0, "D: [B] ДАЛЕЕ закрыл карточку события");
    WAH_PRINTF("selftest: R rankup window + level line=ok\n");

    /* ==== W. T-0080: честная атрибуция прироста TH/RG в сводке ==== */
    emu_init(&e, seed + 32u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "W: MAIN для сводки TH/RG");
    e.g.marine.thirst = 30u;
    e.g.marine.thirstFrac = 0u;
    e.g.marine.rage = 20u;
    e.g.marine.rageFrac = 0u;
    e.mission_tracked = 1;
    e.mission_th0 = 30;
    e.mission_rg0 = 20;
    e.mission_level0 = (int)e.g.marine.level;
    e.mission_rank0 = (int)e.g.marine.rank;
    e.rankup_active = 0;
    wah_curse_src_reset(&e.g);
    wah_curse_add_thirst_src(&e.g, 5, WAH_CURSE_SRC_BREACH);  /* прорыв: +5 TH */
    wah_curse_add_rage_src(&e.g, 4, WAH_CURSE_SRC_BREACH);    /* прорыв: +4 RG */
    wah_curse_add_thirst_centi_src(&e.g, 50, WAH_CURSE_SRC_MISS); /* выстрел в пустоту: +0.5 TH */
    wah_curse_add_rage_src(&e.g, 3, WAH_CURSE_SRC_MISS);      /* выстрел в пустоту: +3 RG */
    wah_curse_add_thirst_centi_src(&e.g, 100, WAH_CURSE_SRC_FRAG); /* 10 фрагов: +1 TH */
    t_check(&t, wah_curse_th_src_centi(&e.g, WAH_CURSE_SRC_BREACH) == 500,
            "W: TH-копилка ПРОРЫВ = 5");
    t_check(&t, wah_curse_rg_src(&e.g, WAH_CURSE_SRC_BREACH) == 4,
            "W: RG-копилка ПРОРЫВ = 4");
    t_check(&t, wah_curse_th_src_centi(&e.g, WAH_CURSE_SRC_MISS) == 50,
            "W: TH-копилка ПРОМАХ = 0.5");
    t_check(&t, wah_curse_rg_src(&e.g, WAH_CURSE_SRC_MISS) == 3,
            "W: RG-копилка ПРОМАХ = 3");
    t_check(&t, (int)e.g.marine.thirst == 36 && (int)e.g.marine.rage == 27,
            "W: шкалы 36/27 после вкладов");
    e.g.state = ST_RESULT;
    e.g.report.valid = 1u;
    e.g.report.kind = WAH_REPORT_SORTIE;
    e.g.report.xp = 90u;
    e.g.report.kills = 10u;
    e.g.report.missed = 1u;
    emu_render(&e);
    t_shot(&t, "result_th_causes");
    wah_curse_src_reset(&e.g);
    t_check(&t, wah_curse_th_src_centi(&e.g, WAH_CURSE_SRC_BREACH) == 0 &&
                  wah_curse_rg_src(&e.g, WAH_CURSE_SRC_BREACH) == 0,
            "W: сброс копилок на старте");
    /* T-0080 ревью: дробный вклад <1 в скобки не попадает (усечение к нулю),
     * формат скобок — положительные без знака, отрицательные со знаком. */
    {
        char sbuf[96];
        e.mission_th0 = 30;
        e.mission_rg0 = 20;
        e.g.marine.thirst = 30u;
        e.g.marine.thirstFrac = 0u;
        e.g.marine.rage = 20u;
        e.g.marine.rageFrac = 0u;
        wah_curse_src_reset(&e.g);
        wah_curse_add_thirst_centi_src(&e.g, 50, WAH_CURSE_SRC_MISS);  /* 1 промах 0.5 */
        wah_curse_add_thirst_centi_src(&e.g, 50, WAH_CURSE_SRC_FRAG);  /* 5 фрагов 0.5 */
        t_check(&t, (int)e.g.marine.thirst == 31 && (int)e.g.marine.thirstFrac == 0,
                "W: 0.5+0.5 TH -> шкала +1");
        emu_curse_summary_line(&e, 0, sbuf, sizeof(sbuf));
        t_check(&t, strcmp(sbuf, "ЖАЖДА +1") == 0,
                "W: дробный вклад <1 в скобки не попадает");
        /* целые вклады: формат «ЖАЖДА +7 (ПРОРЫВ 5, ФРАГ 2)», сумма скобок = дельта */
        e.g.marine.thirst = 30u;
        e.g.marine.thirstFrac = 0u;
        wah_curse_src_reset(&e.g);
        wah_curse_add_thirst_src(&e.g, 5, WAH_CURSE_SRC_BREACH);
        wah_curse_add_thirst_src(&e.g, 2, WAH_CURSE_SRC_FRAG);
        emu_curse_summary_line(&e, 0, sbuf, sizeof(sbuf));
        t_check(&t, strcmp(sbuf, "ЖАЖДА +7 (ПРОРЫВ 5, ФРАГ 2)") == 0,
                "W: формат без знака у положительных, сумма скобок = дельта");
        /* T-0117: Ярость не уменьшается — отрицательный вклад игнорируется */
        e.g.marine.rage = 20u;
        e.g.marine.rageFrac = 0u;
        wah_curse_src_reset(&e.g);
        wah_curse_add_rage_src(&e.g, -4, WAH_CURSE_SRC_VICTORY);
        t_check(&t, e.g.marine.rage == 20u, "W: T-0117 — RG не уменьшается");
        emu_curse_summary_line(&e, 1, sbuf, sizeof(sbuf));
        t_check(&t, strcmp(sbuf, "ЯРОСТЬ +0") == 0,
                "W: T-0117 — нулевой вклад RG без скобок");
    }
    WAH_PRINTF("selftest: W TH/RG causes=ok\n");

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
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&t, SDLK_SPACE); /* экран миссии радара */
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
            "B: вылазка стартовала");
    t_check(&t, e.g.radar.duration_ms == 120000u, "B: длительность 2 мин = 120000 мс");
    t_check(&t, e.g.radar.beam_period_ms == 6500u && WAH_RADAR_BEAM_MS == 6500u,
            "B: T-0149 луч — период 6.5 с");
    t_check(&t, e.g.radar.fade_ms == WAH_RADAR_FADE_MS && WAH_RADAR_FADE_MS == 1300u,
            "B: T-0133 затухание блипов 1.3 с (было 1.8)");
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
    t_frames(&t, 60, 0); /* T-0149: шаг 1918 мс → 60 кадров ~2000 мс */
    t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].ring == 0u &&
                  e.g.radar.blips[0].micro == 1u,
            "B: микро-шаг 1/4 кольца (1)");
    t_frames(&t, 60, 0);
    t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].ring == 0u &&
                  e.g.radar.blips[0].micro == 2u,
            "B: микро-шаг 1/4 кольца (2)");
    t_check(&t, e.g.radar.blips[0].lit_age_ms > e.g.radar.fade_ms &&
                  e.g.radar.blips[0].lit_age_ms <
                      wah_radar_blip_lit_ms(&e.g.radar, &e.g.radar.blips[0]) &&
                  wah_radar_visible_count(&e.g) == 1u,
            "B: T-0079c — блип горит дольше 1.8 с, пока идёт к внутреннему кольцу");
    t_frames(&t, 115, 0); /* T-0149: 4×1918 = 7672 мс; 2000+2000+3833 */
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
        t_frames(&t, 1, 0); /* снимок блипов до выстрела — для крестика T-0079a */
        radar_aim(&e, 0);   /* T-0104: луч на блип + полный магазин */
        t_tap(&t, SDLK_SPACE);
        t_frames(&t, 1, 0); /* emu_update после убийства ставит крестик */
        t_check(&t, e.g.radar.kills == (uint16_t)(kills_before + 1u), "B: крит убил одиночку");
        t_check(&t, e.mark_next > 0 && e.mark_until_ms[(e.mark_next - 1) & 7] != 0u,
                "A: T-0079a — крестик убитой цели поставлен (2.5 с)");
        /* T-0079c: «выдох» после зачистки — волна не спавнится сразу */
        e.g.radar.breath_done = 0u;
        e.g.radar.next_spawn_ms = e.g.radar.elapsed_ms;
        t_frames(&t, 1, 0);
        t_check(&t, e.g.radar.blip_count == 0u && e.g.radar.breath_done == 1u,
                "B: T-0079c — выдох после зачистки (спавн отложен 2.5 с)");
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
        radar_aim(&e, 0); /* T-0104: луч на стаю */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].active == 1u && e.g.radar.blips[0].hp < 50u,
                "B: обычное попадание ранило стаю");
        t_check(&t, e.g.radar.kills == kills_before, "B: стая ещё жива");
        t_check(&t, strstr(e.flash_text, "ПОПАДАНИЕ") != NULL, "B: вспышка ПОПАДАНИЕ");
    }

    /* T-0149 (владелец 29.12): без цели в луче — выстрел в пустоту: −1 патрон,
     * +heat, missed++, +0.5 TH / +1 RG; вспышка ПРОМАХ */
    clear_radar_blips(&e.g);
    e.g.radar.auspex_ms = 0u;
    radar_aim(&e, -1); /* T-0104: полный магазин */
    {
        uint16_t heat_before = e.g.radar.heat;
        uint16_t ammo_before = e.g.radar.ammo;
        uint16_t missed_before = e.g.radar.missed;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.ammo == (uint16_t)(ammo_before - 1u) &&
                        e.g.radar.missed == (uint16_t)(missed_before + 1u),
                "B: T-0149 — без цели в луче выстрел в пустоту: −1 патрон, missed++");
        t_check(&t, e.g.radar.heat > heat_before || e.g.radar.jammed,
                "B: T-0149 — выстрел в пустоту греет ствол");
        t_check(&t, strstr(e.flash_text, "ПРОМАХ") != NULL, "B: T-0149 вспышка ПРОМАХ");
    }

    /* Клин: доводим нагрев до 100 стрельбой по цели в луче (T-0124) */
    {
        int guard = 0;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 10000u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        while (!e.g.radar.jammed && guard++ < 40) {
            radar_aim(&e, 0); /* луч на цель + полный магазин перед каждым выстрелом */
            e.g.radar.blips[0].lit = 1u;
            e.g.radar.blips[0].lit_age_ms = 0u;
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
        t_check(&t, e.g.state == ST_RESULT && e.g.report.valid == 1u,
                "B: T-0101 [B] на ИТОГАХ ЗАЧИСТКИ ничего не делает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN && e.g.report.valid == 0u,
                "B: T-0101 [C] ДАЛЬШЕ — итоги эвакуации закрыты");
    }

    /* T-0132 «УСКОРЕНИЕ ×5»: вылазка 2 мин НЕ ускоряется (120000 мс), XP ×5 */
    game_set_time_scale(&e.g, 5u, e.epoch);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE); /* T-0058: [B]-скип заставки «ВЫСАДКА» */
    t_check(&t, e.g.state == ST_SORTIE, "B: вторая вылазка (X5)");
    t_check(&t, e.g.radar.duration_ms == 120000u,
            "B: T-0132 — вылазка 2 мин = 120000 мс (радар ×1, не 2 с)");
    e.g.radar.duration_ms = e.g.radar.elapsed_ms + 200u; /* T-0132: не ждать 2 мин */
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
        t_check(&t, e.g.state == ST_RESULT, "B: T-0101 [B] на ИТОГАХ ЗАЧИСТКИ игнорируется");
        t_tap(&t, SDLK_RIGHT);
        if (e.rankup_active) {
            t_tap(&t, SDLK_RIGHT); /* T-0079b/T-0101: окно «НОВЫЙ РАНГ» -> [C] ПРИНЯТЬ СЛУЖБУ */
        }
        t_check(&t, e.g.state == ST_MAIN, "B: T-0101 [C] — итоги -> ST_MAIN");
    }
    WAH_PRINTF("selftest: B radar crit/miss/jam/clear/evac/sortie=ok\n");

    /* ==== C. Патруль 1 ч + оффлайн-симуляция ==== */
    emu_init(&e, seed + 2u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "C: MAIN");
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE); /* список ВЫСАДКИ */
    t_sortie_pick_mode(&t, 2); /* T-0125: ПОИСКОВАЯ МИССИЯ (пункт 3) */
    t_check(&t, e.sortie_screen == 1 && e.sortie_mode == 1,
            "C: экран патрулей — ПОИСКОВАЯ МИССИЯ");
    t_check(&t, e.sortie_cursor == 1, "C: выбор патруля 1 ч (индекс 1 после зачистки)");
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
        t_frames(&t, 1, 0); /* T-0079d: карточка дозор-события перед сводкой */
        t_check(&t, e.card_active == 1 &&
                      (e.card_event == 1 || e.card_event == 3),
                "C: T-0079d — событие Эвакуации (засада/брат в беде) по 1 ч");
        t_shot(&t, "event_card_patrol");
        t_tap(&t, SDLK_SPACE); /* выбор → строка итога */
        t_tap(&t, SDLK_SPACE); /* [B] ДАЛЕЕ → карточка закрыта */
        t_check(&t, e.card_active == 0, "C: карточка события закрыта");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_RESULT, "C: T-0101 [B] на итогах поисковой игнорируется");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN, "C: T-0101 [C] — патруль итоги -> ST_MAIN");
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
    /* T-0059: свечи-алтарь только у «МОЛИТВА» (селектор 3/7); фон сверяется
     * с ассетом T-0066 по участку без UI. */
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 0 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — на 1 РЕМОНТ свечей нет (обе зоны чисты)");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_FORGE),
            "D: T-0066 — 1 РЕМОНТ рисует фон кузни (bg_forge)");
    t_check(&t, fb_count_col(&e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                             EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                             EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1,
                             SELFTEST_CLUSTER_FLAME) == 0,
            "D: T-0059 — без свечей нет пламени в зоне группы");
    t_shot(&t, "t0059_ritual_other");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 1 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — на 2 АПОТЕКАРИОН свечей нет (обе зоны чисты)");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_APOTHECARY),
            "D: T-0066 — 2 АПОТЕКАРИОН рисует фон апотекариона");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 2 && candles_cluster_pixels(&e) == 0 &&
                  candle_single_pixels(&e) == 0,
            "D: T-0059 — на 3 КРАСНАЯ ЧАША свечей нет (обе зоны чисты)");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_CHALICE),
            "D: T-0066 — 3 КРАСНАЯ ЧАША рисует фон чаши");
    t_tap(&t, SDLK_RIGHT);
    emu_render(&e);
    t_check(&t, e.ritual_cursor == 3 && candles_cluster_pixels(&e) > 0 &&
                  candle_single_pixels(&e) > 0,
            "D: T-0059 — на 4 МОЛИТВА свечи видны (группа справа, одиночная слева)");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_CHAPEL),
            "D: T-0066 — 4 МОЛИТВА рисует фон капеллы");
    {
        int ncl = fb_count_col(&e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                               EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                               EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1,
                               SELFTEST_CLUSTER_FLAME);
        int sumy = fb_sum_y_col(&e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                                EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                                EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1,
                                SELFTEST_CLUSTER_FLAME);
        t_check(&t, ncl > 0 && sumy >= 0 && sumy / ncl < EMU_CANDLE_CLUSTER_Y + 16,
                "D: T-0059 — пламя группы (0xF734) в верхних рядах зоны");
    }
    {
        int nsg = fb_count_col(&e, EMU_CANDLE_SINGLE_X - 3, EMU_CANDLE_SINGLE_Y,
                               EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3,
                               EMU_CANDLE_SINGLE_Y + EMU_CANDLE_SINGLE_H - 1,
                               SELFTEST_SINGLE_FLAME);
        int sumy = fb_sum_y_col(&e, EMU_CANDLE_SINGLE_X - 3, EMU_CANDLE_SINGLE_Y,
                                EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3,
                                EMU_CANDLE_SINGLE_Y + EMU_CANDLE_SINGLE_H - 1,
                                SELFTEST_SINGLE_FLAME);
        t_check(&t, nsg > 0 && sumy >= 0 && sumy / nsg < EMU_CANDLE_SINGLE_Y + 18,
                "D: T-0059 — пламя одиночной свечи (0xFC2C) в верхних рядах зоны");
    }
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
    t_check(&t, candles_zone_pixels(&e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                                    EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                                    EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1) == 0 &&
                  candles_zone_pixels(&e, EMU_CANDLE_SINGLE_X - 3, 93,
                                      EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3, 100) == 0,
            "D: T-0059 — в карточке-подменю (Ремонт) свечи не рисуются поверх");
    game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: при ×5 Ремонт мгновенный — таймер проверяем в ×1 */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_quick_kind == 1 && e.g.marine.armor == 20u,
            "D: Ремонт — таймер 60 с пошёл, эффект по завершении");
    t_check(&t, emu_ritual_remaining_ms(&e) > 59000.0 && emu_ritual_remaining_ms(&e) <= 60000.0,
            "D: Ремонт — ОСТАЛОСЬ ~01:00");
    t_check(&t, emu_ritual_active_kind(&e) == 1, "D: активен ритуал #1");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — активный Ремонт (kind=1): свечей нет");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_FORGE),
            "D: T-0066 — активный Ремонт (kind=1): фон кузни");
    t_check(&t, emu_bridge_sprite_state(&e) == 1 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT &&
                  emu_bridge_sprite_index(&e) % WAH_V3_GEN_SPRITE_STATES == 1,
            "D: T-0066 — Ремонт -> спрайт repair (state 1)");
    t_shot(&t, "ritual_active");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_cursor == 0 && e.ritual_card == 0,
            "D: пока идёт таймер — остальные 3 серые/недоступны");
    t_skip_ms(&t, 61000.0); /* T-0141: ×1 — 60 с игры = 60 с реальных */
    t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.armor == 30u &&
                  e.g.progress.requisitionPoints == 89u,
            "D: Ремонт завершён: +10 AR за 11 рекв. (T-0116)");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.ritual_cursor == 1, "D: после таймера выбор снова доступен");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_card == 1 && e.ritual_apoth_hp == 10,
            "D: T-0102 — карточка Апотекариона, выбор HP по умолчанию 10");
    game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер Апотекариона проверяем в ×1 */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.ritual_quick_kind == 2 && e.g.marine.hp == 50u,
            "D: Апотекарион — таймер 60 с (10 HP)");
    t_check(&t, emu_ritual_remaining_ms(&e) > 59000.0 &&
                    emu_ritual_remaining_ms(&e) < 60001.0,
            "D: T-0103 — Апотекарион 10 HP: ОСТАЛОСЬ ~01:00");
    emu_render(&e);
    t_frames(&t, 14, 0); /* T-0141: шторка подэкрана (180 мс) — дать ей доехать до конца */
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) == 0 && candle_single_pixels(&e) == 0,
            "D: T-0059 — активный Апотекарион (kind=2): свечей нет");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_APOTHECARY),
            "D: T-0066 — активный Апотекарион (kind=2): фон апотекариона");
    t_check(&t, emu_bridge_sprite_state(&e) == 6 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT &&
                  emu_bridge_sprite_index(&e) % WAH_V3_GEN_SPRITE_STATES == 6,
            "D: T-0066 — Апотекарион -> спрайт apothecary (state 6)");
    t_shot(&t, "t0066_apothecary_active");
    t_skip_ms(&t, 61000.0); /* T-0141: ×1 — 60 с игры = 60 с реальных */
    game_set_time_scale(&e.g, 1u, e.epoch);
    t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.hp == 60u &&
                  e.g.progress.requisitionPoints == 78u,
            "D: Апотекарион +10 HP за 11 рекв. (T-0116)");
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    /* T-0079d: Чаша — сначала испытание на 3 импульса (полоса и маркер), TH пока 60 */
    t_check(&t, emu_ritual_trial_active(&e) && emu_ritual_trial_kind(&e) == 3 &&
                  e.g.marine.thirst == 60u && e.g.marine.rage == 5u,
            "D: Красная чаша — испытание на 3 импульса, TH пока 60");
    emu_render(&e);
    /* T-0079d: полоса испытания — зона (FG_DIM) и белый маркер в полосе */
    t_check(&t, fb_count_col(&e, EMU_TRIAL_BAR_X, EMU_TRIAL_BAR_Y - 4,
                             EMU_TRIAL_BAR_X + EMU_TRIAL_BAR_W - 1,
                             EMU_TRIAL_BAR_Y + EMU_TRIAL_BAR_H + 3,
                             EMU_COL_WHITE) > 0 &&
                  fb_count_col(&e, EMU_TRIAL_BAR_X, EMU_TRIAL_BAR_Y,
                               EMU_TRIAL_BAR_X + EMU_TRIAL_BAR_W - 1,
                               EMU_TRIAL_BAR_Y + EMU_TRIAL_BAR_H - 1,
                               EMU_COL_FG_DIM) > 0,
            "D: T-0079d — в испытании Чаши нарисованы полоса, зона и маркер");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_CHALICE),
            "D: T-0066 — испытание Чаши: фон чаши");
    t_check(&t, emu_bridge_sprite_state(&e) == 7 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT &&
                  emu_bridge_sprite_index(&e) % WAH_V3_GEN_SPRITE_STATES == 7,
            "D: T-0066 — Красная чаша -> спрайт chalice (state 7)");
    t_shot(&t, "t0066_chalice_active");
    t_shot(&t, "trial_chalice");
    trial_hit_frame(&t);
    t_check(&t, emu_ritual_trial_active(&e) && emu_ritual_trial_hits(&e) == 1,
            "D: испытание Чаши — попадание в зону засчитано (1 из 3)");
    trial_hit_frame(&t);
    trial_hit_frame(&t);
    t_check(&t, !emu_ritual_trial_active(&e) && e.g.marine.thirst == 20u &&
                  e.g.progress.requisitionPoints == 58u && e.g.marine.rage == 5u,
            "D: Красная чаша 3/3 — TH-40, RG без изменений (T-0117), 20 рекв.");
    e.g.marine.thirst = 60u; e.g.marine.rage = 50u;
    t_tap(&t, SDLK_RIGHT);
    t_tap(&t, SDLK_SPACE);
    emu_render(&e);
    t_check(&t, e.ritual_card == 1 &&
                  candles_zone_pixels(&e, EMU_CANDLE_CLUSTER_X, EMU_CANDLE_CLUSTER_Y,
                                      EMU_CANDLE_CLUSTER_X + EMU_CANDLE_CLUSTER_W - 1,
                                      EMU_CANDLE_CLUSTER_Y + EMU_CANDLE_CLUSTER_H - 1) == 0 &&
                  candles_zone_pixels(&e, EMU_CANDLE_SINGLE_X - 3, 93,
                                      EMU_CANDLE_SINGLE_X + EMU_CANDLE_SINGLE_W + 3, 100) == 0,
            "D: T-0059 — карточка Молитвы: свечи не рисуются поверх (зоны пусты)");
    t_shot(&t, "t0059_card");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, emu_ritual_trial_active(&e) && emu_ritual_trial_kind(&e) == 4 &&
                  e.g.marine.activeActionType == WAH_ACTION_NONE,
            "D: Молитва — сначала испытание на 3 импульса, таймер после него");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) > 0 && candle_single_pixels(&e) > 0,
            "D: T-0059 — испытание Молитвы: сцена свечей видна");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_CHAPEL),
            "D: T-0066 — испытание Молитвы: фон капеллы");
    t_check(&t, emu_bridge_sprite_state(&e) == 2 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT &&
                  emu_bridge_sprite_index(&e) % WAH_V3_GEN_SPRITE_STATES == 2,
            "D: T-0066 — Молитва -> спрайт pray (state 2)");
    t_shot(&t, "trial_prayer");
    /* импульс 1 — мимо (не жмём), импульсы 2 и 3 — в зону: 2/3 */
    trial_skip_impulse(&t);
    trial_hit_frame(&t);
    trial_hit_frame(&t);
    trial_wait_end(&t); /* 3-й импульс не нажат — дожидаемся таймаута (2.4 с) */
    t_check(&t, !emu_ritual_trial_active(&e) &&
                  e.g.marine.activeActionType == WAH_ACTION_RITUAL_ART &&
                  e.g.marine.actionParam == 3u && emu_ritual_active_kind(&e) == 4,
            "D: Молитва 2/3 — таймер 6 ч пошёл (T-0119), hits в actionParam");
    t_tap(&t, SDLK_LEFT);
    t_check(&t, e.ritual_cursor == 3 && e.ritual_card == 0,
            "D: Молитва активна — остальные серые/недоступны");
    t_check(&t, emu_ritual_remaining_ms(&e) > 0.0, "D: таймер Молитвы тикает");
    emu_render(&e);
    t_check(&t, candles_cluster_pixels(&e) > 0 && candle_single_pixels(&e) > 0,
            "D: T-0059 — активная Молитва (kind=4): свечи видны и не гаснут");
    t_check(&t, bg_region_only(&e, WAH_V3_GEN_BG_CHAPEL),
            "D: T-0066 — активная Молитва (kind=4): фон капеллы");
    t_check(&t, emu_bridge_sprite_state(&e) == 2 &&
                  emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT &&
                  emu_bridge_sprite_index(&e) % WAH_V3_GEN_SPRITE_STATES == 2,
            "D: T-0066 — Молитва -> спрайт pray (state 2)");
    t_shot(&t, "t0059_pray_active");
    t_shot(&t, "ritual_prayer");
    {
        uint8_t th_before = e.g.marine.thirst;
        uint8_t rg_before = e.g.marine.rage;
        emu_advance_offline(&e, 21600u); /* T-0119: 6 ч — полный таймер Молитвы */
        t_check(&t, e.g.marine.activeActionType == WAH_ACTION_NONE,
                "D: молитва завершилась по таймеру 6 ч");
        t_check(&t, e.g.progress.ritualArtCount == 1u, "D: счётчик молитв = 1");
        t_check(&t, th_before == 60u && e.g.marine.thirst == 0u,
                "D: T-0119 — молитва лечит Жажду в ноль");
        t_check(&t, rg_before == 50u && e.g.marine.rage == 46u,
                "D: T-0119 — молитва 6 ч: RG −5 и +1 за промах испытания");
    }
    t_frames(&t, 1, 0);
    t_shot(&t, "ritual_selector_done");
    WAH_PRINTF("selftest: D ritual 4/4=ok\n");

    /* ==== E. Уровни/ранги, условие Сангвинарной гвардии, Дредноут ==== */
    emu_init(&e, seed + 4u, NULL, 1);
    emu_finish_boot(&e);
    wah_progression_add_xp(&e.g, 250u);
    t_check(&t, e.g.marine.level == 2u && e.g.marine.rank == WAH_RANK_SCOUT,
            "E: T-0097 — 250 XP -> уровень 2 (порог 150), ещё Скаут");
    wah_progression_add_xp(&e.g, 600u); /* 850 */
    t_check(&t, e.g.marine.level == 6u && e.g.marine.rank == WAH_RANK_DEVASTATOR,
            "E: 850 XP -> уровень 6, Опустошитель");
    t_check(&t, e.g.marine.armor == 110u,
            "E: Опустошитель ур.6 — полная шкала AR (100+2·5)");
    wah_progression_add_xp(&e.g, 14200u - 850u);
    t_check(&t, e.g.marine.level == 31u, "E: 14200 XP -> уровень 31");
    t_check(&t, e.g.marine.rank == WAH_RANK_TERMINATOR,
            "E: без реликвий IV тира на 14200 XP остаётся Терминатор");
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
        wah_progression_add_xp(&b.g, 14200u);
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
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&t, SDLK_SPACE);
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
                "E: HP 0 на Терминаторе -> Дредноут Фуриозо");
        t_check(&t, e.g.marine.hp == 220u && e.g.marine.armor == 140u,
                "E: Дредноут получил HP 220 / AR 140");
        t_check(&t, e.g.pendingDeath == 0u, "E: спасение в Дредноута — не смерть");
    }
    e.g.state = ST_MAIN;
    e.page = EMU_PAGE_BRIDGE;
    e.g.marine.activeActionType = WAH_ACTION_NONE;
    e.now_ms = 100.0;
    t_shot(&t, "dreadnought");
    WAH_PRINTF("selftest: E levels/ranks/guard/dreadnought=ok\n");

    /* ==== F. Срыв -> Рота Смерти (без 3 вылазок) -> смерть -> сводка -> Мемориал ==== */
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
        int k;
        snprintf(old_name, sizeof(old_name), "%s", e.g.marine.name);
        while (result != WAH_RAGE_FELL && guard++ < 100) {
            e.g.marine.rage = 100u;
            result = wah_curse_on_rage(&e.g);
        }
        t_check(&t, result == WAH_RAGE_FELL, "F: срыв при RG 100 -> Рота Смерти");
        t_check(&t, e.g.marine.rank == WAH_RANK_DEATH_COMPANY &&
                      e.g.pendingDcScreen == 1u &&
                      e.g.marine.dcSortiesSurvived == 0u,
                "F: Рота Смерти, экран перехода, счётчики 0");
        emu_update(&e, 16.0);
        t_check(&t, e.g.state == ST_DEATH_COMPANY, "F: экран Роты Смерти показан");
        t_shot(&t, "death_company_transition");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_DEATH_COMPANY,
                "F: T-0101 [B] на экране Роты Смерти не закрывает его");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN && e.g.pendingDcScreen == 0u,
                "F: T-0101 [C] — экран Роты Смерти закрыт -> Мостик");
        /* В Роте Смерти: ремонт и Апотекарион доступны, Чаша/Молитва запрещены */
        e.g.marine.level = 5u;
        e.g.marine.hp = 50u;
        e.g.marine.armor = 0u;
        e.g.marine.rage = 100u;
        e.g.progress.requisitionPoints = 100u;
        t_check(&t, game_ritual_repair(&e.g, e.epoch) == 0, "F: ремонт в Роте доступен");
        t_check(&t, game_ritual_apothecary(&e.g, e.epoch) == 0, "F: Апотекарион в Роте доступен");
        t_check(&t, game_ritual_chalice(&e.g, e.epoch) == -1, "F: Чаша в Роте запрещена");
        t_check(&t, game_ritual_art_start(&e.g, e.epoch) == -1, "F: Молитва в Роте запрещена");
        /* Нет лимита 3 вылазок: пережитые вылазки только считаются */
        e.g.marine.hp = 100u;
        for (k = 0; k < 4; k++) {
            wah_progression_dc_survived_sortie(&e.g);
        }
        t_check(&t, e.g.marine.rank == WAH_RANK_DEATH_COMPANY &&
                      e.g.marine.dcSortiesSurvived == 4u && e.g.pendingDeath == 0u,
                "F: 4 вылазки в Роте — боец жив");
        /* Теперь смерть только по HP<=0 во время вылазки (без спасения) */
        e.g.marine.hp = 1u;
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        e.g.state = ST_SORTIE;
        e.page = EMU_PAGE_SORTIE;
        wah_radar_start(&e.g, 2u, e.epoch);
        e.g.marine.activeActionType = WAH_ACTION_SORTIE;
        wah_combat_damage_apply(&e.g, 100u);
        wah_radar_finish(&e.g, 0u, 1u);
        emu_update(&e, 16.0);
        t_check(&t, e.g.state == ST_DEATH, "F: HP=0 в Роте -> ST_DEATH");
        t_check(&t, e.g.pendingDeath == 1u && e.g.deathCause == WAH_DEATH_DEATH_COMPANY,
                "F: причина гибели — Рота Смерти");
        t_check(&t, e.g.memorialCount == (uint8_t)(mem_before + 1u),
                "F: запись в Мемориале");
        t_check(&t, e.g.progress.deadMarinesCount == dead_before + 1u,
                "F: счётчик павших увеличен");
        if (e.g.memorialCount > 0u) {
            const wah_memorial_entry *me = &e.g.memorial[e.g.memorialCount - 1u];
            t_check(&t, strcmp(me->name, old_name) == 0, "F: в Мемориале имя павшего");
            t_check(&t, me->dcSortiesSurvived == 4u, "F: в Мемориале счётчик вылазок Роты");
        }
        t_check(&t, e.g.marine.rank == WAH_RANK_SCOUT && e.g.marine.level == 1u &&
                      e.g.marine.xp == 0u, "F: новый Скаут создан");
        t_shot(&t, "death");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_DEATH, "F: T-0101 [B] на экране ГИБЕЛЬ не работает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_RESULT, "F: ST_DEATH -> ST_RESULT (сводка)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_RESULT, "F: T-0101 [B] на сводке гибели не работает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MEMORIAL, "F: сводка -> ST_MEMORIAL");
        t_shot(&t, "memorial");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_NEW_RECRUIT, "F: Мемориал -> ST_NEW_RECRUIT");
        t_shot(&t, "new_recruit");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN && e.g.newRecruit == 0u &&
                      e.g.pendingDeath == 0u, "F: новый Скаут -> ST_MAIN");
        t_shot(&t, "new_scout_main");
    }
    WAH_PRINTF("selftest: F death-company no-3-limit + screen + death->summary->memorial=ok\n");

    /* ==== F2. Погребение: смерть → экран погребения → сводка → Мостик (не в бой) ==== */
    emu_init(&e, seed + 17u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    (void)wah_relic_unlock(&e.g.progress, 36u); /* Саркофаг Фуриозо: 100% спасение */
    e.g.marine.level = 4u;
    e.g.marine.hp = 1u;
    e.g.marine.rage = 60u;
    e.g.state = ST_SORTIE;
    e.page = EMU_PAGE_SORTIE;
    wah_radar_start(&e.g, 2u, e.epoch);
    e.g.marine.activeActionType = WAH_ACTION_SORTIE;
    wah_combat_damage_apply(&e.g, 100u);
    t_check(&t, e.g.pendingBurial == 1u &&
                  e.g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO,
            "F2: спасение в Дредноут Фуриозо");
    t_check(&t, e.g.marine.hp == 220u && e.g.marine.armor == 140u &&
                  e.g.marine.thirst == 0u && e.g.marine.rage >= 50u,
            "F2: сброс шкал Дредноута");
    t_check(&t, e.g.radar.status != WAH_RADAR_ACTIVE,
            "F2: вылазка завершена при погребении");
    emu_update(&e, 16.0);
    t_check(&t, e.g.state == ST_DEATH, "F2: сначала экран смерти");
    t_shot(&t, "burial_death");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_DEATH, "F2: T-0101 [B] на экране ГИБЕЛЬ не работает");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.g.state == ST_BURIAL, "F2: затем экран погребения");
    t_shot(&t, "burial");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_BURIAL, "F2: T-0101 [B] на погребении не работает");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.g.state == ST_RESULT, "F2: после погребения сводка");
    t_tap(&t, SDLK_RIGHT);
    t_check(&t, e.g.state == ST_MAIN && e.g.pendingBurial == 0u &&
                  e.g.pendingDeath == 0u && e.g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO,
            "F2: итог — Мостик, Дредноут, в бой не вернулись");
    WAH_PRINTF("selftest: F2 burial death->burial->summary->bridge=ok\n");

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
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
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
    t_check(&t, e.g.state == ST_LIST, "S: экран 1 ВЫСАДКИ — список пунктов");
    t_check(&t, e.sortie_screen == 0 && e.sortie_list_cursor == 0,
            "S: T-0125 экран 0 — МИССИИ / ЗАЧИСТКА / ПОИСК");
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_check(&t, e.sortie_list_cursor == 1, "S: T-0125 выбран пункт ЗАЧИСТКА");
    t_tap(&t, SDLK_SPACE); /* экран миссии радара */
    t_check(&t, e.sortie_screen == 1 && e.sortie_cursor == 0,
            "S: экран 2 — ЗАТОПЛЕННЫЕ ТРЮМЫ (2 МИН)");
    t_frames(&t, 10, 0);
    t_check(&t, emu_splash_phase(&e) == 0 && e.g.state == ST_LIST,
            "S: на экране 2 без [B] заставка не стартует");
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
    t_check(&t, e.g.state == ST_LIST, "S: экран 1 перед [B]-скипом");
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&t, SDLK_SPACE);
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
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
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

    /* T-0132: «УСКОРЕНИЕ ×5» не ускоряет заставку (реальные мс) и вылазку (радар ×1) */
    emu_init(&e, seed + 13u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    game_set_time_scale(&e.g, 5u, e.epoch);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
    t_tap(&t, SDLK_SPACE);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, emu_splash_active(&e) && emu_splash_phase(&e) == 1,
            "S: X5 — заставка стартовала");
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
                "S: X5 — авто-переход после заставки, один fsm_start_*");
        t_check(&t, e.splash_start_ms == start0 && elapsed_frames >= 68 &&
                      elapsed_frames <= 72,
                "S: X5 — заставка идёт ~2.3 с реального времени (69-70 кадров)");
        t_check(&t, e.epoch == ep0, "S: X5 — тик ядра за заставку не ускорен");
        t_check(&t, e.g.radar.duration_ms == 120000u,
                "S: T-0132 — вылазка 2 мин = 120000 мс (радар ×1)");
    }

    /* ПАТРУЛЬ: заставка перед fsm_start_patrol, [B]-скип, один запуск */
    emu_init(&e, seed + 15u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    e.page = EMU_PAGE_SORTIE;
    t_tap(&t, SDLK_SPACE);
    t_sortie_pick_mode(&t, 2); /* T-0125: ПОИСКОВАЯ МИССИЯ (пункт 3) */
    t_check(&t, e.sortie_mode == 1, "S: экран патрулей — ПОИСК");
    t_check(&t, e.sortie_cursor == 1, "S: выбран ПАТРУЛЬ 1 Ч (индекс 1)");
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

    /* ==== M. T-0066: новое поколение арта — 72 спрайта, 72 кадра анимации, 12 фонов ==== */
    emu_init(&e, seed + 21u, NULL, 1);
    emu_finish_boot(&e);
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE,
            "M: MAIN на 1/7 МОСТИК");

    t_check(&t, WAH_V3_GEN_SPRITES_COUNT == 72 && WAH_V3_GEN_SPRITE_RANKS == 9 &&
                  WAH_V3_GEN_SPRITE_STATES == 8 && WAH_V3_GEN_ANIM_COUNT == 72 &&
                  WAH_V3_GEN_BG_COUNT == 12,
            "M: генеральный пак — 72 спрайта (9x8), 72 кадра f2, 12 фонов");
    t_check(&t, wah_v3_gen_sprites[0].w == 96 && wah_v3_gen_sprites[0].h == 112 &&
                  wah_v3_gen_anim[0].w == 96 && wah_v3_gen_anim[0].h == 112 &&
                  wah_v3_gen_bg[WAH_V3_GEN_BG_BRIDGE].w == 240 &&
                  wah_v3_gen_bg[WAH_V3_GEN_BG_BRIDGE].h == 240,
            "M: размеры 96x112 (спрайт/кадр) и 240x240 (фон)");
    {
        int i;
        int ok_sprites = 1;
        int ok_anim = 1;
        int ok_bg = 1;
        int ok_bg_opaque = 1;
        int ok_frames_differ = 1;
        for (i = 0; i < WAH_V3_GEN_SPRITES_COUNT; i++) {
            const WahV3GenImage *sp = &wah_v3_gen_sprites[i];
            const WahV3GenImage *an = &wah_v3_gen_anim[i];
            if (sp->w != 96 || sp->h != 112 || sp->pixels == NULL || sp->palette == NULL ||
                sp->bpp != 8 || sp->transparent != 0 || sp->palette_len < 2) {
                ok_sprites = 0;
            }
            if (an->w != 96 || an->h != 112 || an->pixels == NULL ||
                an->palette == NULL || an->bpp != 8 || an->transparent != 0 ||
                an->palette_len < 2) {
                ok_anim = 0;
            }
            if (!img_pixels_differ(sp, an)) {
                ok_frames_differ = 0;
            }
        }
        for (i = 0; i < WAH_V3_GEN_BG_COUNT; i++) {
            const WahV3GenImage *bg = &wah_v3_gen_bg[i];
            if (bg->w != 240 || bg->h != 240 || bg->pixels == NULL ||
                bg->bpp != 16 || bg->palette != NULL || bg->palette_len != 0u ||
                bg->transparent != 0xFFu) {
                ok_bg = 0;
            } else if (img_opaque_pixels(bg) != 240 * 240) {
                ok_bg_opaque = 0;
            }
        }
        t_check(&t, ok_sprites, "M: все 72 спрайта 96x112, пиксели и палитры на месте");
        t_check(&t, ok_anim, "M: все 72 кадра анимации 96x112");
        t_check(&t, ok_bg, "M: все 12 фонов 240x240");
        t_check(&t, ok_bg_opaque, "M: 12 фонов непрозрачные (240x240)");
        t_check(&t, ok_frames_differ,
                "M: 72 кадра f2 отличаются от статичных спрайтов (2-кадровая анимация)");
    }
    {
        int i;
        int j;
        int distinct = 1;
        for (i = 0; i < WAH_V3_GEN_BG_COUNT; i++) {
            for (j = i + 1; j < WAH_V3_GEN_BG_COUNT; j++) {
                if (!img_pixels_differ(&wah_v3_gen_bg[i], &wah_v3_gen_bg[j])) {
                    distinct = 0;
                }
            }
        }
        t_check(&t, distinct, "M: 12 фонов попарно различаются");
    }
    /* T-0066: новые состояния 6 (apothecary) и 7 (chalice) у всех 9 рангов. */
    {
        int r;
        int ok6 = 1;
        int ok7 = 1;
        int ok_distinct = 1;
        for (r = 0; r < WAH_V3_GEN_SPRITE_RANKS; r++) {
            int i6 = r * WAH_V3_GEN_SPRITE_STATES + 6;
            int i7 = r * WAH_V3_GEN_SPRITE_STATES + 7;
            int i0 = r * WAH_V3_GEN_SPRITE_STATES;
            if (i6 >= WAH_V3_GEN_SPRITES_COUNT || i7 >= WAH_V3_GEN_SPRITES_COUNT) {
                ok6 = 0;
                ok7 = 0;
                continue;
            }
            if (wah_v3_gen_sprites[i6].w != 96 || wah_v3_gen_sprites[i6].h != 112 ||
                img_opaque_pixels(&wah_v3_gen_sprites[i6]) == 0 ||
                img_opaque_pixels(&wah_v3_gen_anim[i6]) == 0 ||
                strstr(wah_v3_gen_sprites_names[i6], "apothecary") == NULL ||
                strstr(wah_v3_gen_anim_names[i6], "apothecary") == NULL) {
                ok6 = 0;
            }
            if (wah_v3_gen_sprites[i7].w != 96 || wah_v3_gen_sprites[i7].h != 112 ||
                img_opaque_pixels(&wah_v3_gen_sprites[i7]) == 0 ||
                img_opaque_pixels(&wah_v3_gen_anim[i7]) == 0 ||
                strstr(wah_v3_gen_sprites_names[i7], "chalice") == NULL ||
                strstr(wah_v3_gen_anim_names[i7], "chalice") == NULL) {
                ok7 = 0;
            }
            if (!img_pixels_differ(&wah_v3_gen_sprites[i6], &wah_v3_gen_sprites[i0]) ||
                !img_pixels_differ(&wah_v3_gen_sprites[i7], &wah_v3_gen_sprites[i0]) ||
                !img_pixels_differ(&wah_v3_gen_sprites[i6], &wah_v3_gen_sprites[i7])) {
                ok_distinct = 0;
            }
        }
        t_check(&t, ok6, "M: состояние 6 apothecary есть у всех 9 рангов (спрайт и кадр)");
        t_check(&t, ok7, "M: состояние 7 chalice есть у всех 9 рангов (спрайт и кадр)");
        t_check(&t, ok_distinct,
                "M: состояния 6/7 не пусты и не совпадают с calm/между собой");
    }
    t_check(&t, strcmp(wah_v3_gen_bg_names[WAH_V3_GEN_BG_FORGE], "bg_forge") == 0 &&
                  strcmp(wah_v3_gen_bg_names[WAH_V3_GEN_BG_APOTHECARY], "bg_apothecary") == 0 &&
                  strcmp(wah_v3_gen_bg_names[WAH_V3_GEN_BG_CHALICE], "bg_chalice") == 0 &&
                  strcmp(wah_v3_gen_bg_names[WAH_V3_GEN_BG_CHAPEL], "bg_chapel") == 0,
            "M: имена фонов ритуала — bg_forge/bg_apothecary/bg_chalice/bg_chapel");

    t_check(&t, EMU_ANIM_IDLE_MS == 700 && EMU_ANIM_REPAIR_MS == 250 &&
                  EMU_ANIM_PRAY_MS == 900 && EMU_ANIM_THIRST_MS == 180 &&
                  EMU_ANIM_RAGE_MS == 150 && EMU_ANIM_WOUND_MS == 800,
            "M: периоды кадров 700/250/900/180/150/800 мс");
    t_check(&t, emu_marine_anim_frame(0, 700.0) == 1 &&
                  emu_marine_anim_frame(0, 1400.0) == 0,
            "M: покой — 2 кадра по 700 мс");
    /* T-0066: смена кадра 2-кадровой анимации на Мостике (окно 96x112). */
    {
        static uint16_t snap[96 * 112];
        double keep_ms = e.now_ms;
        int diff_frame;
        int diff_repeat;
        e.now_ms = 0.0;
        emu_render(&e);
        fb_take_snap(&e, 4, 53, snap);
        e.now_ms = 710.0;
        emu_render(&e);
        diff_frame = fb_diff_snap(&e, 4, 53, snap, 0, 112);
        e.now_ms = 1400.0;
        emu_render(&e);
        diff_repeat = fb_diff_snap(&e, 4, 53, snap, 0, 112);
        e.now_ms = keep_ms;
        emu_render(&e);
        t_check(&t, diff_frame > 0,
                "M: T-0066 — 2-кадровая анимация: окно Мостика меняется за 710 мс");
        t_check(&t, diff_repeat == 0,
                "M: T-0066 — кадр 0 анимации повторяется через 1400 мс");
    }

    /* Приоритет состояний. */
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
        t_check(&t, emu_bridge_sprite_state(&e) == 5, "M: ЗДОР < 30% -> ранение");
        e.g.marine.hp = keep_hp;
        e.g.marine.armor = 0u;
        t_check(&t, emu_bridge_sprite_state(&e) == 5, "M: БРОНЯ == 0 -> ранение");
        e.g.marine.armor = keep_ar;
        e.g.marine.thirst = 66u;
        t_check(&t, emu_bridge_sprite_state(&e) == 3, "M: ЖАЖДА > 65 -> жажда");
        e.g.marine.thirst = keep_th;
        e.g.marine.rage = 100u;
        t_check(&t, emu_bridge_sprite_state(&e) == 4, "M: ЯРОСТЬ >= 100 -> ярость");
        e.g.marine.rage = keep_rg;
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        t_check(&t, emu_bridge_sprite_state(&e) == 4 && emu_bridge_sprite_index(&e) < WAH_V3_GEN_SPRITES_COUNT,
                "M: Рота Смерти -> ярость");
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        t_check(&t, emu_bridge_sprite_index(&e) / WAH_V3_GEN_SPRITE_STATES == 7, "M: Фуриозо — ряд 7 нового пака");
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
        t_check(&t, emu_bridge_sprite_index(&e) / WAH_V3_GEN_SPRITE_STATES == 8, "M: Библиарий-дредноут — ряд 8");
        e.g.marine.rank = keep_rank;
    }
    t_shot(&t, "t0066_bridge_calm");
    e.now_ms = 710.0;
    emu_render(&e);
    t_shot(&t, "t0066_bridge_calm_f2");

    /* Скрины страниц меню с новыми фонами. */
    {
        int p;
        static const char *const SHOT_NAMES[EMU_PAGE_COUNT] = {
            "t0066_menu_bridge", "t0066_menu_sortie", "t0066_menu_ritual",
            "t0066_menu_reliquary", "t0066_menu_chronicle", "t0066_menu_cogitator"
        };
        for (p = 0; p < EMU_PAGE_COUNT; p++) {
            e.g.state = ST_MAIN;
            e.page = (EmuPage)p;
            emu_render(&e);
            t_shot(&t, SHOT_NAMES[p]);
        }
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
    }
    WAH_PRINTF("selftest: M T-0066 gen art (72 sprites/anim, 12 bg, 2-frame anim)=ok\n");

    /* ==== N. T-0082: ходьба по карте (tut3, cm1, cmp01) ==== */
    {
        static const char *const MAP_IDS[3] = { "tut3", "cm1", "cmp01" };
        static const int MDX[4] = { 0, 1, 0, -1 };
        static const int MDY[4] = { -1, 0, 1, 0 };
        int mi;

        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        for (mi = 0; mi < 3; mi++) {
            const wah_map_def *def = emu_map_find(MAP_IDS[mi]);
            char nm[64];
            int d0;
            int x;
            int y;
            int k;
            int sx = -1;
            int sy = -1;
            int sdir = 0;
            int wx = -1;
            int wy = -1;
            int wdir = 0;
            int dx = -1;
            int dy = -1;
            int ddir = 0;
            int bx = -1;
            int by = -1;
            int bdir = 0;
            int mx;
            int my;
            int ex;
            int ey;

            t_check(&t, def != NULL, "N: карта вшита в эмулятор");
            if (def == NULL) {
                continue;
            }
            t_check(&t, st_map_start(&e, def) == 1, "N: вход в режим карты");
            /* T-0088: ходьба проверяется без целей/волн — нейтрализуем миссию,
             * иначе [B] на exit/ROOM/объекте ставит плашку-паузу. */
            e.mission.goal = (wah_goal_kind)0;
            e.mission.timer_ms = 1e9;
            t_check(&t, e.map_active == 1 && e.walk.def == def, "N: слой карты активен");
            t_check(&t, e.walk.x == def->marines[0].x && e.walk.y == def->marines[0].y &&
                            e.walk.dir == (def->marines[0].dir & 3u),
                    "N: старт на морпехе 0 (тайл и направление)");
            snprintf(nm, sizeof(nm), "t0082_%s_start", MAP_IDS[mi]);
            t_shot(&t, nm);

            /* Поворот на 90°: [C] вправо, [A] влево, 4 поворота — круг. */
            d0 = (int)e.walk.dir;
            t_tap(&t, SDLK_RIGHT);
            t_check(&t, (int)e.walk.dir == (d0 + 1) % 4, "N: [C] — поворот на 90° вправо");
            snprintf(nm, sizeof(nm), "t0082_%s_turn", MAP_IDS[mi]);
            t_shot(&t, nm);
            t_tap(&t, SDLK_LEFT);
            t_check(&t, (int)e.walk.dir == d0, "N: [A] — поворот на 90° влево");
            t_tap(&t, SDLK_LEFT);
            t_tap(&t, SDLK_LEFT);
            t_tap(&t, SDLK_LEFT);
            t_tap(&t, SDLK_LEFT);
            t_check(&t, (int)e.walk.dir == d0, "N: 4 поворота влево — то же направление");

            /* Геометрия для проб (пол/стена/дверь) — по сетке карты. */
            for (y = 0; y < (int)def->height; y++) {
                for (x = 0; x < (int)def->width; x++) {
                    char c = def->rows[y * def->width + x];
                    if (c == '#' || c == '+') {
                        continue;
                    }
                    for (k = 0; k < 4; k++) {
                        int ax = x + MDX[k];
                        int ay = y + MDY[k];
                        int px2 = x - MDX[k];
                        int py2 = y - MDY[k];
                        char a;
                        if (ax < 0 || ay < 0 || ax >= (int)def->width ||
                            ay >= (int)def->height) {
                            continue;
                        }
                        a = def->rows[ay * def->width + ax];
                        if (sx < 0 && a != '#' && a != '+') {
                            sx = x;
                            sy = y;
                            sdir = k;
                        }
                        if (bx < 0 && a != '#' && a != '+' && px2 >= 0 && py2 >= 0 &&
                            px2 < (int)def->width && py2 < (int)def->height &&
                            def->rows[py2 * def->width + px2] != '#' &&
                            def->rows[py2 * def->width + px2] != '+') {
                            bx = x;
                            by = y;
                            bdir = k;
                        }
                        if (wx < 0 && a == '#') {
                            wx = x;
                            wy = y;
                            wdir = k;
                        }
                        if (dx < 0 && a == '+' &&
                            !wah_mission_exit_zone_hit(def, x, y) &&
                            !wah_mission_exit_zone_hit(def, x + MDX[k], y + MDY[k]) &&
                            x + 2 * MDX[k] >= 0 && y + 2 * MDY[k] >= 0 &&
                            x + 2 * MDX[k] < (int)def->width &&
                            y + 2 * MDY[k] < (int)def->height &&
                            def->rows[(y + 2 * MDY[k]) * def->width + (x + 2 * MDX[k])] == '.') {
                            /* T-0095: за дверью — пол: [B] с двери должен шагать */
                            dx = x;
                            dy = y;
                            ddir = k;
                        }
                    }
                }
            }
            t_check(&t, sx >= 0 && wx >= 0 && dx >= 0 && bx >= 0,
                    "N: на карте есть пол/стена/дверь/тыл для проб");

            /* Шаг вперёд: 0.35 с, во время шага ввод блокирован. */
            selftest_place(&e.walk, sx, sy, sdir);
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.walk.stepping == 1 && e.walk.step_back == 0,
                    "N: [B] — шаг вперёд начат");
            d0 = (int)e.walk.dir;
            t_tap(&t, SDLK_LEFT);
            t_check(&t, (int)e.walk.dir == d0, "N: во время шага поворот блокирован");
            t_frames(&t, 4, 0); /* ~133 мс */
            t_check(&t, e.walk.stepping == 1, "N: шаг ещё идёт на 133 мс");
            snprintf(nm, sizeof(nm), "t0082_%s_step", MAP_IDS[mi]);
            t_shot(&t, nm);
            t_frames(&t, 8, 0); /* ещё ~267 мс, всего ~400 мс */
            t_check(&t, e.walk.stepping == 0, "N: шаг завершён после 0.35 с");
            t_check(&t, (int)e.walk.x == sx + MDX[sdir] && (int)e.walk.y == sy + MDY[sdir],
                    "N: боец сдвинулся на 1 тайл вперёд");

            /* Стена не пропускает. */
            selftest_place(&e.walk, wx, wy, wdir);
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.walk.stepping == 0 && (int)e.walk.x == wx && (int)e.walk.y == wy,
                    "N: стена не пропускает шаг [B]");

            /* T-0100: в миссиях дверей нет — '+' на карте трактуется полом. */
            t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                    "N: T-0100 дверей в миссии нет (door_count=0)");
            selftest_place(&e.walk, dx, dy, ddir);
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.walk.stepping == 1 && e.map_pause == 0,
                    "N: [B] на тайле '+' — шаг (дверь = пол)");
            t_frames(&t, 12, 0);
            t_check(&t, e.walk.stepping == 0 &&
                            (int)e.walk.x == dx + MDX[ddir] &&
                            (int)e.walk.y == dy + MDY[ddir],
                    "N: шаг с тайла '+' завершён");

            /* Долгое [B] — шаг назад, медленнее (550 мс). */
            selftest_place(&e.walk, bx, by, bdir);
            t_hold(&t, SDLK_SPACE, 1100.0);
            t_check(&t, e.walk.stepping == 1 && e.walk.step_back == 1,
                    "N: долгое [B] — шаг назад");
            t_check(&t, e.walk.step_ms > WAH_MAP_STEP_MS, "N: шаг назад медленнее переднего");
            t_frames(&t, 20, 0);
            t_check(&t, e.walk.stepping == 0 && (int)e.walk.x == bx - MDX[bdir] &&
                            (int)e.walk.y == by - MDY[bdir],
                    "N: шаг назад вернул на тайл позади");

            /* Камера: центр на бойце, у краёв карты прижимается. */
            mx = (int)def->width * WAH_MAP_TILE - WAH_MAP_VIEW_PX;
            my = (int)def->height * WAH_MAP_TILE - WAH_MAP_VIEW_PX;
            if (mx < 0) {
                mx = 0;
            }
            if (my < 0) {
                my = 0;
            }
            selftest_place(&e.walk, (int)def->width / 2, (int)def->height / 2, 0);
            ex = ((int)def->width / 2) * WAH_MAP_TILE + WAH_MAP_TILE / 2 - WAH_MAP_VIEW_PX / 2;
            ey = ((int)def->height / 2) * WAH_MAP_TILE + WAH_MAP_TILE / 2 - WAH_MAP_VIEW_PX / 2;
            if (ex < 0) {
                ex = 0;
            }
            if (ex > mx) {
                ex = mx;
            }
            if (ey < 0) {
                ey = 0;
            }
            if (ey > my) {
                ey = my;
            }
            t_check(&t, e.walk.cam_x == ex && e.walk.cam_y == ey,
                    "N: камера центрирована на бойце");
            selftest_place(&e.walk, 1, 1, 0);
            t_check(&t, e.walk.cam_x == 0 && e.walk.cam_y == 0,
                    "N: камера прижата к левому верхнему краю");
            selftest_place(&e.walk, (int)def->width - 2, (int)def->height - 2, 0);
            t_check(&t, e.walk.cam_x == mx && e.walk.cam_y == my,
                    "N: камера прижата к правому нижнему краю");
            snprintf(nm, sizeof(nm), "t0082_%s_corner", MAP_IDS[mi]);
            t_shot(&t, nm);

            /* Долгое [A] — выход из карты. */
            t_hold(&t, SDLK_LEFT, 1100.0);
            t_check(&t, e.map_active == 0, "N: долгое [A] — выход из карты");
            e.g.state = ST_MAIN;
            e.page = EMU_PAGE_BRIDGE;
            e.g.marine.lastUpdateEpoch = e.epoch;
            (void)emu_save(&e);
        }
        WAH_PRINTF("selftest: N T-0082 map walk (3 maps: turn/step/wall/door/camera)=ok\n");
    }

    /* ==== O. T-0083: волны и цели миссий на картах (T-0088: номера 1/2/4) ==== */
    {
        static const char *const MAP_IDS[3] = { "tut3", "cm1", "cmp01" };
        static const double DELAY_S[3] = { 30.0, 7.0, 145.0 };
        static const int MISS_NO[3] = { 1, 2, 3 }; /* T-0141: cmp01 — миссия 3 */
        static const wah_goal_kind GOAL[3] = { WAH_GOAL_EXIT, WAH_GOAL_SEAL_EXIT,
                                               WAH_GOAL_OBJECT_EXIT };
        static const char T2_ROWS[] = "########"
                                      "#..!...#"
                                      "#......#"
                                      "########";
        static const wah_map_def T2_DEF = {
            "seal2", 8u, 4u, T2_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            2u, { { 1u, 2u, 0u }, { 2u, 2u, 0u } },
            1u, { { 6u, 1u, 2u, 2u, WAH_MAP_ZONE_EXIT } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int mi;
        int i;

        for (mi = 0; mi < 3; mi++) {
            const wah_map_def *def = emu_map_find(MAP_IDS[mi]);
            int ex = -1;
            int ey = -1;
            char nm[64];

            t_check(&t, def != NULL, "O: карта вшита");
            if (def == NULL) {
                continue;
            }
            e.g.progress.missionsDone = 0u;
            t_check(&t, st_map_start(&e, def) == 1, "O: вход в карту");
            t_check(&t, e.mission.mission_no == (uint8_t)MISS_NO[mi] &&
                            e.mission.goal == GOAL[mi],
                    "O: сценарий миссии по карте");
            t_check(&t, e.mission.timer_total_ms == DELAY_S[mi] * 1000.0,
                    "O: таймер волны (30 с / wave.delay карты)");
            t_check(&t, wah_mission_walk_allowed(&e.mission) == 1,
                    "O: в IDLE ходить можно");
            for (i = 0; i < (int)def->zone_count; i++) {
                if (def->zones[i].kind == WAH_MAP_ZONE_EXIT) {
                    ex = (int)def->zones[i].x;
                    ey = (int)def->zones[i].y;
                    break;
                }
            }
            t_check(&t, ex >= 0 && ey >= 0, "O: на карте есть exit-зона");

            if (MISS_NO[mi] == 1) {
                /* Цель 1: дойти до exit-зоны -> missionsDone бит 1. */
                selftest_place(&e.walk, ex, ey, 0);
                t_frames(&t, 2, 0);
                t_check(&t, e.mission.mission_done == 1, "O: миссия 1 — выход по exit-зоне");
                t_check(&t, (e.g.progress.missionsDone & 0x01u) != 0u,
                        "O: missionsDone — бит миссии 1");
                t_check(&t, wah_mission_walk_allowed(&e.mission) == 0,
                        "O: после выполнения миссии ходьба закрыта");
                snprintf(nm, sizeof(nm), "t0083_%s_done", MAP_IDS[mi]);
                t_shot(&t, nm);
            } else if (MISS_NO[mi] == 2) {
                /* T-0088: миссия 2 (cm1) — улей в ROOM-зоне (нет '!'-тайла), потом выход. */
                int rzx = -1;
                int rzy = -1;
                t_check(&t, e.mission.seal_uses_rooms == 1u,
                        "O: cm1 без '!'-тайла — улей в ROOM-зоне");
                t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                        "O: миссия 2 — выход закрыт до печати");
                for (i = 0; i < (int)def->zone_count; i++) {
                    if (def->zones[i].kind == WAH_MAP_ZONE_ROOM &&
                        def->zones[i].w > 0u && def->zones[i].h > 0u) {
                        rzx = (int)def->zones[i].x;
                        rzy = (int)def->zones[i].y;
                        break;
                    }
                }
                t_check(&t, rzx >= 0 && rzy >= 0, "O: на cm1 есть кампанийная ROOM-зона");
                selftest_place(&e.walk, rzx, rzy, 0);
                t_tap(&t, SDLK_SPACE);
                t_check(&t, e.mission.sealed == 1 &&
                                e.map_pause == 1 &&
                                e.map_pause_kind == EMU_PLAQUE_HIVE,
                        "O: миссия 2 — [B] в ROOM-зоне, плашка УЛЕЙ ЗАПЕЧАТАН");
                t_shot(&t, "t0088_cm1_hive");
                t_plaque_c(&t); /* T-0101: [B] ПРОДОЛЖИТЬ после 300 мс */
                t_check(&t, e.map_pause == 0 &&
                                wah_mission_exit_open(&e.mission) == 1,
                        "O: миссия 2 — улей запечатан, выход открыт");
                selftest_place(&e.walk, ex, ey, 0);
                t_frames(&t, 2, 0);
                t_check(&t, e.mission.mission_done == 1, "O: миссия 2 — печать и выход");
                t_check(&t, (e.g.progress.missionsDone & 0x02u) != 0u,
                        "O: missionsDone — бит миссии 2");
            } else {
                /* Цель 4: взять реликвию objects[0], потом выход. */
                int ox = (int)def->objects[0].x;
                int oy = (int)def->objects[0].y;
                t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                        "O: выход закрыт до реликвии");
                selftest_place(&e.walk, ox, oy, 0);
                t_tap(&t, SDLK_SPACE);
                t_check(&t, e.mission.object_taken == 1, "O: [B] на объекте — реликвия взята");
                t_check(&t, e.map_pause == 1 &&
                                strcmp(e.map_pause_title, EMU_PLAQUE_T_RELIC) == 0,
                        "O: реликвия — плашка «ВЫ НАШЛИ РЕЛИКВИЮ» (T-0087)");
                snprintf(nm, sizeof(nm), "t0083_%s_relic", MAP_IDS[mi]);
                t_shot(&t, nm);
                t_plaque_c(&t); /* T-0087/T-0101: [B] ПРОДОЛЖИТЬ после 300 мс */
                selftest_place(&e.walk, ex, ey, 0);
                t_frames(&t, 2, 0);
                t_check(&t, e.mission.mission_done == 1, "O: миссия 4 — реликвия и выход");
                t_check(&t, (e.g.progress.missionsDone & 0x04u) != 0u,
                        "O: missionsDone — бит миссии 3 (бит = номер-1)");
            }
            /* Сброс карты перед следующей. */
            e.mission.mission_done = 1u; /* не даём таймеру волны стартовать на выходе */
            emu_map_stop(&e);
            e.g.state = ST_MAIN;
            e.page = EMU_PAGE_BRIDGE;
        }

        /* Цель 2 (улей '!') — на синтетической карте с '!'-тайлом. */
        {
            wah_mission m2;
            t_check(&t, wah_mission_init(&m2, &T2_DEF, 2, 3u) == 1, "O: миссия 2 init");
            t_check(&t, wah_mission_exit_open(&m2) == 0, "O: миссия 2 — выход закрыт до печати");
            t_check(&t, wah_mission_interact(&m2, 3, 1) == 1, "O: миссия 2 — [B] в '!'-тайле");
            t_check(&t, m2.sealed == 1 && wah_mission_exit_open(&m2) == 1,
                    "O: миссия 2 — улей запечатан, выход открыт");
            wah_mission_update(&m2, 100.0, 6, 1);
            t_check(&t, m2.mission_done == 1, "O: миссия 2 — после печати выход завершает");
        }

        /* Волна: таймер -> SPAWN (1.2 с) -> блок ходьбы -> зачистка -> выдох 2.5 с. */
        {
            const wah_map_def *def = emu_map_find("cm1");
            int dir0;

            /* T-0102: первая волна — через 12 с и гарантированно не пустая
             * (сид подбирать не нужно). */
            e.g.progress.missionsDone = 0u;
            t_check(&t, st_map_start(&e, def) == 1, "O: вход в cm1 для волны");
            t_check(&t, wah_mission_init(&e.mission, def, 3, 12345u) == 1,
                    "O: волна cm1 init");
            e.mission.alarm = WAH_ALARM_MAX; /* T-0140: волна по шкале ТРЕВОГА */
            t_frames(&t, 2, 0);
            /* T-0107: старт волны — плашка «КСЕНОСЫ АТАКУЮТ» и пауза до [C]. */
            t_check(&t, e.mission.waves_started >= 1u,
                    "O: первая волна по шкале ТРЕВОГА (100) — волна началась");
            t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_WAVE,
                    "O: T-0107 плашка старта волны и пауза");
            t_check(&t, e.map_pause_title != NULL &&
                            strcmp(e.map_pause_title, EMU_PLAQUE_T_WAVE_FIRST) == 0,
                    "O: T-0107 заголовок «КСЕНОСЫ АТАКУЮТ»");
            t_check(&t, e.mission.phase == WAH_WAVE_SPAWN && e.mission.wave_spawned == 0u,
                    "O: T-0107 волна на паузе — спавна нет");
            t_check(&t, e.mission.wave_empty == 0 && e.mission.wave_total >= 1u &&
                            e.mission.wave_total <= WAH_MAP_MAX_ALIENS,
                    "O: первая волна не пустая, 1..N генокрадов (N = миссия 3)");
            t_shot(&t, "t0107_wave_plaque");
            t_plaque_c(&t); /* [C] ПРОДОЛЖИТЬ */
            t_check(&t, e.map_pause == 0, "O: T-0107 [C] снимает плашку волны");
            t_frames(&t, 80, 0); /* ~2.7 с — спавн пошёл */
            t_check(&t, e.mission.phase == WAH_WAVE_SPAWN || e.mission.phase == WAH_WAVE_HUNT,
                    "O: волна идёт после [C]");
            t_check(&t, e.mission.wave_spawned >= 1u, "O: первый генокрад заспавнен");
            t_check(&t, e.mission.mobs[0].x < def->width && e.mission.mobs[0].y < def->height,
                    "O: спавн в тайле карты");
            dir0 = (int)e.walk.dir;
            t_tap(&t, SDLK_RIGHT);
            t_check(&t, (int)e.walk.dir == dir0, "O: во время волны поворот блокирован");
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.walk.stepping == 0, "O: во время волны шаг блокирован");
            t_shot(&t, "t0083_cm1_wave");
            t_frames(&t, 37, 0); /* ~1.23 с — второй спавн */
            if (e.mission.wave_total > 1u) {
                t_check(&t, e.mission.wave_spawned >= 2u, "O: спавн по одному раз в 1.2 с");
            }
            /* Добиваем волну до конца спавна и чистим. */
            {
                int guard = 0;
                while (e.mission.wave_spawned < e.mission.wave_total &&
                       guard++ < 400) {
                    t_frames(&t, 1, 0);
                }
            }
            for (i = 0; i < (int)e.mission.mob_count; i++) {
                if (e.mission.mobs[i].alive) {
                    (void)wah_mission_kill_mob_at(&e.mission, e.mission.mobs[i].x,
                                                  e.mission.mobs[i].y);
                }
            }
            t_check(&t, e.mission.wave_alive == 0, "O: все генокрады волны убиты");
            t_frames(&t, 1, 0);
            t_check(&t, e.mission.phase == WAH_WAVE_CLEAR ||
                            e.mission.phase == WAH_WAVE_BREATHE,
                    "O: зачистка -> CLEAR/выдох");
            t_frames(&t, 80, 0); /* 2.67 с > 2.5 с */
            t_check(&t, e.mission.phase == WAH_WAVE_IDLE, "O: выдох 2.5 с -> IDLE");
            t_check(&t, e.mission.waves_cleared == 1u, "O: волна закрыта (waves_cleared=1)");
            t_check(&t, wah_mission_walk_allowed(&e.mission) == 1, "O: после выдоха ходить можно");
            emu_map_stop(&e);
            e.g.state = ST_MAIN;
            e.page = EMU_PAGE_BRIDGE;
        }
        (void)emu_save(&e);
        WAH_PRINTF("selftest: O T-0083 waves/goals (timer/spawn/block/clear/breathe/goals 1-4)=ok\n");
    }

    /* ==== P. T-0084+T-0100: бой на карте (дальность 4, 1.1 с, heat, BFS, ближний бой, крит) ==== */
    {
        static const char B4_ROWS[] =
            "##############"
            "#....+.......#"
            "#....#.......#"
            "#....#.......#"
            "#............#"
            "#............#"
            "##############";
        static const wah_map_def B4_DEF = {
            "b4", 14u, 7u, B4_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int k;
        int before;
        uint32_t shots0;
        int wdmg = (int)wah_combat_weapon(wah_marine_base_rank(&e.g.marine))->damage;

        e.g.progress.missionsDone = 0u;
        t_check(&t, st_map_start(&e, &B4_DEF) == 1, "P: вход в карту боя");
        t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                "P: T-0100 дверь в миссии отключена ('+' = пол)");

        /* T-0115: автоогонь: ближайший в LOS и радиусе 3, раз в 1.1 с, heat растёт. */
        bt_put(&e, 0, 4, 1); /* dx=3 — предел радиуса (T-0115) */
        e.battle.hp[0] = 500u;
        for (k = 0; k < 31; k++) {
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.shots == 0, "P: без [B] выстрелов нет (автобоя нет)");
        t_check(&t, wah_battle_aim_active(&e.battle) == 1u,
                "P: цель в прицеле — ползунок активен");
        for (k = 0; k < 4; k++) { /* 35 кадров = 1.17 с */
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P: [B] по ИДЕАЛУ — выстрел");
        t_check(&t, e.battle.shots == 1, "P: [B] — один выстрел");
        t_check(&t, e.battle.crits == 1u, "P: ИДЕАЛ — крит");
        t_check(&t, e.battle.hp[0] == (uint16_t)(500 - wdmg * 3 / 2),
                "P: ИДЕАЛ x1.5");
        t_check(&t, e.battle.heat > 5.0 && e.battle.heat <= 14.0,
                "P: heat растёт от выстрела");
        t_shot(&t, "t0084_manual_aim");
        for (k = 0; k < 29; k++) { /* 64 кадра = 2.13 с */
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.shots == 1, "P: без [B] автобоя нет — выстрел один");
        for (k = 0; k < 3; k++) { /* 67 кадров = 2.23 с */
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_HIT) == 1, "P: второй [B] — попадание");
        t_check(&t, e.battle.shots == 2, "P: [B] — второй выстрел");
        t_check(&t, e.battle.crits == 1u, "P: попадание без крита");
        t_check(&t, e.battle.hp[0] == (uint16_t)(500 - wdmg * 3 / 2 - wdmg),
                "P: попадание x1");
        t_check(&t, t_fire(&t, WAH_AIM_GRAZE) == 1, "P: третий [B] — зацеп");
        t_check(&t, e.battle.hp[0] ==
                        (uint16_t)(500 - wdmg * 3 / 2 - wdmg - wdmg / 2),
                "P: зацеп x0.5");
        t_check(&t, t_fire(&t, WAH_AIM_MISS) == 1, "P: четвёртый [B] — промах учтён");
        t_check(&t, e.battle.hp[0] ==
                        (uint16_t)(500 - wdmg * 3 / 2 - wdmg - wdmg / 2),
                "P: промах — урона нет");

        /* Heat 100 -> ПЕРЕГРЕВ 6 с, затем heat 0 (T-0100: heat за выстрел, пассив 8/с). */
        e.battle.hp[0] = 2000u;
        e.battle.heat = 99.0;
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P: [B] на heat 99 — выстрел");
        t_check(&t, e.battle.overheats == 1u, "P: heat 100 -> ПЕРЕГРЕВ");
        t_check(&t, e.battle.heat == 100.0, "P: heat на 100");
        t_check(&t, e.battle.overheat_ms > 0.0, "P: блокировка ПЕРЕГРЕВА пошла");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 0, "P: в ПЕРЕГРЕВЕ [B] молчит");
        t_shot(&t, "t0084_overheat");
        shots0 = e.battle.shots;
        for (k = 0; k < 170; k++) { /* ~5.67 с < 6 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
        }
        t_check(&t, e.battle.shots == shots0, "P: во время ПЕРЕГРЕВА выстрелов нет");
        for (k = 0; k < 20; k++) { /* ещё 0.67 с — всего > 6 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
        }
        t_check(&t, e.battle.overheat_ms == 0.0 && e.battle.heat == 0.0,
                "P: 6 с ПЕРЕГРЕВА -> heat 0");
        for (k = 0; k < 45; k++) { /* 1.5 с > 1.1 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P: после ПЕРЕГРЕВА [B] снова бьёт");
        t_check(&t, e.battle.shots > shots0, "P: после ПЕРЕГРЕВА выстрел прошёл");

        /* Рычаг 1: [A] в волне — «ОХЛАДИТЬ» (20/с), автоогонь молчит. */
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.battle.cooling == 1u, "P: [A] — ОХЛАДИТЬ вкл");
        e.battle.heat = 50.0;
        shots0 = e.battle.shots;
        t_frames(&t, 30, 0); /* 1 с */
        t_check(&t, e.battle.heat > 28.0 && e.battle.heat < 32.0,
                "P: ОХЛАДИТЬ 20/с");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 0, "P: в ОХЛАДИТЬ [B] молчит");
        t_check(&t, e.battle.shots == shots0, "P: в ОХЛАДИТЬ выстрелов нет");
        t_shot(&t, "t0084_cooling");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.battle.cooling == 0u, "P: [A] — автоогонь вкл");

        /* Пассивное охлаждение 8/с (врага нет — цель снята). */
        e.mission.mobs[0].alive = 0u;
        e.mission.wave_alive = 0u;
        e.battle.heat = 50.0;
        t_frames(&t, 30, 0); /* 1 с */
        t_check(&t, e.battle.heat > 39.0 && e.battle.heat < 45.0,
                "P: пассивное охлаждение 8/с");
        t_frames(&t, 90, 0); /* 3 с: CLEAR -> выдох 2.5 с -> IDLE */
        t_check(&t, e.mission.phase == WAH_WAVE_IDLE, "P: зачистка -> выдох -> IDLE");

        /* Ближний бой: окно 0.4 с, [B] — удар, иначе 8..12 в AR/HP; добой -> CLEAR. */
        t_check(&t, st_map_start(&e, &B4_DEF) == 1, "P: перезаход в карту боя");
        bt_put(&e, 0, 2, 1); /* соседний тайл */
        before = (int)e.g.marine.armor + (int)e.g.marine.hp;
        for (k = 0; k < 60 && e.battle.parry_active == 0u; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u, "P: удар раз в 1.4 с (T-0113) — окно [B] открылось");
        t_check(&t, e.battle.shots == 0, "P: пока рядом враг — автоогонь молчит");
        t_shot(&t, "t0084_parry");
        t_frames(&t, 16, 0); /* 0.53 с < окна 0.8 с (T-0113) */
        t_check(&t, e.battle.parry_active == 1u && e.battle.mob_hits == 0u,
                "P: окно 0.8 с ещё открыто");
        t_frames(&t, 12, 0); /* всего 0.93 с > окна 0.8 с */
        t_check(&t, e.battle.parry_active == 0u, "P: окно 0.8 с закрылось");
        t_check(&t, e.battle.mob_hits == 1u, "P: удар генокрада прошёл");
        t_check(&t, e.battle.dmg_taken >= WAH_BATTLE_MELEE_DMG_MIN &&
                        e.battle.dmg_taken <= WAH_BATTLE_MELEE_DMG_MAX,
                "P: урон 8..12");
        t_check(&t, before - ((int)e.g.marine.armor + (int)e.g.marine.hp) > 0,
                "P: урон ушёл в AR/HP");
        for (k = 0; k < 60 && e.battle.parry_active == 0u; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u, "P: второй замах через 1.4 с");
        t_tap(&t, SDLK_SPACE); /* [B] в окно */
        t_check(&t, e.battle.parries == 1u, "P: [B] в окно 0.8 с — парирование");
        t_check(&t, e.battle.melee_hits == 1u, "P: ответный удар ближнего боя");
        t_check(&t, e.battle.hp[0] == (uint16_t)(WAH_BATTLE_MOB_HP - wdmg),
                "P: урон генокраду от оружия");
        t_check(&t, e.battle.mob_hits == 1u, "P: удар генокрада отменён");
        for (k = 0; k < 60 && e.battle.parry_active == 0u; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u, "P: третий замах");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.battle.parries == 2u && e.battle.kills == 1u,
                "P: добой — генокрад убит");
        t_check(&t, e.mission.mobs[0].alive == 0u && e.mission.wave_alive == 0u,
                "P: волна закрыта");
        t_check(&t, e.mission.phase == WAH_WAVE_CLEAR, "P: зачистка -> CLEAR");
        t_frames(&t, 90, 0); /* 3 с: выдох 2.5 с -> IDLE */
        t_check(&t, e.mission.phase == WAH_WAVE_IDLE, "P: CLEAR -> выдох -> IDLE");

        /* T-0100: LOS — стена режет выстрел; цель вошла в видимость — крит 0.3 с.
         * Боец (4,3); стена (5,3); цель за стеной (7,3) не обстреливается. */
        t_check(&t, st_map_start(&e, &B4_DEF) == 1, "P: перезаход (крит)");
        selftest_place(&e.walk, 4, 3, 0);
        bt_put(&e, 0, 7, 3);
        e.battle.hp[0] = 100u;
        for (k = 0; k < 45; k++) {
            e.mission.mobs[0].x = 7u;
            e.mission.mobs[0].y = 3u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.shots == 0, "P: стена режет LOS — выстрелов нет");
        t_check(&t, wah_battle_aim_active(&e.battle) == 0u,
                "P: за стеной цели в прицеле нет — ползунка нет");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 0, "P: [B] без цели — выстрела нет");
        /* Цель в открытом коридоре сверху (4,1): LOS чист, d=2, спереди. */
        e.mission.mobs[0].x = 4u;
        e.mission.mobs[0].y = 1u;
        e.battle.vis[0] = 0u;
        e.battle.vis_ms[0] = 0.0;
        e.battle.step_ms[0] = 0.0;
        for (k = 0; k < 40 && wah_battle_aim_active(&e.battle) == 0; k++) {
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, wah_battle_aim_active(&e.battle) == 1u,
                "P: LOS чист — цель в прицеле");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P: LOS чист — [B] выстрел");
        t_check(&t, e.battle.shots == 1, "P: LOS чист — один выстрел");
        t_check(&t, e.battle.crits == 1u, "P: ИДЕАЛ — крит");
        t_check(&t, e.battle.hp[0] == (uint16_t)(100 - wdmg * 3 / 2),
                "P: ИДЕАЛ x1.5");
        t_shot(&t, "t0084_crit");

        /* BFS-движение: генокрад шагает по волне расстояний (1 тайл / 0.45 с). */
        t_check(&t, st_map_start(&e, &B4_DEF) == 1, "P: перезаход (BFS)");
        bt_put(&e, 0, 9, 1);
        t_tap(&t, SDLK_LEFT); /* ОХЛАДИТЬ: без выстрелов, моб идёт */
        t_frames(&t, 30, 0); /* 1 с: 2 шага */
        t_check(&t, e.mission.mobs[0].x == 7u && e.mission.mobs[0].y == 1u,
                "P: BFS-шаг 1 тайл / 0.45 с");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, e.map_active == 0, "P: выход из карты боя");
        WAH_PRINTF("selftest: P T-0084+T-0100 map battle (range3/1.1s/heat/BFS/melee/crit/LOS)=ok\n");
    }

    /* ==== P2. T-0084+T-0100: бой на реальных картах cm1 и cmp01 (дверей нет) ==== */
    {
        const wah_map_def *def = emu_map_find("cm1");
        const wah_weapon *wp = wah_combat_weapon(wah_marine_base_rank(&e.g.marine));
        int k;
        double wheat = (double)wp->heat;

        /* --- cm1: вход, дверей нет, автоогонь 1.1 с, heat, попадание --- */
        e.g.progress.missionsDone = 0u;
        t_check(&t, def != NULL, "P2: карта cm1 найдена");
        t_check(&t, st_map_start(&e, def) == 1, "P2: вход в cm1");
        t_check(&t, e.walk.x == 2u && e.walk.y == 14u, "P2: cm1 старт (2,14)");
        t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                "P2: cm1 дверей нет ('+' = пол)");
        t_check(&t, wah_walk_passable(&e.walk, 5, 14) == 1 &&
                        wah_walk_door_at(&e.walk, 5, 14) == -1,
                "P2: cm1 тайл '+' (5,14) проходим как пол");
        bt_put(&e, 0, 4, 14); /* d=2, в радиусе 4, '+' на пути — пол */
        e.battle.hp[0] = 500u;
        for (k = 0; k < 31; k++) { /* ~1.03 с */
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 14u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.shots == 0, "P2: cm1 до [B] выстрела нет");
        t_check(&t, wah_battle_aim_active(&e.battle) == 1u,
                "P2: cm1 цель в прицеле — ползунок");
        for (k = 0; k < 4; k++) { /* 35 кадров = 1.17 с */
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 14u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P2: cm1 [B] — выстрел");
        t_check(&t, e.battle.shots == 1, "P2: cm1 один выстрел");
        t_check(&t, e.battle.heat > wheat - 2.0 && e.battle.heat <= wheat + 0.5,
                "P2: cm1 heat растёт от выстрела");
        t_check(&t, e.battle.hp[0] < 500u, "P2: cm1 попадание в генокрада");
        t_shot(&t, "t0084_real_cm1");

        /* --- cm1: дальность 4 — цель на d>4 (6,13 -> d2=17) не обстреливается --- */
        bt_put(&e, 0, 6, 13);
        e.battle.hp[0] = 500u;
        for (k = 0; k < 40; k++) { /* 1.33 с > 1.1 с */
            e.mission.mobs[0].x = 6u;
            e.mission.mobs[0].y = 13u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, wah_battle_aim_active(&e.battle) == 0u &&
                        t_fire(&t, WAH_AIM_IDEAL) == 0,
                "P2: cm1 цель дальше радиуса — в прицеле её нет");
        t_check(&t, e.battle.shots == 1, "P2: cm1 дальняя цель — выстрелов нет");

        /* --- cm1: BFS-шаг по реальной геометрии (1 тайл / 0.45 с) --- */
        t_check(&t, st_map_start(&e, def) == 1, "P2: перезаход в cm1 (BFS)");
        bt_put(&e, 0, 4, 14);
        e.battle.hp[0] = 500u;
        t_tap(&t, SDLK_LEFT); /* ОХЛАДИТЬ: без выстрелов, моб идёт */
        t_frames(&t, 30, 0);  /* 1 с: 2 шага */
        t_check(&t, e.mission.mobs[0].x == 3u && e.mission.mobs[0].y == 14u,
                "P2: cm1 BFS-шаг 4,14 -> 3,14 за 1 с");
        t_check(&t, e.battle.doors_broken == 0u && e.walk.door_count == 0u,
                "P2: cm1 логика дверей не вызывается");

        /* --- cmp01: автоогонь 1.1 с, heat; цель в коридоре (8,13) --- */
        def = emu_map_find("cmp01");
        t_check(&t, def != NULL, "P2: карта cmp01 найдена");
        e.g.progress.missionsDone = 0u;
        t_check(&t, st_map_start(&e, def) == 1, "P2: вход в cmp01");
        t_check(&t, e.walk.x == 6u && e.walk.y == 13u, "P2: cmp01 старт (6,13)");
        t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                "P2: cmp01 дверей нет ('+' = пол)");
        bt_put(&e, 0, 8, 13);
        e.battle.hp[0] = 500u;
        for (k = 0; k < 31; k++) { /* ~1.03 с */
            e.mission.mobs[0].x = 8u;
            e.mission.mobs[0].y = 13u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.shots == 0, "P2: cmp01 до [B] выстрела нет");
        t_check(&t, wah_battle_aim_active(&e.battle) == 1u,
                "P2: cmp01 цель в прицеле — ползунок");
        for (k = 0; k < 4; k++) {
            e.mission.mobs[0].x = 8u;
            e.mission.mobs[0].y = 13u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "P2: cmp01 [B] — выстрел");
        t_check(&t, e.battle.shots == 1, "P2: cmp01 один выстрел");
        t_check(&t, e.battle.heat > wheat - 2.0 && e.battle.heat <= wheat + 0.5,
                "P2: cmp01 heat растёт от выстрела");
        t_check(&t, e.battle.hp[0] < 500u, "P2: cmp01 попадание в генокрада");
        t_shot(&t, "t0084_real_cmp01");

        /* --- cmp01: BFS-шаг по реальной геометрии --- */
        t_check(&t, st_map_start(&e, def) == 1, "P2: перезаход в cmp01 (BFS)");
        bt_put(&e, 0, 8, 13);
        e.battle.hp[0] = 500u;
        t_tap(&t, SDLK_LEFT);
        t_frames(&t, 30, 0); /* 1 с: 2 шага */
        t_check(&t, e.mission.mobs[0].x == 7u && e.mission.mobs[0].y == 13u,
                "P2: cmp01 BFS-шаг 8,13 -> 7,13 за 1 с");

        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, e.map_active == 0, "P2: выход из карты боя (реальные карты)");
        WAH_PRINTF("selftest: P2 T-0084+T-0100 map battle on real maps "
                   "(cm1/cmp01 autofire/range/BFS/no-doors)=ok\n");
    }

    /* ==== Q. T-0087: плашки взаимодействия на карте (пауза) ==== */
    {
        static const char Q_ROWS[] =
            "############"
            "#.+....!...#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def Q_DEF = {
            "q87", 12u, 5u, Q_ROWS,
            1u, { { 1u, 2u, 1u } },
            0u, { { 0u, 0u, 0u } },
            3u, { { 1u, 3u, 0x0400u }, { 3u, 3u, 0x0600u }, { 5u, 3u, 0x0400u } },
            1u, { { 9u, 3u, 2u, 1u, WAH_MAP_ZONE_EXIT } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        uint32_t pl0;
        double timer0;
        double heat0;
        int dir0;

        /* Тексты плашек — дословно из TZ_V6 §T-0087. */
        t_check(&t, strcmp(EMU_PLAQUE_HINT_CONTINUE, "[C] ПРОДОЛЖИТЬ") == 0,
                "Q: T-0102 кнопка плашки [C] ПРОДОЛЖИТЬ");
        t_check(&t, strcmp(EMU_PLAQUE_T_DOOR_OPEN, "ГЕРМОДВЕРЬ ОТКРЫТА") == 0 &&
                        strcmp(EMU_PLAQUE_T_DOOR_CLOSED, "ГЕРМОДВЕРЬ ЗАКРЫТА") == 0 &&
                        strcmp(EMU_PLAQUE_HINT_OPEN, "[C] ОТКРЫТЬ") == 0,
                "Q: тексты гермодвери (T-0102: [C] ОТКРЫТЬ)");
        t_check(&t, strcmp(EMU_PLAQUE_T_RELIC, "ВЫ НАШЛИ РЕЛИКВИЮ") == 0 &&
                        strcmp(EMU_PLAQUE_T_BROTHER, "ПРОПАВШИЙ БРАТ НАЙДЕН") == 0 &&
                        strcmp(EMU_PLAQUE_T_MARKERS, "СЛЕДЫ ЭКСПЕДИЦИИ НАЙДЕНЫ") == 0 &&
                        strcmp(EMU_PLAQUE_T_HIVE, "УЛЕЙ ЗАПЕЧАТАН") == 0,
                "Q: тексты реликвии/брата/маркеров/улья");
        t_check(&t, strcmp(EMU_PLAQUE_T_EXIT, "ЭВАКУАЦИОННАЯ ДВЕРЬ") == 0 &&
                        strcmp(EMU_PLAQUE_T_EXIT_CLOSED,
                               "ВЫХОД ЗАКРЫТ: ЦЕЛЬ НЕ ВЫПОЛНЕНА") == 0 &&
                        strcmp(EMU_PLAQUE_T_DONE, "МИССИЯ ВЫПОЛНЕНА") == 0,
                "Q: тексты эвакдвери и выполнения миссии");

        /* T-0100: в миссиях дверей нет — '+' в Q_DEF (2,1) грузится полом. */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: вход в карту плашек");
        t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                "Q: T-0100 дверь на карте миссии отключена");
        selftest_place(&e.walk, 1, 1, 1); /* смотрим на '+' (2,1) */
        pl0 = e.map_plaques;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.walk.stepping == 1 && e.map_pause == 0,
                "Q: [B] на '+' — шаг без плашки");
        t_frames(&t, 12, 0);
        t_check(&t, (int)e.walk.x == 2 && (int)e.walk.y == 1,
                "Q: боец в тайле '+' (пол)");
        t_check(&t, e.map_plaques == pl0, "Q: '+' не плодит плашку");

        /* Пауза реальная (плашка «УЛЕЙ ЗАПЕЧАТАН»): таймер волны, генокрад,
         * heat и ввод ходьбы стоят. */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (пауза)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 2, 5u) == 1,
                "Q: миссия 2 init (пауза)");
        selftest_place(&e.walk, 7, 1, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.sealed == 1 && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_HIVE,
                "Q: [B] на улье — плашка УЛЕЙ ЗАПЕЧАТАН и пауза");
        pl0 = e.map_plaques;
        e.mission.timer_ms = 20000.0;
        e.mission.phase = WAH_WAVE_IDLE;
        e.battle.heat = 40.0;
        e.battle.cooling = 1u;          /* «ОХЛАДИТЬ»: heat падает, автоогонь молчит */
        bt_put(&e, 0, 8, 3);            /* генокрад в 5 тайлах */
        e.mission.phase = WAH_WAVE_IDLE;
        e.battle.hp[0] = 500u;
        timer0 = e.mission.timer_ms;
        heat0 = e.battle.heat;
        dir0 = (int)e.walk.dir;
        t_tap(&t, SDLK_LEFT); /* [A] — не поворот и не снятие плашки */
        t_check(&t, (int)e.walk.dir == dir0 && e.map_pause == 1,
                "Q: на паузе [A] заблокирован, плашка держится");
        t_frames(&t, 30, 0); /* 1 с */
        t_check(&t, e.mission.timer_ms == timer0, "Q: таймер волны на паузе стоит");
        t_check(&t, e.mission.phase == WAH_WAVE_IDLE, "Q: фаза волны на паузе не меняется");
        t_check(&t, e.mission.mobs[0].x == 8u && e.mission.mobs[0].y == 3u,
                "Q: генокрад на паузе стоит");
        t_check(&t, e.battle.heat == heat0, "Q: heat на паузе не падает");
        t_check(&t, e.battle.shots == 0u, "Q: автоогонь на паузе молчит");
        t_check(&t, e.walk.stepping == 0, "Q: шаг на паузе не идёт");
        t_shot(&t, "t0087_pause");

        /* T-0102: [B] на плашке не работает (в бою [B] — рычаг 2),
         * [C] ПРОДОЛЖИТЬ снимает паузу — игра идёт дальше. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1, "Q: T-0102 [B] плашку УЛЕЙ не снимает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_pause == 0, "Q: [C] ПРОДОЛЖИТЬ снимает паузу");
        t_check(&t, e.map_plaques == pl0, "Q: [C] на плашке не плодит новую");
        t_frames(&t, 15, 0); /* 0.5 с */
        t_check(&t, e.mission.timer_ms < timer0, "Q: после [C] таймер волны снова тикает");
        t_check(&t, e.battle.heat < heat0, "Q: после [C] heat снова падает");
        e.mission.mobs[0].alive = 0u;
        e.mission.wave_alive = 0u;
        e.mission.mob_count = 0u;
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.timer_ms = 20000.0;

        /* Улей: [B] на '!' — плашка «УЛЕЙ ЗАПЕЧАТАН» и пауза. */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (улей)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 2, 5u) == 1, "Q: миссия 2 init");
        selftest_place(&e.walk, 7, 1, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.sealed == 1 && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_HIVE &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_HIVE) == 0,
                "Q: улей запечатан — плашка УЛЕЙ ЗАПЕЧАТАН");
        t_shot(&t, "t0087_hive");
        t_frames(&t, 10, 0);
        t_check(&t, e.mission.timer_ms > 0.0 && e.map_pause == 1, "Q: пауза после улья держится");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1, "Q: T-0102 [B] после улья плашку не снимает");
        t_plaque_c(&t);
        t_check(&t, e.map_pause == 0, "Q: [C] ПРОДОЛЖИТЬ после улья");

        /* Маркеры: «СЛЕДЫ ЭКСПЕДИЦИИ НАЙДЕНЫ» и «ПРОПАВШИЙ БРАТ НАЙДЕН» (subtype 0x0600). */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (маркеры)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 4, 7u) == 1,
                "Q: миссия 4 init (T-0141: маркеры — миссия 4)");
        selftest_place(&e.walk, 1, 3, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.markers_taken == 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_MARKERS &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_MARKERS) == 0,
                "Q: маркер — плашка СЛЕДЫ ЭКСПЕДИЦИИ НАЙДЕНЫ");
        t_shot(&t, "t0087_markers");
        t_plaque_c(&t); /* T-0101: 300 мс анти-спама [B] + [B] ПРОДОЛЖИТЬ */
        t_check(&t, e.map_pause == 0, "Q: [B] ПРОДОЛЖИТЬ после маркера");
        selftest_place(&e.walk, 3, 3, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.markers_taken == 2u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_BROTHER &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_BROTHER) == 0,
                "Q: пропавший брат (0x0600) — плашка ПРОПАВШИЙ БРАТ НАЙДЕН");
        t_shot(&t, "t0087_brother");
        t_plaque_c(&t);

        /* Реликвия: «ВЫ НАШЛИ РЕЛИКВИЮ». */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (реликвия)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 3, 11u) == 1,
                "Q: миссия 3 init (T-0141: реликвия — миссия 3)");
        selftest_place(&e.walk, 1, 3, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.object_taken == 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_RELIC &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_RELIC) == 0,
                "Q: реликвия — плашка ВЫ НАШЛИ РЕЛИКВИЮ");
        t_shot(&t, "t0087_relic");
        t_plaque_c(&t);
        t_check(&t, e.map_pause == 0, "Q: [B] ПРОДОЛЖИТЬ после реликвии");

        /* Эвакдверь с невыполненной целью: «ЭВАКУАЦИОННАЯ ДВЕРЬ» + «ВЫХОД ЗАКРЫТ: ЦЕЛЬ НЕ ВЫПОЛНЕНА». */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (эвакдверь)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 3, 13u) == 1, "Q: миссия 3 init (выход)");
        pl0 = e.map_plaques;
        selftest_place(&e.walk, 9, 3, 0);
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.mission_done == 0u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_EXIT_LOCKED &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_EXIT) == 0 &&
                        e.map_pause_sub != NULL &&
                        strcmp(e.map_pause_sub, EMU_PLAQUE_T_EXIT_CLOSED) == 0,
                "Q: exit-зона без цели — плашка ЭВАКУАЦИОННАЯ ДВЕРЬ / ВЫХОД ЗАКРЫТ");
        t_check(&t, e.map_plaques == pl0 + 1u, "Q: эвакдверь — одна плашка");
        t_shot(&t, "t0087_exit_locked");
        t_plaque_c(&t);
        t_check(&t, e.map_pause == 0, "Q: [B] ПРОДОЛЖИТЬ на эвакдвери");
        t_frames(&t, 30, 0); /* стоим в exit-зоне с закрытой целью */
        t_check(&t, e.map_pause == 0 && e.map_plaques == pl0 + 1u &&
                        e.mission.mission_done == 0u,
                "Q: стояние в exit-зоне не повторяет плашку");

        /* Вход в exit после выполнения цели: «МИССИЯ ВЫПОЛНЕНА» + пауза. */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (миссия 1)");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 1, 17u) == 1, "Q: миссия 1 init");
        e.g.progress.missionsDone = 0u;
        selftest_place(&e.walk, 9, 3, 0);
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.mission_done == 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_MISSION_DONE &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_DONE) == 0,
                "Q: вход в exit по цели — плашка МИССИЯ ВЫПОЛНЕНА");
        t_check(&t, (e.g.progress.missionsDone & 0x01u) != 0u &&
                        wah_mission_walk_allowed(&e.mission) == 0,
                "Q: missionsDone и ходьба закрыта как в T-0083");
        /* T-0101: спам [B] сразу после появления плашки — плашка держится. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_MISSION_DONE &&
                        e.map_results == 0 && e.mission.mission_done == 1u,
                "Q: T-0101 спам [B] (<300 мс) плашку МИССИЯ ВЫПОЛНЕНА не снимает");
        timer0 = e.mission.timer_ms;
        t_frames(&t, 10, 0);
        t_check(&t, e.mission.timer_ms == timer0, "Q: на плашке МИССИЯ ВЫПОЛНЕНА таймер стоит");
        t_shot(&t, "t0087_mission_done");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_results == 0,
                "Q: T-0102 [B] на МИССИЯ ВЫПОЛНЕНА не работает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_pause == 0 && e.map_results == 1 &&
                        e.mission.mission_done == 1u,
                "Q: T-0102 [C] после МИССИЯ ВЫПОЛНЕНА → экран итогов миссии");
        t_check(&t, e.map_res_ok == 1 && e.map_res_mission == 1 &&
                        e.map_res_req > 0 && e.map_res_xp > 0 &&
                        e.map_res_hp == e.g.marine.hp &&
                        strcmp(e.map_res_map, "q87") == 0,
                "Q: T-0101 итоги done: ВЫПОЛНЕНА, миссия 1/q87, рекв/XP/HP сняты");
        t_shot(&t, "t0101_results_done");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_results == 1 && e.map_active == 1,
                "Q: T-0101 [B] на экране итогов миссии не работает");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.map_results == 1, "Q: T-0101 [A] на экране итогов не работает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_results == 0 && e.map_active == 0 &&
                        e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE &&
                        e.sortie_screen == 2 && e.mission_cursor == 0,
                "Q: T-0125 [C] ДАЛЬШЕ — итоги миссии → ВЫСАДКА → МИССИИ (миссия 1)");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* T-0101: [B] зажата ДО появления плашки (таймер истёк посреди нажатия) —
         * её отпускание плашку не снимает, нужно новое нажатие. */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (удержание [B])");
        t_check(&t, wah_mission_init(&e.mission, &Q_DEF, 1, 19u) == 1,
                "Q: миссия 1 init (удержание [B])");
        e.g.marine.hp = 80u;
        e.mission.time_left_ms = 60.0;
        t_push_key(SDLK_SPACE, 1);
        t_pump(&t); /* [B] нажат и УДЕРЖИВАЕТСЯ */
        {
            int guard = 0;
            while (!e.mission.failed && guard++ < 40) {
                t_pump(&t);
                emu_update(&e, t.dt);
                t.frames++;
            }
        }
        t_check(&t, e.mission.failed == 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_TIME_UP,
                "Q: T-0101 провал по таймеру при зажатой [B] — плашка ВРЕМЯ ВЫШЛО");
        t_push_key(SDLK_SPACE, 0);
        t_pump(&t); /* отпустили зажатую [B] вскоре после появления плашки */
        t_check(&t, e.map_pause == 1 && e.map_results == 0,
                "Q: T-0101 отпускание ЗАЖАТОЙ [B] плашку не снимает");
        t_plaque_c(&t);
        {
            int qcap = (int)wah_max_hp(&e.g.progress, &e.g.marine) *
                       WAH_MISSION_FAIL_HP_MAX_PCT / 100;
            if (qcap > 80) {
                qcap = 80;
            }
            t_check(&t, e.map_results == 1 && e.map_res_ok == 0 &&
                            e.map_res_hp == (uint16_t)qcap,
                    "Q: T-0101/T-0109 новое нажатие [B] после 300 мс — итоги (ПРОВАЛ, HP=min(80,20% max))");
        }
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_active == 0 && e.g.state == ST_LIST &&
                        e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2,
                "Q: T-0125 [C] ДАЛЬШЕ — выход на ВЫСАДКА → МИССИИ");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* Волна/перегрев — без паузы и без плашки (TZ: плашки только для взаимодействий). */
        t_check(&t, st_map_start(&e, &Q_DEF) == 1, "Q: перезаход (волна без паузы)");
        bt_put(&e, 0, 10, 1);
        e.battle.hp[0] = 500u;
        pl0 = e.map_plaques;
        t_frames(&t, 10, 0);
        t_check(&t, e.map_pause == 0 && e.map_plaques == pl0,
                "Q: волна/heat идут без паузы и плашки");

        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Q T-0087 map plaques/pause (door/relic/brother/markers/hive/exit/done)=ok\n");
    }

    /* ==== R. T-0089: СБОР — готовые наборы (переделка T-0085b) ==== */
    {
        static const char R_ROWS[] =
            "############"
            "#..........#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def R_DEF = {
            "r85", 12u, 5u, R_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } }, /* zones: x,y,w,h,kind */
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int i;
        uint32_t epoch0;
        uint16_t hp0;
        uint16_t base_hp;
        uint16_t base_ar;

        emu_map_stop(&e);
        emu_loadout_close(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        memset(e.g.progress.relicsUnlocked, 0, sizeof(e.g.progress.relicsUnlocked));
        t_check(&t, wah_relic_unlock(&e.g.progress, 11) == 1 &&
                        wah_relic_unlock(&e.g.progress, 31) == 1 &&
                        wah_relic_unlock(&e.g.progress, 39) == 1,
                "R: реликвии 11/31/39 выданы");
        e.g.marine.rank = WAH_RANK_SCOUT;
        e.g.marine.hp = wah_max_hp(&e.g.progress, &e.g.marine);
        e.g.marine.armor = wah_max_armor(&e.g.progress, &e.g.marine);
        base_hp = e.g.marine.hp;
        base_ar = e.g.marine.armor;

        /* Скаут: 2 набора — дробовик+нож / болт-пистолет+нож. */
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР открыт");
        t_check(&t, e.loadout_active == 1 && e.loadout_def == &R_DEF,
                "R: экран СБОР активен");
        t_check(&t, wah_loadout_kit_count(WAH_RANK_SCOUT) == 2 &&
                        e.loadout.kit == 0,
                "R: Скаут — 2 набора, выбран набор 0");
        t_check(&t, e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_SHOTGUN &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_KNIFE &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE,
                "R: Скаут — набор 1: дробовик + нож");
        t_check(&t, e.loadout.rank == WAH_RANK_SCOUT &&
                        wah_loadout_hands_ok(&e.loadout) == 1,
                "R: правило рук на наборе 1");
        t_check(&t, e.loadout.relic == 39, "R: активная реликвия — старший тир (39)");
        epoch0 = e.epoch;
        hp0 = e.g.marine.hp;
        t_frames(&t, 30, 0);
        t_check(&t, e.epoch == epoch0 && e.g.marine.hp == hp0,
                "R: на СБОРе игровое время и ядро стоят");
        t_shot(&t, "t0089_scout_kit1");

        /* Курсор [C] — набор 2; [B] выбирает набор (а не крутит пул). */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.loadout_row == 1, "R: [C] — курсор на наборе 2");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 1 &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_W_BOLT_PISTOL &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_KNIFE &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE,
                "R: Скаут — набор 2: болт-пистолет + нож");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_scout_kit2");

        /* Реликвия: курсор 2, [B] цикл 39 -> НЕТ -> 11 -> 31. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.loadout_row == 2, "R: курсор на реликвии");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == -1, "R: цикл реликвий — НЕТ");
        t_shot(&t, "t0089_relic_none");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == 11, "R: цикл реликвий — 11 (охладитель)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == 31, "R: цикл реликвий — 31 (Данте)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_relic");

        /* Набор 2 + реликвия 31 доходят до боя: пистолет 20/1/6/8, +20% урон/HP/AR. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.loadout_row == 3, "R: курсор на [B] В БОЙ");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.battle.use_loadout == 1 &&
                        e.battle.w_damage == 20 && e.battle.w_burst == 1 &&
                        e.battle.w_range == WAH_BATTLE_RANGE_TILES &&
                        e.battle.w_heat == 8 &&
                        e.battle.relic_damage_pct == 0,
                "R: набор 2 + реликвия 31 дошли до боя (пистолет 20/1/4/8; T-0121 — без баффа урона)");
        t_check(&t, e.battle.w_melee_damage == 18 &&
                        e.battle.w_melee_delay_ms == 300.0,
                "R: нож набора 2 в бою — 18 / 300 мс");
        t_check(&t, e.map_buff_hp == (uint16_t)(base_hp * 20u / 100u) &&
                        e.g.marine.hp == (uint16_t)(base_hp + e.map_buff_hp),
                "R: реликвия 31 добавила +20% HP на карте");
        t_check(&t, e.map_buff_ar == (uint16_t)(base_ar * 20u / 100u) &&
                        e.g.marine.armor == (uint16_t)(base_ar + e.map_buff_ar),
                "R: реликвия 31 добавила +20% AR на карте");
        emu_map_stop(&e);
        t_check(&t, e.g.marine.hp == base_hp && e.g.marine.armor == base_ar,
                "R: после карты HP/AR возвращены к базе");

        /* Тактик: набор 1 болтер+меч / набор 2 штурмболтер+меч; выбор меняет бой. */
        e.g.marine.rank = WAH_RANK_TACTICAL;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР Тактика");
        t_check(&t, e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_CHAINSWORD,
                "R: Тактик — набор 1: болтер + цепной меч");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 1 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_CHAINSWORD,
                "R: Тактик — набор 2: штурмболтер + цепной меч");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_tactical_kit2");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.loadout_row == 3, "R: Тактик — курсор на [B] В БОЙ");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.battle.w_damage == 18 &&
                        e.battle.w_burst == 2 &&
                        e.battle.w_range == WAH_BATTLE_RANGE_TILES &&
                        e.battle.w_heat == 5 && e.battle.w_melee_damage == 24 &&
                        e.battle.w_melee_delay_ms == 350.0,
                "R: штурмболтер набора 2 — очередь 2 (18/2/4/5), меч 24/350 в бою");
        emu_map_stop(&e);

        /* Терминатор: набор 1 штурмболтер+кулак / набор 2 штурм-пушка (двуруч.). */
        e.g.marine.rank = WAH_RANK_TERMINATOR;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР Терминатора");
        t_check(&t, e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_POWER_FIST &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE,
                "R: Терминатор — набор 1: штурмболтер + силовой кулак");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 1 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_LOADOUT_NONE &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE &&
                        wah_loadout_hands_ok(&e.loadout) == 1,
                "R: Терминатор — набор 2: штурм-пушка (двуруч.), вторая рука пуста");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_terminator");

        /* Сержант: набор 2 — гром. молот + щит (двуруч.), слоты пусты. */
        emu_loadout_close(&e);
        e.g.marine.rank = WAH_RANK_SERGEANT;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР Сержанта");
        t_check(&t, e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_POWER_SWORD,
                "R: Сержант — набор 1: штурмболтер + силовой меч");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 1 &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_THUNDER_HAMMER &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE &&
                        wah_loadout_hands_ok(&e.loadout) == 1,
                "R: Сержант — набор 2: гром. молот + щит освобождает слоты");

        /* Гвардия: один набор (глефа); второй пуст. */
        emu_loadout_close(&e);
        e.g.marine.rank = WAH_RANK_SANGUINARY_GUARD;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР Гвардии");
        t_check(&t, wah_loadout_kit_count(WAH_RANK_SANGUINARY_GUARD) == 1 &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_ENCARMINE_GLAIVE &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE,
                "R: Гвардия — один набор: глефа Энкармин");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 0 &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_ENCARMINE_GLAIVE,
                "R: Гвардия — второй набор недоступен, выбор не меняется");

        /* Дредноут: один набор фикс — штурм-пушка + кулак. */
        emu_loadout_close(&e);
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР Дредноута");
        t_check(&t, wah_loadout_kit_count(WAH_RANK_DREADNOUGHT_FURIOSO) == 1 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_POWER_FIST &&
                        e.loadout.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE,
                "R: Дредноут — набор 1: штурм-пушка + кулак (фикс)");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 0 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON,
                "R: Дредноут — выбор не меняется, второй набор недоступен");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_dreadnought");

        /* Рота Смерти: 2 набора; бафф/дебафф строкой; бой с набором 2 (DC x1.5). */
        emu_loadout_close(&e);
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1 &&
                        e.loadout.rank == WAH_RANK_DEATH_COMPANY,
                "R: СБОР Роты Смерти");
        t_check(&t, wah_loadout_kit_count(WAH_RANK_DEATH_COMPANY) == 2 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_CHAINSWORD,
                "R: Рота Смерти — набор 1: болтер + цепной меч");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_dc_kit1");
        t_check(&t, candles_zone_pixels(&e, 4, 191, 235, 211) > 50,
                "R90: бафф Роты Смерти — строкой под рамкой эффекта, до кнопки");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.kit == 1 &&
                        e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER &&
                        e.loadout.w[WAH_LSLOT_MELEE] == WAH_W_POWER_SWORD,
                "R: Рота Смерти — набор 2: штурмболтер + силовой меч");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0089_dc_kit2");
        for (i = 0; i < 2; i++) {
            t_tap(&t, SDLK_RIGHT);
        }
        t_check(&t, e.loadout_row == 3, "R: Рота Смерти — курсор на [B] В БОЙ");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout_active == 0 && e.map_active == 1,
                "R: [B] В БОЙ запускает карту");
        t_check(&t, e.battle.use_loadout == 1 && e.battle.dc_dmg_x15 == 1 &&
                        e.battle.w_damage == 18 && e.battle.w_burst == 2 &&
                        e.battle.w_melee_damage == 30 &&
                        e.battle.w_melee_delay_ms == 400.0 &&
                        e.battle.relic_heat_pct == -50,
                "R: сбор Роты Смерти (набор 2) дошёл до боя (DC, реликвия 39)");
        bt_put(&e, 0, 4, 1);
        e.battle.hp[0] = 500u;
        e.battle.mob_seen = 1u;
        e.battle.vis_ms[0] = 400.0;
        for (i = 0; i < 40 && wah_battle_aim_active(&e.battle) == 0; i++) {
            e.mission.mobs[0].x = 4u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "R: Рота Смерти [B] — выстрел");
        t_check(&t, e.battle.shots == 1 && e.battle.heat == 2.0,
                "R: Рота Смерти — 1-й ИДЕАЛ, нагрев 5->2 (реликвия -50%)");
        t_frames(&t, 25, 0); /* 0.83 с — очередь 600 мс добивает */
        t_check(&t, e.battle.shots == 2 && e.battle.crits == 2u &&
                        e.battle.hp[0] == 420u,
                "R: Рота Смерти в бою — 2 ИДЕАЛА по 40 (18x1.5 идеал x1.5 DC), hp 500->420");
        emu_map_stop(&e);

        /* T-0090 (§T-0085c): реликвия — справа под наборами, эффект — в
         * рамку под характеристиками; фокус яркий, вне фокуса тусклый. */
        emu_loadout_close(&e);
        e.g.marine.rank = WAH_RANK_SCOUT;
        e.g.marine.hp = wah_max_hp(&e.g.progress, &e.g.marine);
        e.g.marine.armor = wah_max_armor(&e.g.progress, &e.g.marine);
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R90: СБОР открыт");
        t_check(&t, e.loadout.relic == 39 && e.loadout_row == 0,
                "R90: старт — набор 1, реликвия 39");
        emu_render(&e);
        t_check(&t, candles_zone_pixels(&e, 98, 90, 235, 91) == 0,
                "R90: между наборами и зоной реликвии — зазор в 2 строки фона");
        t_check(&t, e.fb[92 * EMU_W + 98] == EMU_COL_FG_DIM,
                "R90: рамка зоны реликвии вне фокуса тусклая");
        t_check(&t, candles_zone_pixels(&e, 102, 104, 234, 132) > 100,
                "R90: в зоне реликвии справа — текст (заголовок + имя)");
        t_check(&t, zone_color_pixels(&e, 102, 104, 234, 132,
                                      EMU_COL_GOLD_BRIGHT) == 0,
                "R90: имя реликвии вне фокуса не яркое");
        t_check(&t, e.fb[176 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        candles_zone_pixels(&e, 6, 178, 233, 188) > 50,
                "R90: рамка эффекта сразу под характеристиками, с текстом");
        t_shot(&t, "t0090_kit0");

        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.loadout_row == 2, "R90: [C]x2 — фокус на реликвии");
        emu_render(&e);
        t_check(&t, e.fb[92 * EMU_W + 98] == EMU_COL_GOLD_BRIGHT,
                "R90: рамка зоны реликвии в фокусе яркая");
        t_check(&t, zone_color_pixels(&e, 102, 104, 234, 132,
                                      EMU_COL_GOLD_BRIGHT) > 100,
                "R90: заголовок и имя реликвии в фокусе — яркие");
        t_shot(&t, "t0090_relic_focus");

        /* Цикл как был: 39 -> НЕТ -> 11 -> 31. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == -1, "R90: цикл [B] — НЕТ");
        emu_render(&e);
        t_check(&t, e.fb[176 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        candles_zone_pixels(&e, 6, 178, 233, 188) > 20,
                "R90: при «НЕТ» рамка эффекта на месте («РЕЛИКВИЯ: НЕТ»)");
        t_shot(&t, "t0090_relic_none");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == 11, "R90: цикл [B] — 11");
        emu_render(&e);
        t_check(&t, e.fb[176 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        e.fb[189 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        e.fb[190 * EMU_W + 4] == EMU_COL_BG,
                "R90: эффект 11 — одна строка (рамка 176..189)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout.relic == 31, "R90: цикл [B] — 31 (Данте)");
        emu_render(&e);
        t_check(&t, e.fb[176 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        e.fb[189 * EMU_W + 4] == EMU_COL_FG_DIM &&
                        e.fb[190 * EMU_W + 4] == EMU_COL_BG,
                "R90: эффект Данте — одна строка (HP +20%, AR +20%; рамка 176..189)");
        t_shot(&t, "t0090_relic_dante");

        /* Долгое [B] на СБОРе — назад, карта не стартует. */
        t_check(&t, emu_loadout_open(&e, &R_DEF) == 1, "R: СБОР (отмена)");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.loadout_active == 0 && e.map_active == 0,
                "R: долгое [B] на СБОРе — назад");

        emu_loadout_close(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.marine.rank = WAH_RANK_SCOUT;
        e.g.marine.hp = wah_max_hp(&e.g.progress, &e.g.marine);
        e.g.marine.armor = wah_max_armor(&e.g.progress, &e.g.marine);
        WAH_PRINTF("selftest: R T-0089 loadout kits (2 per rank/relics/battle/one-kit ranks)=ok\n");
    }

    /* ==== S. T-0088: кампания — 6 карт, замки, меню миссий ==== */
    {
        /* T-0141: кампания из 20 миссий (TZ_V9 §3). */
        static const char *const IDS[20] = {
            "tut3", "cm1", "cmp01", "orig4", "cmp03", "cm5",
            "cmp17", "cmp18", "cmp19", "cmp20", "hist4_2", "cmp09",
            "hist3_4", "hist4_1", "cmp12", "cmp04", "hist3_3", "cmp10",
            "cmp11", "hist2_4"
        };
        int i;
        int ex;
        int ey;
        const wah_map_def *md;

        emu_map_stop(&e);
        emu_loadout_close(&e);
        emu_mission_menu_close(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;

        t_check(&t, emu_mission_count() == 20, "S: кампания — 20 миссий");
        for (i = 0; i < 20; i++) {
            md = emu_mission_map(i + 1);
            t_check(&t, md != NULL && strcmp(md->id, IDS[i]) == 0 &&
                            wah_mission_default_no(md->id) == i + 1,
                    "S: карта миссии по таблице кампании (1..20)");
        }
        t_check(&t, emu_mission_map(0) == NULL && emu_mission_map(21) == NULL,
                "S: вне 1..20 — NULL");
        t_check(&t, emu_mission_unlocked(&e, 1) == 1 &&
                        emu_mission_unlocked(&e, 2) == 0 &&
                        emu_mission_unlocked(&e, 6) == 0,
                "S: старт — открыта только миссия 1");

        /* T-0125: список миссий — в ВЫСАДКЕ первым пунктом МИССИИ. */
        e.g.progress.dailyQuestProgress = 0u;
        e.g.progress.dailyQuestClaimed = 0u;
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → список ВЫСАДКИ */
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE &&
                      e.sortie_screen == 0 && e.sortie_list_cursor == 0,
                "S: T-0125 ВЫСАДКА — список, первый пункт МИССИИ");
        t_tap(&t, SDLK_SPACE); /* войти в список миссий */
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                      e.mission_cursor == 0 && e.mission_brief_active == 0,
                "S: T-0125 [B] на МИССИИ открыл список миссий");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0088_mission_list");
        /* Закрытая миссия не стартует. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.mission_cursor == 1, "S: [C] — курсор на миссии 2");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.sortie_screen == 2 && e.mission_brief_active == 0 &&
                      e.loadout_active == 0 && e.map_active == 0,
                "S: закрытая миссия 2 не запускается");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.mission_cursor == 0, "S: [A] — курсор на миссии 1");

        /* Миссия 1 из списка: список -> БРИФИНГ (T-0105) -> СБОР -> карта tut3. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 &&
                        e.loadout_active == 0 && e.mission_cursor == 0,
                "S: миссия 1 из списка -> брифинг (T-0105)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0105_briefing");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 0 && e.loadout_active == 1 &&
                        e.loadout_def == emu_mission_map(1),
                "S: миссия 1 из брифинга -> экран СБОР");
        e.loadout_row = 3;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.walk.def == emu_mission_map(1) &&
                        e.walk.def != NULL && strcmp(e.walk.def->id, "tut3") == 0 &&
                        e.mission.mission_no == 1u &&
                        e.mission.goal == WAH_GOAL_EXIT,
                "S: миссия 1 на карте tut3 (цель — выход)");
        t_check(&t, e.mission.goal_point_count == 1u &&
                        e.mission.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE,
                "S: T-0105 tut3 — 1 цель-точка ОСМОТРЕТЬ");
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "S: T-0105 tut3 — выход закрыт до осмотра");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0088_mission1_map");
        ex = -1;
        ey = -1;
        for (i = 0; i < (int)e.walk.def->zone_count; i++) {
            if (e.walk.def->zones[i].kind == WAH_MAP_ZONE_EXIT) {
                ex = (int)e.walk.def->zones[i].x;
                ey = (int)e.walk.def->zones[i].y;
                break;
            }
        }
        t_check(&t, ex >= 0 && ey >= 0, "S: на tut3 есть exit-зона");
        st_goals_complete(&e);
        t_check(&t, wah_mission_exit_open(&e.mission) == 1,
                "S: T-0105 tut3 — осмотр сделан, выход открыт");
        selftest_place(&e.walk, ex, ey, 0);
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.mission_done == 1u &&
                        (e.g.progress.missionsDone & 0x01u) != 0u,
                "S: миссия 1 пройдена — missionsDone бит 1");
        t_shot(&t, "t0088_mission1_done");
        t_tap(&t, SDLK_SPACE); /* плашка МИССИЯ ВЫПОЛНЕНА */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        /* T-0113: XP миссии 1 = 25 (было 250) — до гейта миссии 2 (ур.6)
         * добираем XP явно: блок S проверяет замки кампании, не награды. */
        wah_progression_add_xp(&e.g, 825u);
        t_check(&t, e.g.marine.level >= 6u,
                "S: T-0113 — ур.6 для гейта миссии 2");

        /* После миссии 1 открыта 2, 3..6 закрыты. */
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* T-0125: ВЫСАДКА — список пунктов */
        t_tap(&t, SDLK_SPACE); /* T-0125: первый пункт МИССИИ → список миссий */
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2,
                "S: T-0125 список миссий после миссии 1");
        t_check(&t, emu_mission_unlocked(&e, 1) == 1 &&
                        emu_mission_unlocked(&e, 2) == 1 &&
                        emu_mission_unlocked(&e, 3) == 0 &&
                        emu_mission_unlocked(&e, 6) == 0,
                "S: после миссии 1 открыта миссия 2, остальные закрыты");
        t_tap(&t, SDLK_RIGHT);
        t_shot(&t, "t0088_mission_list_after1");
        /* Миссия 2: cm1, улей ROOM + выход; брифинг -> СБОР. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 && e.mission_brief_back == 1,
                "S: T-0105 миссия 2 -> брифинг (назад в список миссий)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout_active == 1 && e.loadout_def == emu_mission_map(2),
                "S: миссия 2 -> СБОР cm1");
        e.loadout_row = 3;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.walk.def != NULL &&
                        strcmp(e.walk.def->id, "cm1") == 0 &&
                        e.mission.mission_no == 2u &&
                        e.mission.goal == WAH_GOAL_SEAL_EXIT &&
                        e.mission.seal_uses_rooms == 1u,
                "S: миссия 2 на карте cm1 (улей + выход)");
        t_check(&t, e.mission.goal_point_count == 2u &&
                        e.mission.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE &&
                        e.mission.goal_point_type[1] == WAH_GOAL_POINT_SWITCH_ON,
                "S: T-0105 cm1 — 2 цели-точки (ОСМОТРЕТЬ + ВКЛЮЧИТЬ)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0088_mission2_map");
        ex = -1;
        ey = -1;
        for (i = 0; i < (int)e.walk.def->zone_count; i++) {
            const wah_map_zone *z = &e.walk.def->zones[i];
            if (z->kind == WAH_MAP_ZONE_ROOM && z->w > 0u && z->h > 0u) {
                ex = (int)z->x;
                ey = (int)z->y;
                break;
            }
            if (z->kind == WAH_MAP_ZONE_EXIT) {
                /* запомним на случай, если ROOM-зоны нет */
            }
        }
        t_check(&t, ex >= 0 && ey >= 0, "S: на cm1 есть ROOM-зона (улей)");
        selftest_place(&e.walk, ex, ey, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.sealed == 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_HIVE,
                "S: миссия 2 — улей запечатан (плашка)");
        t_shot(&t, "t0088_mission2_hive");
        t_plaque_c(&t); /* T-0101: 300 мс анти-спама [B] + [B] ПРОДОЛЖИТЬ */
        t_check(&t, e.map_pause == 0 && wah_mission_exit_open(&e.mission) == 0,
                "S: T-0105 миссия 2 — улей запечатан, но цели-точки ещё нет");
        st_goals_complete(&e);
        t_check(&t, wah_mission_exit_open(&e.mission) == 1,
                "S: миссия 2 — выход открыт после печати и точек");
        ex = -1;
        ey = -1;
        for (i = 0; i < (int)e.walk.def->zone_count; i++) {
            if (e.walk.def->zones[i].kind == WAH_MAP_ZONE_EXIT) {
                ex = (int)e.walk.def->zones[i].x;
                ey = (int)e.walk.def->zones[i].y;
                break;
            }
        }
        selftest_place(&e.walk, ex, ey, 0);
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.mission_done == 1u &&
                        (e.g.progress.missionsDone & 0x02u) != 0u,
                "S: миссия 2 пройдена — missionsDone бит 2");
        t_shot(&t, "t0088_mission2_done");
        t_tap(&t, SDLK_RIGHT); /* T-0102: плашка done ([C]) -> экран итогов миссии */
        t_check(&t, e.map_results == 1 && e.map_res_ok == 1 && e.map_res_mission == 2 &&
                        strcmp(e.map_res_map, "cm1") == 0,
                "S: T-0101 миссия 2 done -> итоги миссии (ВЫПОЛНЕНА, cm1)");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_active == 0 && e.g.state == ST_LIST &&
                        e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2 &&
                        e.mission_cursor == 1,
                "S: T-0125 [C] ДАЛЬШЕ — итоги миссии 2 -> ВЫСАДКА → МИССИИ (курсор 2)");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* --map ID: прямая загрузка карты (СБОР) работает как раньше. */
        md = emu_map_find("cm5");
        t_check(&t, md != NULL && emu_loadout_open(&e, md) == 1 &&
                        e.loadout_active == 1 && e.loadout_def == md,
                "S: --map cm5 -> экран СБОР как раньше");
        emu_loadout_close(&e);
        t_check(&t, emu_loadout_open(&e, emu_mission_map(5)) == 1 &&
                        e.loadout_def != NULL && strcmp(e.loadout_def->id, "cmp03") == 0,
                "S: --map cmp03 (миссия 5) -> СБОР");
        emu_loadout_close(&e);

        /* missionsDone 1..6 -> все открыты (полная маска 0x3F). */
        e.g.progress.missionsDone = 0x3Fu;
        e.g.marine.level = 35u; /* T-0097: гейт по уровню до 26 */
        t_check(&t, emu_mission_unlocked(&e, 6) == 1 &&
                        emu_mission_unlocked(&e, 5) == 1,
                "S: полная кампания — все 6 миссий открыты");
        e.g.marine.level = 1u;
        t_check(&t, emu_mission_unlocked(&e, 2) == 0 && emu_mission_unlocked(&e, 1) == 1,
                "S: T-0097 — миссия 2 закрыта уровнем 1");
        e.g.progress.missionsDone = 0u;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: S T-0088 campaign (6 maps/numbering/locks/menu/m1/m2/--map)=ok\n");
    }


    /* ==== T. T-0086: звуки 3DO (сэмплы, писк радара, лог событий карты) ==== */
    {
        static const char T6_ROWS[] =
            "##############"
            "#....+.......#"
            "#....#.......#"
            "#....#.......#"
            "#............#"
            "#............#"
            "##############";
        static const wah_map_def T6_DEF = {
            "t6", 14u, 7u, T6_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } },
            1u, { { 12u, 1u, 0u } },
            0u
        };
        static int16_t pcm[WAH_SND_MAX_SAMPLES];
        static const int EVS[16] = { WAH_SND_PING, WAH_SND_CLICK, WAH_SND_SHOT,
                                     WAH_SND_HIT, WAH_SND_SCREAM, WAH_SND_OVERHEAT,
                                     WAH_SND_STEP_L, WAH_SND_STEP_R, WAH_SND_DOOR_OPEN,
                                     WAH_SND_DOOR_CLOSE, WAH_SND_WARNING, WAH_SND_GROWL_A,
                                     WAH_SND_GROWL_B, WAH_SND_MELEE, WAH_SND_SPACE,
                                     WAH_SND_LANDING };
        int k;
        int n;
        int ok = 1;
        uint32_t pos = 0;
        uint32_t pings0;
        uint32_t base;
        double iv_far;
        double iv_near;
        double zc_prev = -1.0;

        /* 1. Сэмплы T-0092: 16 событий (отбор владельца) — длина>0, рендер, не
         * тишина; бюджет флэша. Шаги L/R и дверь open/close — разные клипы. */
        t_check(&t, wah_snd_sample_bytes() > 150000u && wah_snd_sample_bytes() <= 409600u,
                "T: сэмплы в бюджете до 400 КБ");
        t_check(&t, wah_snd_sample_count() == 18,
                "T: 18 сэмплов (16 событий + 2 фоновые дорожки)");
        for (k = 0; k < 16; k++) {
            int ev = EVS[k];
            int mx = 0;
            int i;
            n = wah_snd_sample_len(ev, WAH_SND_RATE);
            if (n <= 0 || n > WAH_SND_MAX_SAMPLES) {
                ok = 0;
                continue;
            }
            if (wah_snd_render(ev, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE) != n) {
                ok = 0;
            }
            for (i = 0; i < n; i++) {
                int v = pcm[i];
                if (v < 0) {
                    v = -v;
                }
                if (v > mx) {
                    mx = v;
                }
            }
            if (mx < 2000) {
                ok = 0;
            }
        }
        t_check(&t, ok == 1, "T: 16 сэмплов 3DO — длина, рендер, не тишина");

        /* T-0092: шаги L/R (hulkfx_20/21) — разные клипы; дверь open/close
         * (hulkfx_12/13) — разные; melee — алиас scream (hulkfx_09). */
        t_check(&t, wah_snd_sample_len(WAH_SND_STEP_L, WAH_SND_RATE) !=
                            wah_snd_sample_len(WAH_SND_STEP_R, WAH_SND_RATE) &&
                        wah_snd_sample_len(WAH_SND_STEP_L, WAH_SND_RATE) > 0 &&
                        wah_snd_sample_len(WAH_SND_STEP_L, WAH_SND_RATE) < WAH_SND_RATE / 4,
                "T: шаги L/R — два коротких разных клипа (hulkfx_20/21)");
        {
            static int16_t pcm_b[WAH_SND_MAX_SAMPLES];
            int dl = wah_snd_render(WAH_SND_DOOR_OPEN, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
            int dc = wah_snd_render(WAH_SND_DOOR_CLOSE, pcm_b, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
            int diff = 0;
            int i;
            for (i = 0; i < dl && i < dc; i++) {
                if (pcm[i] != pcm_b[i]) {
                    diff = 1;
                    break;
                }
            }
            t_check(&t, dl > WAH_SND_RATE / 2 && dc > WAH_SND_RATE / 2 && diff == 1,
                    "T: дверь open/close — два длинных разных клипа (hulkfx_12/13)");
        }
        {
            int n_m = wah_snd_render(WAH_SND_MELEE, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
            int n_s = wah_snd_sample_len(WAH_SND_SCREAM, WAH_SND_RATE);
            t_check(&t, n_m == n_s && n_m > 0,
                    "T: melee (hulkfx_09) — тот же клип, что scream (алиас)");
        }
        {
            int n_w = wah_snd_sample_len(WAH_SND_WARNING, WAH_SND_RATE);
            int n_g = wah_snd_sample_len(WAH_SND_GROWL_A, WAH_SND_RATE);
            int n_l = wah_snd_sample_len(WAH_SND_LANDING, WAH_SND_RATE);
            int n_sp = wah_snd_sample_len(WAH_SND_SPACE, WAH_SND_RATE);
            t_check(&t, n_w > 0 && n_w <= WAH_SND_MAX_SAMPLES &&
                            n_g > 0 && n_g > WAH_SND_RATE * 4 / 10 &&
                            n_l > WAH_SND_RATE && n_l <= WAH_SND_MAX_SAMPLES &&
                            n_sp > WAH_SND_RATE / 2 && n_sp <= WAH_SND_MAX_SAMPLES,
                    "T: warning/growl/space/landing — длины в 1.5-с лимите");
        }

        /* T-0092: высадка вне карты — старт заставки = космос (hulkfx_29),
         * с фазы 2 (EMU_SPLASH_PHASE2_MS) = приземление/сопла (hulkfx_39), один раз. */
        {
            double now0 = e.now_ms;
            uint32_t sp0 = e.snd.events[WAH_SND_SPACE];
            uint32_t ld0 = e.snd.events[WAH_SND_LANDING];
            e.splash_active = 1;
            e.splash_start_ms = e.now_ms;
            (void)wah_snd_map_poll(&e.snd, &e, 0.0);
            t_check(&t, e.snd.events[WAH_SND_SPACE] == sp0 + 1u &&
                            e.snd.events[WAH_SND_LANDING] == ld0,
                    "T: высадка — старт заставки = космос (hulkfx_29)");
            e.now_ms += EMU_SPLASH_PHASE2_MS + 1.0;
            (void)wah_snd_map_poll(&e.snd, &e, 0.0);
            t_check(&t, e.snd.events[WAH_SND_LANDING] == ld0 + 1u,
                    "T: высадка — фаза 2 = приземление (hulkfx_39)");
            (void)wah_snd_map_poll(&e.snd, &e, 0.0);
            t_check(&t, e.snd.events[WAH_SND_LANDING] == ld0 + 1u,
                    "T: высадка — landing один раз за заставку");
            e.splash_active = 0;
            (void)wah_snd_map_poll(&e.snd, &e, 0.0);
            e.now_ms = now0;
        }

        /* Частоты писка и клика по нулям сигнала (T-0091: ping = hulkfx_11
         * 1050 Гц-тон с низом, click = hulkfx_27 0.044 с ~900 Гц). */
        n = wah_snd_render(WAH_SND_PING, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
        {
            int zc = 0;
            int i;
            for (i = 1; i < n; i++) {
                if ((pcm[i - 1] < 0) != (pcm[i] < 0)) {
                    zc++;
                }
            }
            zc_prev = (double)zc / 2.0 / ((double)n / (double)WAH_SND_RATE);
            t_check(&t, zc_prev > 450.0 && zc_prev < 620.0,
                    "T: писк радара — тон hulkfx_11 (доминанта 1050 Гц)");
        }
        n = wah_snd_render(WAH_SND_CLICK, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
        {
            int zc = 0;
            int i;
            for (i = 1; i < n; i++) {
                if ((pcm[i - 1] < 0) != (pcm[i] < 0)) {
                    zc++;
                }
            }
            t_check(&t, (double)zc / 2.0 / ((double)n / (double)WAH_SND_RATE) > 800.0 &&
                            (double)zc / 2.0 / ((double)n / (double)WAH_SND_RATE) < 1100.0,
                    "T: клик кнопки — короткий бип hulkfx_27 (~900 Гц)");
        }

        /* Фоновые дорожки T-0091: TRACK03 (титул) + TRACK16 (высадка/итоги),
         * обе петлёй 4 с, курсор заворачивается, дорожки различаются. */
        n = wah_snd_music_len(WAH_SND_MUSIC_TITLE, WAH_SND_RATE);
        t_check(&t, n > WAH_SND_RATE, "T: дорожка 03 длиннее секунды");
        ok = 0;
        for (k = 0; k < 3 && !ok; k++) {
            int got = wah_snd_render_music(WAH_SND_MUSIC_TITLE, pcm, 1000, WAH_SND_RATE, &pos);
            if (got == 1000) {
                int i;
                for (i = 0; i < got; i++) {
                    if (pcm[i] != 0) {
                        ok = 1;
                        break;
                    }
                }
            }
        }
        t_check(&t, ok == 1 && pos > 0u, "T: дорожка 03 рендерится петлёй");
        t_check(&t, n % 1000 != 0 || pos == 0u || pos < (uint32_t)n,
                "T: курсор петли 03 в пределах длины");
        {
            int n2 = wah_snd_music_len(WAH_SND_MUSIC_SECOND, WAH_SND_RATE);
            int16_t pcm2[1000];
            uint32_t pos2 = 0;
            int got2;
            int diff = 0;
            int i;
            t_check(&t, n2 > WAH_SND_RATE, "T: дорожка 16 длиннее секунды");
            got2 = wah_snd_render_music(WAH_SND_MUSIC_SECOND, pcm2, 1000, WAH_SND_RATE, &pos2);
            ok = 0;
            for (i = 0; i < got2; i++) {
                if (pcm2[i] != 0) {
                    ok = 1;
                }
                if (pcm2[i] != pcm[i]) {
                    diff = 1;
                }
            }
            t_check(&t, got2 == 1000 && ok == 1 && pos2 == 1000u,
                    "T: дорожка 16 рендерится и крутит свой курсор");
            t_check(&t, diff == 1, "T: дорожки 03 и 16 — разные сэмплы");
            t_check(&t, wah_snd_music_len(WAH_SND_MUSIC_TRACKS, WAH_SND_RATE) == 0,
                    "T: несуществующая дорожка — длины нет");
        }
        t_check(&t, wah_snd_music_track_for_state(ST_TITLE) == WAH_SND_MUSIC_TITLE,
                "T: ST_TITLE — дорожка TRACK03");
        t_check(&t, wah_snd_music_track_for_state(ST_SORTIE) == WAH_SND_MUSIC_SECOND &&
                        wah_snd_music_track_for_state(ST_RESULT) == WAH_SND_MUSIC_SECOND &&
                        wah_snd_music_track_for_state(ST_MEMORIAL) == WAH_SND_MUSIC_SECOND,
                "T: высадка/итоги/мемориал — вторая тема TRACK16");
        t_check(&t, wah_snd_music_track_for_state(ST_MAIN) == -1 &&
                        wah_snd_music_track_for_state(ST_DEATH) == -1,
                "T: в бою/смерти/прочих — фоновая музыка не выбирается");

        /* 2. Интервал писка: 1.2 с далеко -> 0.15 с вплотную. */
        t_check(&t, wah_snd_ping_interval_ms(1) == WAH_SND_PING_MS_NEAR,
                "T: писк вплотную — 0.15 с");
        t_check(&t, wah_snd_ping_interval_ms(12) == WAH_SND_PING_MS_FAR &&
                        wah_snd_ping_interval_ms(40) == WAH_SND_PING_MS_FAR,
                "T: писк далеко — 1.2 с");
        t_check(&t, wah_snd_ping_interval_ms(6) > WAH_SND_PING_MS_NEAR &&
                        wah_snd_ping_interval_ms(6) < WAH_SND_PING_MS_FAR,
                "T: середина дистанции — промежуточный интервал");
        ok = 1;
        for (k = 1; k < 12; k++) {
            if (wah_snd_ping_interval_ms(k) > wah_snd_ping_interval_ms(k + 1)) {
                ok = 0;
            }
        }
        t_check(&t, ok == 1, "T: интервал монотонно растёт с дистанцией");
        t_check(&t, wah_snd_ping_interval_ms(-1) == 0.0,
                "T: нет генокрадов — писка нет");

        /* 3. Карта: лог событий (шаг L/R/клик/дверь open-close/выстрел/попадание/
         * вопль/ближний бой/перегрев). */
        e.g.progress.missionsDone = 0u;
        t_check(&t, st_map_start(&e, &T6_DEF) == 1, "T: вход в карту звуков");
        t_check(&t, e.snd.events[WAH_SND_STEP_L] == 0u &&
                        e.snd.events[WAH_SND_STEP_R] == 0u && e.snd.log_n == 0,
                "T: трекер чист на старте карты");

        t_tap(&t, SDLK_SPACE); /* шаг 1 вперёд */
        t_frames(&t, 2, 0);
        t_check(&t, e.snd.events[WAH_SND_STEP_L] == 1u &&
                        e.snd.events[WAH_SND_STEP_R] == 0u &&
                        e.snd.events[WAH_SND_CLICK] >= 1u,
                "T: первый шаг — step_l (левая) и клик кнопки в логе");
        t_frames(&t, 12, 0); /* шаг 0.35 с завершён */
        t_tap(&t, SDLK_SPACE); /* шаг 2 вперёд */
        t_frames(&t, 2, 0);
        t_check(&t, e.snd.events[WAH_SND_STEP_L] == 1u &&
                        e.snd.events[WAH_SND_STEP_R] == 1u,
                "T: второй шаг — step_r (правая), шаги чередуются L/R");
        t_frames(&t, 12, 0);

        /* T-0100: в миссии дверей нет — событий гермодвери не возникает. */
        base = e.snd.events[WAH_SND_DOOR_CLOSE] + e.snd.events[WAH_SND_DOOR_OPEN];
        t_frames(&t, 2, 0);
        t_check(&t, e.walk.door_count == 0u &&
                        e.snd.events[WAH_SND_DOOR_CLOSE] +
                                e.snd.events[WAH_SND_DOOR_OPEN] == base,
                "T: T-0100 дверей нет — событий гермодвери нет");

        /* T-0092: удар генокрада в ближнем бою (battle.mob_hits) -> melee. */
        base = e.snd.events[WAH_SND_MELEE];
        e.battle.mob_hits++;
        t_frames(&t, 2, 0);
        t_check(&t, e.snd.events[WAH_SND_MELEE] == base + 1u,
                "T: ближний бой — событие melee (hulkfx_09)");

        /* Выстрел -> попадание -> вопль. Генокрад в LOS, позицию держим. */
        bt_put(&e, 0, 5, 1); /* T-0100: радиус 4 */
        e.battle.hp[0] = 500u;
        for (k = 0; k < 80 && wah_battle_aim_active(&e.battle) == 0; k++) {
            e.mission.mobs[0].x = 5u;
            e.mission.mobs[0].y = 1u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 5u;
            e.mission.mobs[0].y = 1u;
            e.mission.hunt_ms = 0.0; /* T-0095: волна жива */
        }
        t_check(&t, e.battle.shots == 0, "T: до [B] выстрела нет (автобоя нет)");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "T: бой — [B] выстрел прошёл");
        t_frames(&t, 5, 0); /* отложенные события кадра (маска: shot/hit/scream) */
        t_check(&t, e.battle.shots >= 1u && e.battle.shot_hits >= 1u,
                "T: бой — выстрел и попадание прошли");
        t_check(&t, e.snd.events[WAH_SND_SHOT] >= 1u &&
                        e.snd.events[WAH_SND_HIT] >= 1u,
                "T: выстрел и попадание — события в логе");

        e.battle.hp[0] = 1u;
        e.mission.mobs[0].x = 5u;
        e.mission.mobs[0].y = 1u;
        e.mission.hunt_ms = 0.0; /* T-0095: волна жива */
        t_check(&t, t_fire(&t, WAH_AIM_HIT) == 1, "T: добой — [B] выстрел");
        t_frames(&t, 5, 0);
        t_check(&t, e.battle.kills >= 1u && e.snd.events[WAH_SND_SCREAM] >= 1u,
                "T: добой — вопль генокрада в логе");

        /* Перегрев: heat 99 + выстрел -> ПЕРЕГРЕВ -> событие OVERHEAT. */
        bt_put(&e, 1, 5, 1); /* T-0100: радиус 4 */
        e.battle.hp[1] = 5000u;
        for (k = 0; k < 80 && wah_battle_aim_active(&e.battle) == 0; k++) {
            e.mission.mobs[1].x = 5u;
            e.mission.mobs[1].y = 1u;
            e.battle.step_ms[1] = 0.0;
            e.mission.hunt_ms = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        e.battle.heat = 99.0; /* ствол готов, [B] на грани перегрева */
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "T: перегрев — [B] выстрел");
        t_frames(&t, 5, 0);
        t_check(&t, e.battle.overheats >= 1u &&
                        e.snd.events[WAH_SND_OVERHEAT] >= 1u,
                "T: перегрев ствола — событие OVERHEAT");

        /* Лог событий боя: что именно услышал звуковой слой (для отчёта). */
        WAH_PRINTF("selftest: T events log (%d):", e.snd.log_n);
        for (k = 0; k < e.snd.log_n; k++) {
            WAH_PRINTF(" %s", wah_snd_name((int)e.snd.log[k]));
        }
        WAH_PRINTF("\n");

        /* 4. Писк радара в карте: далеко -> редко, вплотную -> часто. */
        t_check(&t, st_map_start(&e, &T6_DEF) == 1, "T: перезаход (писк)");
        bt_put(&e, 0, 11, 1);
        e.battle.cooling = 1u; /* автоогонь выключен — только писк */
        pings0 = e.snd.pings;
        for (k = 0; k < 36; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 11u;
            e.mission.mobs[0].y = 1u;
        }
        iv_far = e.snd.ping_interval_ms;
        t_check(&t, e.snd.pings - pings0 >= 1u &&
                        e.snd.events[WAH_SND_PING] >= 1u,
                "T: писк радара идёт в карте (далеко)");
        t_check(&t, iv_far > 900.0 && iv_far <= WAH_SND_PING_MS_FAR,
                "T: далеко — интервал писка ~1.2 с");

        e.mission.mobs[0].x = 2u;
        e.mission.mobs[0].y = 2u; /* вплотную (дистанция 1 тайл) */
        pings0 = e.snd.pings;
        for (k = 0; k < 18; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            e.mission.mobs[0].x = 2u;
            e.mission.mobs[0].y = 2u;
        }
        iv_near = e.snd.ping_interval_ms;
        t_check(&t, iv_near == WAH_SND_PING_MS_NEAR,
                "T: вплотную — интервал писка 0.15 с");
        t_check(&t, e.snd.pings - pings0 >= 3u,
                "T: вплотную писк частит (>=3 за 0.6 с)");
        t_check(&t, iv_far > iv_near, "T: писк ускоряется с приближением");

        /* 5. Волна T-0092: таймер 1 мс, миссия 6 (0% пустых) — волна стартует:
         * варнинг hulkfx_16 + рык ксеносов (growl_a/growl_b по кругу). */
        t_check(&t, st_map_start(&e, &T6_DEF) == 1, "T: перезаход (волна)");
        e.mission.mission_no = 6u;
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.alarm = WAH_ALARM_MAX; /* T-0140 */
        t_frames(&t, 4, 0);
        /* T-0107: волна ставит плашку-паузу; звук волны — после [C]. */
        t_check(&t, e.mission.waves_started >= 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_WAVE,
                "T: T-0107 старт волны — плашка-пауза");
        t_plaque_c(&t);
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.waves_started >= 1u &&
                        e.snd.events[WAH_SND_WARNING] >= 1u,
                "T: старт волны — варнинг hulkfx_16 в логе");
        t_check(&t, e.snd.events[WAH_SND_GROWL_A] == 1u &&
                        e.snd.events[WAH_SND_GROWL_B] == 0u,
                "T: первая волна — рык growl_a (hulkfx_24)");
        e.mission.waves_started++;
        t_frames(&t, 4, 0);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_WAVE &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, "ВОЛНА 2 — ОХОТА") == 0,
                "T: T-0107 вторая волна — плашка «ВОЛНА 2 — ОХОТА»");
        t_plaque_c(&t);
        t_frames(&t, 2, 0);
        t_check(&t, e.snd.events[WAH_SND_GROWL_A] == 1u &&
                        e.snd.events[WAH_SND_GROWL_B] == 1u &&
                        e.snd.events[WAH_SND_WARNING] >= 2u,
                "T: вторая волна — рык growl_b (hulkfx_25), рыки чередуются");

        /* Лог не пуст и все записи — известные события. */
        ok = e.snd.log_n > 0 ? 1 : 0;
        for (k = 0; k < e.snd.log_n; k++) {
            if (e.snd.log[k] <= WAH_SND_NONE || e.snd.log[k] >= WAH_SND_COUNT) {
                ok = 0;
            }
        }
        t_check(&t, ok == 1, "T: лог событий заполнен известными кодами");

        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: T T-0092 sounds (18 samples/%u B, step L/R, door open/close, warning+growl, melee, splash space/landing, ping 1.2->0.15s, music 03/16)=ok\n",
                   (unsigned)wah_snd_sample_bytes());
    }

    /* ==== U. T-0094: кампания — страница КАМПАНИЯ в карусели ==== */
    {
        emu_map_stop(&e);
        emu_loadout_close(&e);
        emu_mission_menu_close(&e);
        e.g.state = ST_MAIN;
        e.g.progress.missionsDone = 0u;
        e.g.progress.dailyQuestProgress = 0u;
        e.g.progress.dailyQuestClaimed = 0u;
        e.mission_cursor = 0; /* S-блок оставил курсор на 2; page-флоу стартует с миссии 1 */
        e.page = EMU_PAGE_BRIDGE;

        /* T-0125: [C] с Мостика — ВЫСАДКА (2/7); страницы КАМПАНИИ в меню нет. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE &&
                        EMU_PAGE_COUNT == 6,
                "U: T-0125 [C] с Мостика — ВЫСАДКА (2/6), КАМПАНИИ в меню нет");
        t_check(&t, emu_mission_unlocked(&e, 1) == 1 &&
                        emu_mission_unlocked(&e, 2) == 0,
                "U: миссия 1 открыта, 2 закрыта (замок)");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_BRIDGE, "U: [A] — назад на Мостик");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_SORTIE, "U: [C] снова ВЫСАДКА (2/7)");

        /* [B] — список ВЫСАДКИ; первый пункт МИССИИ → список миссий. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE &&
                        e.sortie_screen == 0 && e.sortie_list_cursor == 0,
                "U: T-0125 [B] на ВЫСАДКЕ — список, первый пункт МИССИИ");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0125_sortie_list");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                        e.mission_cursor == 0,
                "U: T-0125 [B] на МИССИИ — список миссий (курсор 1)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0125_mission_list");

        /* Закрытая миссия 2: [C] курсор 1, [B] — плашка МИССИЯ ЗАКРЫТА, не СБОР. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.mission_cursor == 1, "U: [C] — курсор на миссии 2");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.loadout_active == 0 && e.map_active == 0 &&
                        strcmp(e.toast, "МИССИЯ ЗАКРЫТА") == 0,
                "U: закрытая миссия 2 — МИССИЯ ЗАКРЫТА, не стартует");
        t_shot_toast(&t, "t0094_campaign_locked");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.mission_cursor == 0, "U: [A] — курсор на миссии 1");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 && e.loadout_active == 0 &&
                        e.mission_brief_back == 1,
                "U: T-0105 [B] на открытой миссии 1 -> брифинг");
        t_shot(&t, "t0094_campaign_brief");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.mission_brief_active == 0 && e.g.state == ST_LIST &&
                        e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2,
                "U: брифинг [C] НАЗАД -> список миссий (ВЫСАДКА → МИССИИ)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1, "U: снова брифинг миссии 1");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout_active == 1 && e.loadout_def == emu_mission_map(1),
                "U: брифинг [B] НАЧАТЬ -> экран СБОР");
        t_shot(&t, "t0094_campaign_loadout");
        /* Долгое [B] — отмена СБОРа -> назад в список миссий. */
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.loadout_active == 0 && e.g.state == ST_LIST &&
                        e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2,
                "U: долгое [B] в СБОРе — назад в список миссий");
        /* Снова [B] -> брифинг -> СБОР -> В БОЙ: карта tut3, миссия 1. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1, "U: повторно брифинг миссии 1");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.loadout_active == 1, "U: повторно СБОР миссии 1");
        e.loadout_row = 3;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.walk.def != NULL &&
                        strcmp(e.walk.def->id, "tut3") == 0 &&
                        e.mission.mission_no == 1u,
                "U: В БОЙ из ВЫСАДКИ → МИССИИ — карта tut3 (миссия 1)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0094_campaign_mission1");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_SORTIE;

        /* T-0125: долгое [B] из списка миссий — назад к списку ВЫСАДКИ. */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.sortie_screen == 2, "U: T-0125 снова список миссий");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0 &&
                        e.sortie_list_cursor == 0,
                "U: T-0125 долгое [B] из списка миссий — назад к списку ВЫСАДКИ");
        /* T-0125 (доп. 24.12, владелец): [A]/[C] в списке миссий — листать,
         * [B] — старт, долгое [B] — назад; долгое [C] никуда не выводит. */
        t_tap(&t, SDLK_SPACE); /* войти в МИССИИ */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.sortie_screen == 2 && e.mission_cursor == 1,
                "U: T-0125 короткое [C] в списке миссий — курсор на миссии 2");
        t_hold(&t, SDLK_RIGHT, 1100.0);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2,
                "U: T-0125 долгое [C] в списке миссий — остаётся в списке (не назад)");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0 &&
                        e.sortie_list_cursor == 0,
                "U: T-0125 долгое [B] из списка миссий — назад к списку ВЫСАДКИ");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE,
                "U: долгое [B] со списка ВЫСАДКИ — назад в карусель");

        /* T-0125 (доп. 24.12) / T-0130: [B] на Мостике открывает ДОСЬЕ
         * (подэкран Мостика, не миссии); назад — на Мостик. */
        e.page = EMU_PAGE_BRIDGE;
        e.mission_menu_active = 0;
        e.dossier_open = 0;
        e.g.state = ST_MAIN;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_menu_active == 0 && e.mission_brief_active == 0 &&
                        e.g.state == ST_LIST && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 1,
                "U: T-0130 [B] на Мостике открывает ДОСЬЕ (подэкран, не миссии)");
        t_shot(&t, "t0125_bridge_dossier");
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое [B] — назад на Мостик */
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 0,
                "U: T-0130 из Досье назад — на Мостик");

        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.dossier_open = 0;
        e.g.progress.missionsDone = 0u;
        WAH_PRINTF("selftest: U T-0094 campaign page (carousel/head/list/locked/loadout/tut3/legacy)=ok\n");
    }

    /* ==== V. T-0096: радар-HUD у круга + баннер перегрева; карта контуром ==== */
    {
        emu_init(&e, seed + 96u, NULL, 1);
        emu_finish_boot(&e);
        t_check(&t, e.g.state == ST_TITLE, "V: TITLE");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "V: MAIN");
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST, "V: список Вылазки");
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "V: вылазка стартовала");

        /* HUD вокруг круга: бары ЗДОР/БРОНЯ в углах у круга, без верхней инфополосы. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 45u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 65u;
        e.g.radar.elapsed_ms = 400u;
        e.g.radar.heat = 30u;
        e.radar_msg_kind = 0;
        e.radar_msg_until_ms = 0.0;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 14, 74, 19, EMU_COL_FG) > 50,
                "V: полоса ЗДОР — в угловом блоке у круга (верх-лево)");
        t_check(&t, zone_color_pixels(&e, 165, 14, 236, 19, EMU_COL_BLUE) > 20,
                "V: полоса БРОНЯ — в угловом блоке у круга (верх-право)");
        t_check(&t, zone_color_pixels(&e, 4, 199, 49, 204, EMU_COL_FG) > 5,
                "V: полоса ЖАР — в нижнем-левом блоке у круга");
        t_check(&t, zone_color_pixels(&e, 187, 186, 238, 199, EMU_COL_BG) < 52 * 14,
                "V: блок умения — в нижнем-правом углу у круга (есть рамка/текст)");
        t_check(&t, candles_zone_pixels(&e, 80, 0, 100, 32) > 100,
                "V: верхней инфополосы нет — фон/арт виден над кругом");
        t_shot(&t, "t0096_radar_hud");

        /* Перегрев/клин: баннер крупно по центру поверх радара (1–2 с). */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 10000u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        radar_aim(&e, 0); /* T-0124: стрелять только по цели в луче */
        e.g.radar.heat = 95u;
        e.g.radar.jammed = 0u;
        e.g.radar.jam_clicks = 0u;
        e.radar_prev_jammed = 0u;
        e.radar_msg_kind = 0;
        e.radar_msg_until_ms = 0.0;
        t_tap(&t, SDLK_SPACE); /* выстрел по цели: +8 -> 100 -> клин */
        t_frames(&t, 1, 0);
        t_check(&t, e.g.radar.jammed == 1u, "V: нагрев 100 -> клин");
        t_check(&t, e.radar_msg_kind == 1 && e.radar_msg_until_ms > e.now_ms,
                "V: баннер перегрева включён (1–2 с)");
        emu_render(&e);
        {
            int center = zone_color_pixels(&e, 56, 92, 184, 130, EMU_COL_RED_BRIGHT) +
                         zone_color_pixels(&e, 56, 92, 184, 130, EMU_COL_GOLD_BRIGHT);
            t_check(&t, center > 200, "V: ПЕРЕГРЕВ крупно по центру поверх радара");
        }
        t_shot(&t, "t0096_radar_overheat");
        t_frames(&t, 62, 0); /* ~2 с */
        t_check(&t, e.radar_msg_until_ms <= e.now_ms, "V: баннер гаснет через ~1.6 с");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 56, 92, 184, 130, EMU_COL_RED_BRIGHT) == 0,
                "V: после баннера центр радара чист");

        /* Прочистка клина 3x[A] — баннер «КЛИН ПРОЧИЩЕН» по центру. */
        t_tap(&t, SDLK_LEFT);
        t_tap(&t, SDLK_LEFT);
        t_tap(&t, SDLK_LEFT);
        t_frames(&t, 1, 0);
        t_check(&t, e.g.radar.jammed == 0u && e.radar_msg_kind == 2 &&
                        e.radar_msg_until_ms > e.now_ms,
                "V: клин прочищен — баннер по центру");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 36, 100, 204, 124, EMU_COL_FG) > 100,
                "V: КЛИН ПРОЧИЩЕН крупно по центру");
        t_shot(&t, "t0096_radar_cleared");
        emu_map_stop(&e);

        /* Карта: зелёный контур коридоров вместо квадратов на каждый тайл. */
        {
            static const char *const V_MAPS[2] = { "tut3", "cm1" };
            int mi;
            for (mi = 0; mi < 2; mi++) {
                const wah_map_def *def = emu_map_find(V_MAPS[mi]);
                char nm[64];
                t_check(&t, def != NULL, "V: карта вшита");
                if (def == NULL) {
                    continue;
                }
                e.g.state = ST_MAIN;
                e.page = EMU_PAGE_BRIDGE;
                t_check(&t, st_map_start(&e, def) == 1, "V: вход в карту");
                e.mission.goal = (wah_goal_kind)0;
                e.mission.timer_ms = 1e9;
                t_frames(&t, 1, 0);
                emu_render(&e);
                t_check(&t, zone_color_pixels(&e, 0, 0, 239, 210, EMU_COL_PANEL) == 0,
                        "V: на карте нет рамок-панелей на каждом тайле");
                t_check(&t, zone_color_pixels(&e, 0, 0, 239, 210, EMU_COL_FG) > 800,
                        "V: стены — зелёные линии-контур");
                snprintf(nm, sizeof(nm), "t0096_map_%s", V_MAPS[mi]);
                t_shot(&t, nm);
                if (mi == 1) {
                    /* T-0100: на cm1 дверей нет — '+' рисуется полом, створов нет. */
                    t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u,
                            "V: T-0100 на cm1 дверей нет ('+' = пол)");
                    t_shot(&t, "t0096_map_cm1_no_doors");
                }
                emu_map_stop(&e);
            }
        }
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        WAH_PRINTF("selftest: V T-0096 radar HUD around circle + overheat banner + map contour=ok\n");
    }

    /* ==== W. T-0097: 35 уровней/ранги, гейты, зачистка 2 мин с описанием,
     * кулдауны лечения с таймером на кнопке ==== */
    {
        int k;
        int nzach = 0;
        EmuSortieOpt opt;

        t_check(&t, WAH_LEVEL_MAX == 35 && WAH_LEVEL_XP_CAP == 21000u,
                "W: T-0097 — потолок 35 уровней, кап XP 21000");
        t_check(&t, wah_level_xp[34] == 18800u && wah_level_xp[5] == 850u &&
                      wah_level_xp[10] == 2050u && wah_level_xp[15] == 3800u &&
                      wah_level_xp[20] == 6250u && wah_level_xp[25] == 9600u &&
                      wah_level_xp[30] == 14200u,
                "W: таблица порогов XP 1..35");
        t_check(&t, wah_rank_for_level(1u) == WAH_RANK_SCOUT &&
                      wah_rank_for_level(5u) == WAH_RANK_SCOUT &&
                      wah_rank_for_level(6u) == WAH_RANK_DEVASTATOR &&
                      wah_rank_for_level(11u) == WAH_RANK_STORMTROOPER &&
                      wah_rank_for_level(16u) == WAH_RANK_TACTICAL &&
                      wah_rank_for_level(21u) == WAH_RANK_SERGEANT &&
                      wah_rank_for_level(26u) == WAH_RANK_TERMINATOR &&
                      wah_rank_for_level(31u) == WAH_RANK_SANGUINARY_GUARD,
                "W: ранги каждые 5 уровней (6/11/16/21/26/31)");
        /* T-0141: гейт L(m) = 1 + round((m-1)*34/19), миссий 20.
         * Список в TZ_V9 §3 на m=8 даёт 13, формула — 14; код идёт по формуле. */
        {
            static const uint8_t L[20] = { 1, 3, 5, 6, 8, 10, 12, 14, 15, 17,
                                           19, 21, 22, 24, 26, 28, 30, 31, 33, 35 };
            int gm;
            int gok = 1;
            for (gm = 1; gm <= 20; gm++) {
                if (wah_mission_level_gate(gm) != L[gm - 1]) {
                    gok = 0;
                }
            }
            t_check(&t, gok, "W: гейты миссий L(m) 1..20 (1,3,5,6,...,33,35)");
        }
        t_check(&t, wah_mission_unlocked(0x01u, 2u, 2) == 0 &&
                      wah_mission_unlocked(0x01u, 3u, 2) == 1 &&
                      wah_mission_unlocked(0x00u, 3u, 2) == 0 &&
                      wah_mission_unlocked(0x3FFFFu, 35u, 20) == 0 &&
                      wah_mission_unlocked(0xFFFFFu, 35u, 20) == 1 &&
                      wah_mission_unlocked(0u, 1u, 1) == 1 &&
                      wah_mission_unlocked_ex(0u, 1u, 20, 1) == 1,
                "W: замок миссии = missionsDone + уровень (+ unlock_all в ×5)");
        t_check(&t, game_ritual_cooldown_sec(0) == 0u &&
                      game_ritual_cooldown_sec(1) == 0u &&
                      game_ritual_cooldown_sec(2) == 600u &&
                      game_ritual_cooldown_sec(3) == 900u,
                "W: T-0103 — кулдауны: ремонт/апотекарион 0 (время), чаша 10, молитва 15 мин");

        /* Экран «ЗАЧИСТКА СКИТАЛЬЦА»: одна 2-мин и описание + [B] НАЧАТЬ. */
        emu_init(&e, seed + 97u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "W: MAIN");
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0 &&
                      e.sortie_list_cursor == 0,
                "W: ВЫСАДКА — список пунктов (первый МИССИИ)");
        t_check(&t, emu_sortie_choice_count() == 4, "W: 4 пункта (1 зачистка + 3 поиска)");
        for (k = 0; k < emu_sortie_choice_count(); k++) {
            if (emu_sortie_choice_get(&e, k, &opt) && !opt.is_patrol && opt.val == 2) {
                nzach++;
            }
        }
        t_check(&t, nzach == 1, "W: зачистка ровно одна — 2 мин (3/5 мин убраны)");
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_check(&t, e.sortie_list_cursor == 1 && e.sortie_mode == 0,
                "W: T-0125 выбран пункт ЗАЧИСТКА");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.sortie_screen == 1 && e.sortie_cursor == 0 && e.g.state == ST_LIST,
                "W: экран 2 — описание ЗАЧИСТКИ СКИТАЛЬЦА");
        t_frames(&t, 2, 0);
        emu_render(&e);
        t_check(&t, e.sortie_screen == 1 && emu_sortie_choice_get(&e, 0, &opt) &&
                      opt.val == 2 && !opt.is_patrol,
                "W: на экране описания выбран вариант 2 мин");
        t_shot(&t, "t0097_zachistka_desc");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0,
                "W: долгое [B] с описания — назад к режимам");

        /* T-0103: ремонт — выбор объёма AR, время 60 с × (AR/10), без отката. */
        emu_init(&e, seed + 98u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.progress.requisitionPoints = 100u;
        e.g.marine.armor = 20u;
        e.g.marine.hp = 100u;
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B] — карточка */
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 0, "W: карточка РЕМОНТ");
        t_check(&t, e.ritual_repair_ar == 10,
                "W: T-0103 — в карточке РЕМОНТА выбор объёма AR (по умолчанию 10)");
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: при ×5 ремонт мгновенный — таймер в ×1 */
        t_tap(&t, SDLK_SPACE); /* НАЧАТЬ -> таймер 60 с за 10 AR */
        t_check(&t, e.ritual_quick_kind == 1, "W: ремонт запущен (таймер 60 с за 10 AR)");
        t_check(&t, emu_ritual_remaining_ms(&e) > 59000.0 &&
                      emu_ritual_remaining_ms(&e) <= 60000.0,
                "W: T-0103 — на 10 AR осталось 60 с");
        t_skip_ms(&t, 61000.0); /* T-0141: ×1 — 60 с игры = 60 с реальных */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.g.marine.armor == 30u, "W: ремонт применился (+10 AR)");
        t_check(&t, game_ritual_cooldown_left(&e.g, 0, e.epoch) == 0u,
                "W: T-0103 — отката после ремонта нет (вместо него время)");
        t_check(&t, e.ritual_card == 0, "W: карточка закрыта после ремонта");
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_tap(&t, SDLK_SPACE); /* снова карточка */
        t_tap(&t, SDLK_SPACE); /* НАЧАТЬ — без отката, пошло сразу */
        t_check(&t, e.ritual_quick_kind == 1 && e.g.marine.armor == 30u,
                "W: T-0103 — повторный ремонт стартует сразу (без отката)");
        t_skip_ms(&t, 61000.0); /* T-0141: ×1 */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.g.marine.armor == 40u, "W: T-0103 — повторный ремонт применился");
        e.ritual_card = 0;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0097_cooldown_tab");
        t_check(&t, game_ritual_cooldown_left(&e.g, 0, e.epoch) == 0u &&
                      game_ritual_cooldown_left(&e.g, 1, e.epoch) == 0u,
                "W: T-0103 — откатов у Ремонта и Апотекариона нет");
        /* T-0097 (доработка): XP зачистки плоский — не растёт с рангом.
         * T-0126: ставки порезаны — фраг 1 XP + бонус завершения 25 XP. */
        t_check(&t, WAH_SORTIE_XP_FRAG == 1u && WAH_SORTIE_XP_BONUS == 25u,
                "W: T-0126 — плоские ставки зачистки: фраг 1 XP + бонус 25 XP");
        t_check(&t, 50u * WAH_SORTIE_XP_FRAG + WAH_SORTIE_XP_BONUS == 75u,
                "W: T-0126 — 50 киллов = 75 XP (половина 2 ур. при пороге 150)");
        t_check(&t, 30u * WAH_SORTIE_XP_FRAG + WAH_SORTIE_XP_BONUS == 55u,
                "W: T-0126 — заход 2 мин (~30 блипов) ≈ 55 XP");
        {
            uint32_t xp_scout = 0u;
            uint32_t xp_dev = 0u;
            int r;
            int i;

            for (r = 0; r < 2; r++) {
                emu_init(&e, seed + 99u, NULL, 1);
                emu_finish_boot(&e);
                t_tap(&t, SDLK_SPACE);
                e.g.marine.rank = (r == 0) ? WAH_RANK_SCOUT : WAH_RANK_DEVASTATOR;
                e.g.marine.level = (r == 0) ? 1u : 6u;
                e.g.state = ST_SORTIE;
                wah_radar_start(&e.g, 2u, e.epoch);
                e.g.radar.next_spawn_ms = 100000000u;
                e.g.radar.boss_at_ms = 0u;
                e.g.radar.boss_spawned = 1u;
                for (i = 0; i < 5; i++) {
                    wah_blip *b = &e.g.radar.blips[0];
                    memset(b, 0, sizeof(*b));
                    b->active = 1u;
                    b->kind = WAH_BLIP_SINGLE;
                    b->ring = 0u;
                    b->hp = 30u;
                    b->max_hp = 30u;
                    b->lit = 1u;
                    b->next_move_ms = e.g.radar.elapsed_ms + e.g.radar.beam_period_ms / 4u;
                    e.g.radar.blip_count = 1u;
                    (void)wah_radar_press_b(&e.g);
                }
                wah_radar_advance(&e.g, 120000u);
                if (r == 0) {
                    xp_scout = e.g.report.xp;
                } else {
                    xp_dev = e.g.report.xp;
                }
            }
            t_check(&t, xp_scout == 30u && xp_dev == 30u && xp_scout == xp_dev,
                    "W: T-0097/T-0126 — XP зачистки плоский: 1-й и 6-й ранг равны (5×1+25=30)");
        }
        WAH_PRINTF("selftest: W T-0097 levels/gates/zachistka/cooldowns=ok\n");
    }

    /* ==== X. T-0098: радар — цена риска: блипы +18%, вплотную не гаснут,
     * вспышка урона 200 мс ==== */
    {
        uint32_t step;
        uint32_t t0;
        int k;

        t_check(&t, WAH_RADAR_STEP_SLOW_PCT == 118u && WAH_HIT_FLASH_MS == 200u,
                "X: T-0098/T-0111 — шаг блипа +18% (медленнее), вспышка урона 200 мс");
        emu_init(&e, seed + 98u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "X: MAIN");
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* список ВЫСАДКИ */
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE); /* экран описания зачистки */
        t_tap(&t, SDLK_SPACE); /* [B] НАЧАТЬ */
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "X: вылазка стартовала");

        /* Скорость: T-0111 — шаг блипа; T-0149: оборот 6500 → шаг 1918 мс, кольцо 0->1 за 7672 мс. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 45u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        step = wah_radar_blip_step_ms(&e.g, &e.g.radar.blips[0]);
        t_check(&t, step == 1918u, "X: T-0149 — шаг блипа 1918 мс (оборот 6500, +18%)");
        e.g.radar.blips[0].turns = 0u;
        e.g.radar.blips[0].next_move_ms = e.g.radar.elapsed_ms + step;
        t0 = e.g.radar.elapsed_ms;
        for (k = 0; k < 4; k++) {
            wah_radar_advance(&e.g, step);
        }
        t_check(&t, e.g.radar.blips[0].ring == 1u && e.g.radar.elapsed_ms - t0 == 7672u,
                "X: T-0149 — замер кольца 0->1 — 7672 мс (4×1918)");

        /* Вплотную: лит погашен, но блип виден всегда и рисуется ярким. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 30u, 200u,
                 0u, 9999999u);
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.hit_flash_ms = 0u;
        for (k = 1; k < (int)WAH_MAX_BLIPS; k++) {
            e.g.radar.blips[k].active = 0u;
        }
        t_check(&t, wah_radar_visible_count(&e.g) == 1u,
                "X: блип вплотную виден при погашенном лите");
        emu_render(&e);
        t_shot(&t, "t0098_point_blank");
        t_check(&t, radar_has_purple(&e) > 0, "X: блип вплотную нарисован");
        for (k = 0; k < 300; k++) { /* ~5 с — не пропадает и не затухает */
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.g.radar.blips[0].active == 1u &&
                      wah_radar_visible_count(&e.g) == 1u,
                "X: вплотную виден и через 5 с");

        /* Вспышка урона: центр + HUD ~200 мс, гаснет. */
        clear_radar_blips(&e.g);
        e.g.radar.blip_count = 0u;
        e.g.radar.hit_flash_ms = 0u;
        e.g.marine.armor = 50u;
        e.g.marine.hp = 100u;
        emu_render(&e);
        t_check(&t, radar_center_red_px(&e) == 0, "X: до урона вспышки нет");
        wah_combat_damage_apply(&e.g, 15u);
        t_check(&t, e.g.radar.hit_flash_ms == WAH_HIT_FLASH_MS,
                "X: урон поднял вспышку 200 мс");
        emu_render(&e);
        t_shot(&t, "t0098_hit_flash_white");
        t_check(&t, radar_center_red_px(&e) > 0, "X: вспышка видна в центре (белая фаза)");
        e.g.radar.hit_flash_ms = 50u; /* вторая половина — красная */
        emu_render(&e);
        t_shot(&t, "t0098_hit_flash_red");
        t_check(&t, radar_center_red_px(&e) > 0, "X: вспышка видна в центре (красная фаза)");
        e.g.radar.hit_flash_ms = WAH_HIT_FLASH_MS;
        wah_radar_advance(&e.g, 120u);
        t_check(&t, e.g.radar.hit_flash_ms == WAH_HIT_FLASH_MS - 120u,
                "X: вспышка убывает по часам радара");
        wah_radar_advance(&e.g, 100u);
        t_check(&t, e.g.radar.hit_flash_ms == 0u, "X: вспышка гаснет через 200 мс");
        emu_render(&e);
        t_shot(&t, "t0098_after_hit");
        t_check(&t, radar_center_red_px(&e) == 0, "X: после вспышки центр чист");
        WAH_PRINTF("selftest: X T-0098 radar risk price (speed +18%%, point-blank, hit flash)=ok\n");
    }

    /* ==== Y. T-0100: миссии — дальность 4/1.1 с (в P), двери долой, засады,
     * HP/AR HUD, общий таймер «ЭВАК» и провал «ВРЕМЯ ВЫШЛО». ==== */
    {
        static const char Y_ROWS[] =
            "############"
            "#....+.....#"
            "#..........#"
            "#....#.....#"
            "#..........#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def Y_DEF = {
            "y100", 12u, 8u, Y_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            1u, { { 10u, 5u, 2u, 1u, WAH_MAP_ZONE_EXIT } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int k;
        double t0;
        uint32_t warn0;
        uint16_t req0;
        uint8_t done0;

        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        t_check(&t, emu_map_start(&e, &Y_DEF) == 1, "Y: вход в карту миссии");
        /* Двери долой: '+' (5,1) = пол. */
        t_check(&t, e.walk.door_count == 0u && e.walk.no_doors == 1u &&
                        wah_walk_passable(&e.walk, 5, 1) == 1,
                "Y: T-0100 дверей нет — '+' (5,1) пол");
        /* Ловушки: K = 4 + (12+8)/20 = 5. */
        t_check(&t, e.mission.trap_count == 5u, "Y: засады K=5 (4+(W+H)/20)");
        /* Общий таймер: T = 120 + 2*(12+8) = 160 с. */
        t_check(&t, e.mission.time_total_ms == 160000.0 &&
                        e.mission.time_left_ms == 160000.0,
                "Y: таймер миссии T=120+2*(W+H)=160 с");
        /* HUD: HP/AR слева вверху и строка ЭВАК внизу. */
        e.g.marine.hp = 100u;
        e.g.marine.armor = 70u;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 0, 54, 19, EMU_COL_WHITE) > 0,
                "Y: HUD HP слева вверху (пиксели)");
        t_check(&t, zone_color_pixels(&e, 0, 0, 54, 19, EMU_COL_STEEL) > 0,
                "Y: HUD AR слева вверху (пиксели)");
        t_check(&t, zone_color_pixels(&e, 0, 223, 239, 235, EMU_COL_WHITE) > 0,
                "Y: строка ЭВАК/цель внизу (пиксели)");
        t_shot(&t, "t0100_hud");
        /* Таймер тикает и в IDLE. */
        t0 = e.mission.time_left_ms;
        t_frames(&t, 30, 0); /* 1 с */
        t_check(&t, e.mission.time_left_ms < t0 - 900.0 &&
                        e.mission.time_left_ms > t0 - 1100.0,
                "Y: таймер миссии тикает (1 с)");

        /* Засада: встал на скрытую ловушку — пауза, плашка ЗАСАДА, warning. */
        warn0 = e.snd.events[WAH_SND_WARNING];
        selftest_place(&e.walk, (int)e.mission.trap_x[0], (int)e.mission.trap_y[0], 0);
        t_frames(&t, 1, 0);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_AMBUSH &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_AMBUSH) == 0 &&
                        e.map_pause_hint != NULL &&
                        strcmp(e.map_pause_hint, EMU_PLAQUE_HINT_CONTINUE) == 0,
                "Y: ловушка — пауза, плашка «ЗАСАДА» [B] ПРОДОЛЖИТЬ");
        t_check(&t, strcmp(EMU_PLAQUE_T_AMBUSH, "ЗАСАДА") == 0,
                "Y: заголовок плашки — ЗАСАДА");
        t_check(&t, e.snd.events[WAH_SND_WARNING] == warn0 + 1u,
                "Y: засада — warning-звук (hulkfx_16)");
        t_check(&t, e.mission.traps_triggered == 1u, "Y: ловушка сработала один раз");
        t_check(&t, e.mission.mob_count == 0u, "Y: до [B] генокрадов нет");
        t_shot(&t, "t0100_ambush");
        /* На плашке таймер и волна стоят. */
        t0 = e.mission.time_left_ms;
        t_frames(&t, 10, 0);
        t_check(&t, e.mission.time_left_ms == t0, "Y: на плашке-паузе таймер стоит");
        /* T-0102: [C]: 1 генокрад вплотную (mission_no 1), ходьба закрыта. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.mission.ambush_active == 0u,
                "Y: T-0102 [B] плашку ЗАСАДА не снимает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_pause == 0 && e.mission.ambush_active == 1u &&
                        e.mission.ambush_left == 1u && e.mission.mob_count == 1u,
                "Y: [C] — 1 генокрад вплотную, засада активна");
        {
            int dx = (int)e.mission.mobs[0].x - (int)e.walk.x;
            int dy = (int)e.mission.mobs[0].y - (int)e.walk.y;
            if (dx < 0) {
                dx = -dx;
            }
            if (dy < 0) {
                dy = -dy;
            }
            t_check(&t, dx + dy == 1, "Y: генокрад засады — на соседнем тайле");
        }
        t_check(&t, wah_mission_walk_allowed(&e.mission) == 0,
                "Y: ходьба заблокирована, пока засадник жив");
        /* T-0102: подсказка блока, статус над бойцом, спрайт-терминатор. */
        t_check(&t, emu_melee_hint_state(&e) == 1,
                "Y: T-0102 — засада: статус ЖДИ ОКНО");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 197, 76, 206, EMU_COL_STEEL) > 0,
                "Y: T-0102 — строка «[B] - БЛОК» внизу (пиксели)");
        {
            int fx0 = wah_walk_px_x(&e.walk) - e.walk.cam_x;
            int fy0 = wah_walk_px_y(&e.walk) - e.walk.cam_y;

            t_check(&t,
                    zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                      EMU_COL_RED_BRIGHT) > 0 &&
                        zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                          EMU_COL_GOLD_BRIGHT) > 0 &&
                        zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                          EMU_COL_IRON_LIGHT) > 0 &&
                        zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                          EMU_COL_WHITE) > 0 &&
                        zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                          EMU_COL_WHITE) < 40,
                    "Y: T-0107 — спрайт Кровавый Ангел: красная броня/золото/визор/болтер");
            t_shot(&t, "t0102_block_hint");
        }
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.walk.stepping == 0, "Y: шаг в засаде не начат");
        for (k = 0; k < 60 && e.battle.parry_active == 0u; k++) {
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u,
                "Y: засадник бьёт в ближнем бою (окно [B] 0.4 с)");
        t_check(&t, emu_melee_hint_state(&e) == 2,
                "Y: T-0102 — окно: статус ЖМИ [B]!");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 197, 76, 206, EMU_COL_RED_BRIGHT) +
                            zone_color_pixels(&e, 3, 197, 76, 206, EMU_COL_WHITE) >
                        0,
                "Y: T-0102 — [B] - БЛОК мигает в окне");
        t_tap(&t, SDLK_SPACE); /* ответный удар */
        t_check(&t, e.battle.parries >= 1u && e.battle.melee_hits >= 1u,
                "Y: [B] в окно — ответный удар ближнего боя");
        (void)wah_mission_kill_mob_at(&e.mission, (int)e.mission.mobs[0].x,
                                      (int)e.mission.mobs[0].y);
        t_check(&t, e.mission.ambush_active == 0u, "Y: засадник убит — засада снята");
        t_check(&t, wah_mission_walk_allowed(&e.mission) == 1,
                "Y: ходьба снова открыта");

        /* Таймер 0 -> провал: «ВРЕМЯ ВЫШЛО — УЛЕЙ ПРОСНУЛСЯ», −50% HP, без наград. */
        t_check(&t, emu_map_start(&e, &Y_DEF) == 1, "Y: перезаход (провал по таймеру)");
        e.mission.trap_count = 0u;
        e.g.marine.hp = 80u;
        e.g.progress.missionsDone = 0u;
        req0 = e.g.progress.requisitionPoints;
        done0 = e.g.progress.missionsDone;
        e.mission.time_left_ms = 500.0;
        {
            /* T-0101: ждём кадр провала точно, чтобы проверить анти-спам [B]
             * сразу после появления плашки (< 300 мс). */
            int guard = 0;
            while (!e.mission.failed && guard++ < 60) {
                t_frames(&t, 1, 0);
            }
        }
        t_check(&t, e.mission.failed == 1u && e.mission.time_left_ms == 0.0,
                "Y: таймер 0 — провал миссии");
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_TIME_UP &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_TIME_UP) == 0 &&
                        e.map_pause_sub != NULL &&
                        strcmp(e.map_pause_sub, EMU_PLAQUE_T_TIME_UP_SUB) == 0,
                "Y: плашка «ВРЕМЯ ВЫШЛО» / «УЛЕЙ ПРОСНУЛСЯ»");
        t_check(&t, strcmp(EMU_PLAQUE_T_TIME_UP, "ВРЕМЯ ВЫШЛО") == 0 &&
                        strcmp(EMU_PLAQUE_T_TIME_UP_SUB, "УЛЕЙ ПРОСНУЛСЯ") == 0,
                "Y: текст провала — ВРЕМЯ ВЫШЛО — УЛЕЙ ПРОСНУЛСЯ");
        t_check(&t, e.g.marine.hp == 20u, "Y: T-0109 провал — боец жив, HP = min(80, 20% от 100) = 20");
        t_check(&t, e.mission.mission_done == 0u &&
                        (e.g.progress.missionsDone & 0x01u) == 0u &&
                        e.g.progress.missionsDone == done0 &&
                        e.g.progress.requisitionPoints == req0,
                "Y: провал — миссия не засчитана, наград нет");
        t_shot(&t, "t0100_time_up");
        /* T-0101: спам [B] плашку не снимает, после 300 мс [B] ПРОДОЛЖИТЬ → экран итогов. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_results == 0,
                "Y: T-0101 спам [B] — плашка ВРЕМЯ ВЫШЛО держится");
        t_plaque_c(&t);
        t_check(&t, e.map_pause == 0 && e.map_results == 1 && e.map_res_ok == 0,
                "Y: T-0101 [B] после провала — экран итогов миссии (ПРОВАЛ)");
        t_check(&t, e.map_res_time_s > 0.0 && e.map_res_hp == 20u &&
                        e.map_res_req == 0 && e.map_res_xp == 0 &&
                        e.map_res_relic == -1,
                "Y: T-0101/T-0109 итоги провала — время/HP 20, наград нет");
        t_check(&t, strcmp(EMU_RESULT_WOUND_LINE, "ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН") == 0,
                "Y: T-0109 строка сводки — ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 190, 239, 199, EMU_COL_RED_BRIGHT) > 0,
                "Y: T-0109 строка «ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН» на экране итогов");
        t_shot(&t, "t0101_results_fail");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_results == 1, "Y: T-0101 [B] на итогах провала не работает");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.map_active == 0 && e.g.state == ST_LIST &&
                        e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2,
                "Y: T-0125 [C] ДАЛЬШЕ — итоги провала → ВЫСАДКА → МИССИИ");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* T-0109: HP ниже 20% maxHP не режется — min(10, 20) = 10. */
        t_check(&t, emu_map_start(&e, &Y_DEF) == 1, "Y: перезаход (T-0109 min HP)");
        e.mission.trap_count = 0u;
        e.g.marine.hp = 10u;
        e.mission.time_left_ms = 60.0;
        {
            int guard = 0;
            while (!e.mission.failed && guard++ < 60) {
                t_frames(&t, 1, 0);
            }
        }
        t_check(&t, e.mission.failed == 1u && e.g.marine.hp == 10u,
                "Y: T-0109 провал при HP 10 — HP = min(10, 20) = 10");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* mission_no 6 -> 2 засадника (T-0139: 1/2/3/4 по номеру 1–5/6–10/11–15/16–20). */
        t_check(&t, emu_map_start(&e, &Y_DEF) == 1, "Y: перезаход (2 засадника)");
        e.mission.mission_no = 6u;
        selftest_place(&e.walk, (int)e.mission.trap_x[0], (int)e.mission.trap_y[0], 0);
        t_frames(&t, 1, 0);
        t_plaque_c(&t);
        t_check(&t, e.mission.ambush_active == 1u && e.mission.ambush_left == 2u &&
                        e.mission.mob_count == 2u,
                "Y: mission_no>=4 — 2 генокрада засады");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Y T-0100 missions (no doors, ambush, HP/AR HUD, timer/fail)=ok\n");
    }

    /* ==== A5. T-0105: цели миссий (ОСМОТРЕТЬ/ВКЛЮЧИТЬ/ОТКЛЮЧИТЬ) + брифинг ==== */
    {
        int mi;
        int i;
        int j;
        int ex;
        int on;
        int off;

        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0x3Fu;
        e.g.progress.dailyQuestProgress = 0u;
        e.g.progress.dailyQuestClaimed = 0u;
        e.g.marine.level = 35u;
        e.mission_menu_active = 0;
        e.mission_brief_active = 0;
        e.mission_cursor = 0;

        /* План целей-точек по миссиям (TZ_V8 §T-0105). */
        wah_mission_goal_plan(1, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 0 && off == 0,
                "A5: план миссии 1 — 1 точка ОСМОТРЕТЬ");
        wah_mission_goal_plan(2, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 1 && off == 0,
                "A5: план миссии 2 — ОСМОТРЕТЬ + ВКЛЮЧИТЬ");
        wah_mission_goal_plan(3, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 0 && off == 1,
                "A5: план миссии 3 — ОСМОТРЕТЬ + ОТКЛЮЧИТЬ");
        wah_mission_goal_plan(4, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 1 && off == 1, "A5: план миссии 4 — 3 точки");
        /* T-0141: шаблон плана по m % 4 на все 20 миссий. */
        wah_mission_goal_plan(5, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 0 && off == 0,
                "A5: план миссии 5 — 1 точка ОСМОТРЕТЬ (m % 4 == 1)");
        wah_mission_goal_plan(6, &ex, &on, &off);
        t_check(&t, ex == 1 && on == 1 && off == 0,
                "A5: план миссии 6 — ОСМОТРЕТЬ + ВКЛЮЧИТЬ (m % 4 == 2)");
        t_check(&t, wah_mission_goal_kind(2) == WAH_GOAL_SEAL_EXIT &&
                        wah_mission_goal_kind(3) == WAH_GOAL_OBJECT_EXIT &&
                        wah_mission_goal_kind(4) == WAH_GOAL_MARKERS_EXIT,
                "A5: основные цели миссий как были (улей/реликвия/маркеры)");

        /* Брифинг: ВЫСАДКА → МИССИИ → брифинг → [C] НАЗАД → список → [B] → [B] НАЧАТЬ → СБОР. */
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* ВЫСАДКА → список пунктов */
        t_tap(&t, SDLK_SPACE); /* пункт МИССИИ → список миссий */
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                        e.mission_cursor == 0,
                "A5: T-0125 ВЫСАДКА → МИССИИ");
        t_tap(&t, SDLK_SPACE); /* миссия 1 -> брифинг */
        t_check(&t, e.mission_brief_active == 1 && e.mission_brief_back == 1 &&
                        e.loadout_active == 0 && e.map_active == 0,
                "A5: выбор миссии -> брифинг (до старта)");
        t_frames(&t, 2, 0);
        t_shot(&t, "t0105_briefing");
        t_tap(&t, SDLK_RIGHT); /* [C] НАЗАД */
        t_check(&t, e.mission_brief_active == 0 &&
                        e.sortie_screen == 2 && e.g.state == ST_LIST,
                "A5: брифинг [C] НАЗАД -> список миссий");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1, "A5: снова брифинг");
        t_tap(&t, SDLK_SPACE); /* [B] НАЧАТЬ */
        t_check(&t, e.mission_brief_active == 0 && e.loadout_active == 1 &&
                        e.loadout_def == emu_mission_map(1),
                "A5: брифинг [B] НАЧАТЬ -> СБОР");
        e.loadout_row = 3;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_active == 1 && e.walk.def != NULL &&
                        strcmp(e.walk.def->id, "tut3") == 0,
                "A5: В БОЙ -> карта tut3");

        /* Миссия 1 (tut3): 1 цель-точка ОСМОТРЕТЬ, выход закрыт до неё. */
        t_check(&t, e.mission.goal_point_count == 1u &&
                        e.mission.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE,
                "A5: tut3 — 1 цель-точка ОСМОТРЕТЬ");
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "A5: tut3 — выход закрыт до осмотра");
        t_check(&t, wah_mission_objectives_total(&e.mission) == 1 &&
                        wah_mission_objectives_done(&e.mission) == 0,
                "A5: tut3 — HUD ЦЕЛИ 0/1");
        t_frames(&t, 1, 0);
        t_shot(&t, "t0105_hud_goals");

        /* Вход в exit до цели — «ЭВАКДВЕРЬ ЗАКРЫТ», миссия не зачтена. */
        {
            int exx = -1;
            int eyy = -1;

            for (i = 0; i < (int)e.walk.def->zone_count; i++) {
                if (e.walk.def->zones[i].kind == WAH_MAP_ZONE_EXIT) {
                    exx = (int)e.walk.def->zones[i].x;
                    eyy = (int)e.walk.def->zones[i].y;
                    break;
                }
            }
            t_check(&t, exx >= 0 && eyy >= 0, "A5: на tut3 есть exit-зона");
            selftest_place(&e.walk, exx, eyy, 0);
            t_frames(&t, 1, 0);
            t_check(&t, e.mission.mission_done == 0u && e.map_pause == 1 &&
                            e.map_pause_kind == EMU_PLAQUE_EXIT_LOCKED,
                    "A5: tut3 — exit до цели закрыт (плашка ЭВАКДВЕРЬ)");
            t_plaque_c(&t);
            t_check(&t, e.map_pause == 0, "A5: плашка снята [C]");
        }

        /* [B] на цели-точке — «ОСМОТРЕНО 1/1»... и сразу «ВЫХОД ОТКРЫТ» (цель 1
         * — только выход, основная уже выполнена). */
        st_place_near_goal(&e, 0);
        t_shot(&t, "t0105_goal_point");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[0],
                       (int)e.mission.goal_point_y[0], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission.goal_point_done_count == 1u &&
                        e.mission.goal_point_done[0] == 1u,
                "A5: tut3 — [B] на точке: осмотрено");
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_EXIT_OPEN &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, "ВЫХОД ОТКРЫТ") == 0 &&
                        e.map_pause_sub != NULL &&
                        strcmp(e.map_pause_sub,
                               "КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ") == 0,
                "A5/T-0113: tut3 — плашка ВЫХОД ОТКРЫТ / лорный результат кельи");
        t_shot(&t, "t0105_goal_done");
        t_plaque_c(&t);
        t_check(&t, wah_mission_exit_open(&e.mission) == 1,
                "A5: tut3 — после осмотра выход открыт");
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 223, 239, 235, EMU_COL_WHITE) > 0,
                "A5: HUD строка ЭВАК/ВЫХОД ОТКРЫТ внизу");
        t_shot(&t, "t0105_hud_exit_open");
        {
            int exx = -1;
            int eyy = -1;

            for (i = 0; i < (int)e.walk.def->zone_count; i++) {
                if (e.walk.def->zones[i].kind == WAH_MAP_ZONE_EXIT) {
                    exx = (int)e.walk.def->zones[i].x;
                    eyy = (int)e.walk.def->zones[i].y;
                    break;
                }
            }
            selftest_place(&e.walk, exx, eyy, 0);
            t_frames(&t, 2, 0);
            t_check(&t, e.mission.mission_done == 1u,
                    "A5: tut3 — вход в exit после осмотра завершает миссию");
        }
        t_tap(&t, SDLK_RIGHT); /* плашка done -> итоги */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* T-0141: orig4 — миссия 4 (миссия 3 — cmp01): 3 точки (ОСМОТРЕТЬ +
         * ВКЛЮЧИТЬ + ОТКЛЮЧИТЬ); плашка терминала, затем ВЫХОД ОТКРЫТ. */
        t_check(&t, emu_map_start(&e, emu_mission_map(4)) == 1,
                "A5: вход в миссию 4 (orig4)");
        t_check(&t, e.mission.goal_point_count == 3u &&
                        e.mission.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE &&
                        e.mission.goal_point_type[1] == WAH_GOAL_POINT_SWITCH_ON &&
                        e.mission.goal_point_type[2] == WAH_GOAL_POINT_SWITCH_OFF,
                "A5: orig4 — 3 точки: ОСМОТРЕТЬ + ВКЛЮЧИТЬ + ОТКЛЮЧИТЬ");
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "A5: orig4 — выход закрыт до целей");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[0],
                       (int)e.mission.goal_point_y[0], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_GOAL_POINT &&
                        strcmp(e.map_pause_title, "СЕРВИТОР-СКЛАД") == 0 &&
                        strcmp(e.map_pause_sub, "ОБНАРУЖЕН СКЛАД") == 0,
                "A5/T-0113: orig4 — плашка СЕРВИТОР-СКЛАД / ОБНАРУЖЕН СКЛАД");
        t_shot(&t, "t0105_plaque_osmotreno");
        t_plaque_c(&t);
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "A5: orig4 — после первой точки выход ещё закрыт");
        t_check(&t, wah_mission_objectives_done(&e.mission) == 1 &&
                        wah_mission_objectives_total(&e.mission) == 3,
                "A5: orig4 — HUD ЦЕЛИ 1/3");
        st_place_near_goal(&e, 1);
        t_shot(&t, "t0105_goal_terminal");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[1],
                       (int)e.mission.goal_point_y[1], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_GOAL_POINT &&
                        strcmp(e.map_pause_title, "ТЕРМИНАЛ СВЯЗИ") == 0 &&
                        strcmp(e.map_pause_sub, "КАНАЛ ОТКРЫТ") == 0,
                "A5/T-0113: orig4 — плашка ТЕРМИНАЛ СВЯЗИ / КАНАЛ ОТКРЫТ");
        t_plaque_c(&t);
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "A5: orig4 — после второй точки выход ещё закрыт");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[2],
                       (int)e.mission.goal_point_y[2], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_EXIT_OPEN &&
                        strcmp(e.map_pause_title, "ВЫХОД ОТКРЫТ") == 0 &&
                        strcmp(e.map_pause_sub, "ТОК В НОРМЕ") == 0,
                "A5/T-0113: orig4 — ТОК В НОРМЕ (генератор) и ВЫХОД ОТКРЫТ");
        t_shot(&t, "t0105_plaque_terminal");
        t_plaque_c(&t);
        t_check(&t, wah_mission_exit_open(&e.mission) == 1,
                "A5: orig4 — все цели выполнены, выход открыт");
        emu_map_stop(&e);

        /* Миссия 2 (cm1): улей + 2 точки; улей без точек выход не открывает. */
        t_check(&t, emu_map_start(&e, emu_mission_map(2)) == 1, "A5: вход в cm1");
        t_check(&t, e.mission.goal_point_count == 2u,
                "A5: cm1 — 2 цели-точки");
        t_check(&t, e.mission.goal_point_x[0] == 9u &&
                        e.mission.goal_point_y[0] == 18u,
                "A5: cm1 — точка 0 на objects[0] карты (основа objects[])");
        t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                "A5: cm1 — выход закрыт до печати и точек");
        emu_map_stop(&e);

        /* Все 6 карт кампании: точки по числу плана, на проходимых тайлах,
         * не старт/выход/цель-объект, >=8 от старта, >=2 друг от друга. */
        for (mi = 0; mi < WAH_MISSION_COUNT; mi++) {
            const wah_map_def *def = emu_mission_map(mi + 1);
            int want;

            if (def == NULL) {
                t_check(&t, 0, "A5: карта кампании найдена");
                continue;
            }
            e.g.state = ST_MAIN;
            e.page = EMU_PAGE_BRIDGE;
            t_check(&t, emu_map_start(&e, def) == 1, "A5: вход в карту кампании");
            wah_mission_goal_plan(mi + 1, &ex, &on, &off);
            want = ex + on + off;
            t_check(&t, (int)e.mission.goal_point_count == want,
                    "A5: карта — число целей-точек по плану");
            {
                int ce = 0;
                int cn = 0;
                int cf = 0;

                for (i = 0; i < (int)e.mission.goal_point_count; i++) {
                    if (e.mission.goal_point_type[i] == WAH_GOAL_POINT_EXAMINE) ce++;
                    if (e.mission.goal_point_type[i] == WAH_GOAL_POINT_SWITCH_ON) cn++;
                    if (e.mission.goal_point_type[i] == WAH_GOAL_POINT_SWITCH_OFF) cf++;
                }
                t_check(&t, ce == ex && cn == on && cf == off,
                        "A5: карта — типы целей-точек по плану");
            }
            for (i = 0; i < (int)e.mission.goal_point_count; i++) {
                int gx = (int)e.mission.goal_point_x[i];
                int gy = (int)e.mission.goal_point_y[i];
                int dx = gx - (int)e.walk.x;
                int dy = gy - (int)e.walk.y;
                char tile;

                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                tile = def->rows[gy * (int)def->width + gx];
                t_check(&t, tile != '#' && tile != '!' && tile != '^',
                        "A5: цель-точка на проходимом тайле");
                t_check(&t, wah_mission_exit_zone_hit(def, gx, gy) == 0,
                        "A5: цель-точка не в exit-зоне");
                t_check(&t, dx + dy >= WAH_MISSION_GOAL_MIN_DIST,
                        "A5: цель-точка >=8 тайлов от старта");
                t_check(&t, gx != (int)e.walk.x || gy != (int)e.walk.y,
                        "A5: цель-точка не на старте");
                for (j = 0; j < i; j++) {
                    int px = gx - (int)e.mission.goal_point_x[j];
                    int py = gy - (int)e.mission.goal_point_y[j];
                    if (px < 0) px = -px;
                    if (py < 0) py = -py;
                    t_check(&t, px + py >= WAH_MISSION_GOAL_MIN_GAP,
                            "A5: цели-точки >=2 тайлов друг от друга");
                }
            }
            t_check(&t, wah_mission_exit_open(&e.mission) == 0,
                    "A5: карта — выход закрыт до целей");
            emu_map_stop(&e);
        }
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.level = 1u;
        WAH_PRINTF("selftest: A5 T-0105 missions goals (points/briefing/exit-open/HUD)=ok\n");
    }

    /* ==== A6. T-0106: рост HP/AR с уровнем + полный рефилл на новом уровне ==== */
    {
        uint8_t sbuf[2048];
        size_t sn;
        wah_game gtmp;

        emu_init(&e, seed + 9u, NULL, 1);
        emu_finish_boot(&e);
        e.page = EMU_PAGE_BRIDGE;
        e.g.marine.rank = WAH_RANK_DEVASTATOR;
        e.g.marine.level = 1u;
        t_check(&t, wah_max_hp(&e.g.progress, &e.g.marine) == 100u &&
                        wah_max_armor(&e.g.progress, &e.g.marine) == 100u,
                "A6: ур.1 — maxHP 100, maxAR 100");
        e.g.marine.level = 6u;
        t_check(&t, wah_max_hp(&e.g.progress, &e.g.marine) == 110u &&
                        wah_max_armor(&e.g.progress, &e.g.marine) == 110u,
                "A6: ур.6 — maxHP 110, maxAR 110");
        e.g.marine.level = 35u;
        t_check(&t, wah_max_hp(&e.g.progress, &e.g.marine) == 168u &&
                        wah_max_armor(&e.g.progress, &e.g.marine) == 168u,
                "A6: ур.35 — 168/168");
        e.g.marine.rank = WAH_RANK_SCOUT;
        e.g.marine.level = 1u;
        t_check(&t, wah_max_armor(&e.g.progress, &e.g.marine) == 40u,
                "A6: скаут ур.1 — maxAR 40");
        e.g.marine.level = 5u;
        t_check(&t, wah_max_armor(&e.g.progress, &e.g.marine) == 48u,
                "A6: скаут ур.5 — maxAR 48 (40+2·4)");

        /* Рефилл вне миссии (Мостик): раненый ур.5 добирает XP до ур.6. */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.marine.rank = WAH_RANK_DEVASTATOR;
        e.g.marine.level = 5u;
        e.g.marine.xp = 650u;
        e.g.marine.hp = 30u;
        e.g.marine.armor = 10u;
        t_frames(&t, 1, 0);
        t_shot(&t, "t0106_bridge_wounded_l5");
        wah_progression_add_xp(&e.g, 200u); /* 850 → ур.6 */
        t_check(&t, e.g.marine.level == 6u && e.g.marine.hp == 110u &&
                        e.g.marine.armor == 110u,
                "A6: левелап вне миссии — HP/AR в полный максимум (110/110)");
        t_frames(&t, 1, 0);
        t_shot(&t, "t0106_bridge_levelup");
        /* Без нового уровня рефилла нет. */
        e.g.marine.hp = 50u;
        e.g.marine.armor = 20u;
        wah_progression_add_xp(&e.g, 10u);
        t_check(&t, e.g.marine.level == 6u && e.g.marine.hp == 50u &&
                        e.g.marine.armor == 20u,
                "A6: без нового уровня — HP/AR не трогаются");

        /* Сейв/лоад: уровень/текущие сохраняются, максимум считается по уровню. */
        sn = save_serialize(&e.g, sbuf, sizeof(sbuf));
        t_check(&t, sn > 0u, "A6: сейв сериализован");
        memset(&gtmp, 0, sizeof(gtmp));
        t_check(&t, save_deserialize(&gtmp, sbuf, sn) == 0 &&
                        gtmp.marine.level == 6u && gtmp.marine.hp == 50u &&
                        gtmp.marine.armor == 20u &&
                        wah_max_hp(&gtmp.progress, &gtmp.marine) == 110u &&
                        wah_max_armor(&gtmp.progress, &gtmp.marine) == 110u,
                "A6: сейв/лоад — ур.6, HP 50/110, AR 20/110");

        /* Бриф: строка «БОЕЦ: HP тек/макс AR тек/макс». */
        e.mission_brief_active = 1;
        e.mission_cursor = 0;
        t_frames(&t, 1, 0);
        t_shot(&t, "t0106_brief_hp_ar");
        e.mission_brief_active = 0;

        /* Рефилл в миссии: раненый добирает XP награды → новый уровень. */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.rank = WAH_RANK_DEVASTATOR;
        e.g.marine.level = 5u;
        e.g.marine.xp = 825u; /* T-0113: XP миссии 1 = 25 -> 850 (ур.6) */
        e.g.marine.hp = 40u;
        e.g.marine.armor = 0u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "A6: вход в миссию 1 (tut3)");
        e.g.marine.hp = 40u;
        e.g.marine.armor = 0u;
        {
            wah_mission_reward rw;

            rw.req = 0;
            rw.xp = 0;
            rw.relic = -1;
            e.mission.mission_done = 1u;
            t_check(&t, wah_mission_grant_reward(&e.mission, &e.g, &rw) == 1,
                    "A6: награда миссии выдана (XP награды → левелап)");
        }
        t_check(&t, e.g.marine.level == 6u && e.g.marine.hp == 110u &&
                        e.g.marine.armor == 110u,
                "A6: левелап в миссии — HP/AR полный максимум (110/110)");
        t_frames(&t, 1, 1);
        t_shot(&t, "t0106_mission_levelup");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.marine.level = 1u;
        WAH_PRINTF("selftest: A6 T-0106 hp/ar growth + level-up refill=ok\n");
    }

    /* ==== A7. T-0108: перерождение в Дредноута — полные HP/AR; Апотекарион
     * недоступен (−5 «плоть не лечится»), Ремонт брони (AR) доступен ==== */
    {
        uint32_t req0;
        static Emu e0; /* вернуть состояние A6: Z продолжает на том же e */

        e0 = e;

        /* 1) Перерождение: HP 0 → Дредноут Фуриозо с полными барами. */
        emu_init(&e, seed + 214u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        (void)wah_relic_unlock(&e.g.progress, 36u); /* Саркофаг Фуриозо — 100% */
        e.g.marine.rank = WAH_RANK_TERMINATOR;
        e.g.marine.level = 16u;
        e.g.marine.hp = 1u;
        e.g.marine.armor = 0u;
        e.g.marine.rage = 60u;
        e.g.state = ST_SORTIE;
        e.page = EMU_PAGE_SORTIE;
        wah_radar_start(&e.g, 2u, e.epoch);
        e.g.marine.activeActionType = WAH_ACTION_SORTIE;
        wah_combat_damage_apply(&e.g, 200u);
        t_check(&t, e.g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO,
                "A7: T-0108 перерождение — Дредноут Фуриозо");
        t_check(&t, e.g.marine.hp == 220u &&
                        e.g.marine.hp == wah_max_hp(&e.g.progress, &e.g.marine),
                "A7: T-0108 перерождение — HP полный максимум (220)");
        t_check(&t, e.g.marine.armor == 140u &&
                        e.g.marine.armor == wah_max_armor(&e.g.progress, &e.g.marine),
                "A7: T-0108 перерождение — AR полный максимум (140)");
        emu_update(&e, 16.0);
        t_check(&t, e.g.state == ST_DEATH, "A7: T-0108 сначала экран ГИБЕЛЬ");
        t_shot(&t, "t0108_rebirth_death");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_BURIAL && e.g.marine.hp == 220u &&
                        e.g.marine.armor == 140u,
                "A7: T-0108 экран погребения — HP 220 / AR 140");
        t_shot(&t, "t0108_burial_full");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN && e.g.pendingBurial == 0u &&
                        e.g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO &&
                        e.g.marine.hp == 220u && e.g.marine.armor == 140u,
                "A7: T-0108 после сводки — Мостик, Дредноут 220/140");
        t_frames(&t, 1, 0);
        /* Досье Дредноута: «САРКОФАГ: HP 220 / 220  AR 140 / 140». */
        e.g.state = ST_LIST;
        e.page = EMU_PAGE_BRIDGE;
        e.dossier_open = 1;
        t_frames(&t, 1, 0);
        t_shot(&t, "t0108_dossier_dread_full");
        e.dossier_open = 0;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* 2) Ядро: Апотекарион Дредноуту — −5, HP и реквизиция не тронуты. */
        e.g.marine.hp = 100u;
        e.g.marine.armor = 0u;
        e.g.progress.requisitionPoints = 200u;
        t_check(&t, game_ritual_apothecary_choice(&e.g, e.epoch, 10) == -5 &&
                        e.g.marine.hp == 100u &&
                        e.g.progress.requisitionPoints == 200u,
                "A7: T-0108 Апотекарион Дредноуту — −5, HP не вылечен");
        t_check(&t, game_ritual_apothecary_max_choice(&e.g) == 0,
                "A7: T-0108 Апотекарион — выбор объёма 0");
        /* 3) Ремонт брони Дредноуту доступен: +10 AR за 10 рекв. */
        req0 = e.g.progress.requisitionPoints;
        t_check(&t, game_ritual_repair_max_choice(&e.g) > 0 &&
                        game_ritual_repair_choice(&e.g, e.epoch, 10) == 0 &&
                        e.g.marine.armor == 10u &&
                        e.g.progress.requisitionPoints == req0 - 11u,
                "A7: T-0108 Ремонт брони Дредноуту — +10 AR за 11 рекв.");
        /* Библиарий-дредноут — те же правила. */
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
        e.g.marine.hp = 150u;
        e.g.marine.armor = 0u;
        req0 = e.g.progress.requisitionPoints;
        t_check(&t, game_ritual_apothecary_choice(&e.g, e.epoch, 10) == -5 &&
                        e.g.marine.hp == 150u &&
                        game_ritual_repair_choice(&e.g, e.epoch, 10) == 0 &&
                        e.g.marine.armor == 10u &&
                        e.g.progress.requisitionPoints == req0 - 11u,
                "A7: T-0108 Библиарий-дредноут: Апотекарион −5, ремонт работает");

        /* 4) UI: карточка Апотекариона у Дредноута, [B] — отказ без таймера. */
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        e.g.marine.hp = 120u;
        e.g.marine.armor = 0u;
        e.g.marine.activeActionType = WAH_ACTION_NONE;
        e.g.progress.requisitionPoints = 200u;
        e.g.state = ST_LIST;
        e.page = EMU_PAGE_RITUAL;
        e.ritual_card = 0;
        e.ritual_cursor = 1;
        t_frames(&t, 1, 0);
        t_shot(&t, "t0108_ritual_apoth_hint");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 1,
                "A7: T-0108 карточка Апотекариона открыта");
        t_frames(&t, 8, 0); /* T-0130: дождаться конца шторки перехода */
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 22, 56, 224, 165, EMU_COL_WHITE) > 0,
                "A7: T-0108 на карточке строка «АПОТЕКАРИОН: НЕДОСТУПЕН»");
        t_shot(&t, "t0108_apoth_card_dread");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.toast[0] != '\0' &&
                        strstr(e.toast, "ПЛОТЬ ДРЕДНОУТА НЕ ЛЕЧИТСЯ") != NULL &&
                        e.ritual_quick_kind == 0 && e.g.marine.hp == 120u &&
                        e.g.progress.requisitionPoints == 200u,
                "A7: T-0108 [B] Апотекарион у Дредноута — тост «ПЛОТЬ ДРЕДНОУТА НЕ ЛЕЧИТСЯ», таймер не пошёл");
        t_shot_toast(&t, "t0108_apoth_toast_dread");
        /* Ремонт у Дредноута из той же карточки — стартует. */
        e.ritual_card = 0;
        e.ritual_cursor = 0;
        e.toast[0] = '\0';
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 0 &&
                        e.ritual_repair_ar == 10,
                "A7: T-0108 карточка Ремонта у Дредноута (10 AR)");
        t_shot(&t, "t0108_repair_card_dread");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_quick_kind == 1,
                "A7: T-0108 [B] на Ремонте у Дредноута — процедура пошла");
        e.ritual_quick_kind = 0;
        e.ritual_card = 0;
        e = e0; /* состояние эмулятора — как после A6 (Z идёт на том же e) */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.toast[0] = '\0';
        e.toast_until_ms = 0.0;
        WAH_PRINTF("selftest: A7 T-0108 dread rebirth full HP/AR, apothecary -5, repair ok=ok\n");
    }

    /* ==== Z. T-0102: волны — первая через 12 с и не пустая, баннер/счётчик ==== */
    {
        uint32_t banners0;
        uint16_t kills0;
        double w0;

        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z: вход в миссию 1 (tut3)");
        e.mission.trap_count = 0u; /* засады проверяются в Y */
        w0 = e.now_ms;
        t_check(&t, e.mission.alarm == 0.0 && e.mission.alarm_mult == 1.0 &&
                        e.mission.first_wave == 1u,
                "Z: T-0140 — старт: шкала ТРЕВОГА 0, множитель 1.0");
        t_frames(&t, 60, 0); /* 2 с */
        t_check(&t, e.mission.waves_started == 0u, "Z: до 12 с волны нет");
        banners0 = e.wave_banners;
        (void)w0;
        e.mission.alarm = WAH_ALARM_MAX; /* T-0140: шкала дошла до 100 */
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.waves_started == 1u && e.mission.wave_empty == 0u,
                "Z: первая волна стартовала и не пустая (шкала ТРЕВОГА=100)");
        t_check(&t, e.mission.alarm_mult > 1.0 && e.mission.alarm == 0.0,
                "Z: после волны шкала сброшена, множитель ×1.25");
        /* T-0107: старт волны — плашка на полэкрана и пауза до [C]. */
        t_check(&t, e.wave_banners == banners0 + 1u && e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_WAVE,
                "Z: T-0107 плашка старта волны и пауза");
        t_check(&t, e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, EMU_PLAQUE_T_WAVE_FIRST) == 0,
                "Z: T-0107 заголовок «КСЕНОСЫ АТАКУЮТ»");
        t_check(&t, e.mission.wave_spawned == 0u,
                "Z: T-0107 спавн стоит на паузе плашки");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 100, 239, 132, EMU_COL_RED_BRIGHT) > 0,
                "Z: T-0107 заголовок плашки волны на экране (пиксели)");
        t_check(&t, zone_color_pixels(&e, 56, 223, 183, 239, EMU_COL_FG) > 0 ||
                        zone_color_pixels(&e, 56, 223, 183, 239,
                                          EMU_COL_GOLD_BRIGHT) > 0,
                "Z: T-0107 подсказка «[C] ПРОДОЛЖИТЬ» в нижней строке");
        t_check(&t, zone_color_pixels(&e, 0, 20, 66, 28, EMU_COL_GOLD) > 0,
                "Z: счётчик ВОЛНА/ФРАГИ в HUD (пиксели)");
        t_shot(&t, "t0107_wave_plaque");
        t_plaque_c(&t); /* [C] ПРОДОЛЖИТЬ */
        t_check(&t, e.map_pause == 0, "Z: T-0107 [C] снимает плашку волны");
        t_frames(&t, 40, 0); /* 1.3 с — спавн по одному */
        t_check(&t, e.mission.mob_count >= 1u &&
                        e.mission.wave_spawned >= 1u,
                "Z: мобы волны заспавнены");
        { /* T-0114: волна 5–6 — доспавнить всю до зачистки. */
            int guard = 0;
            while (e.mission.wave_spawned < e.mission.wave_total && guard++ < 400) {
                t_frames(&t, 1, 0);
            }
        }
        t_check(&t, e.mission.wave_spawned == e.mission.wave_total &&
                        e.mission.wave_total == (uint8_t)wah_mission_wave_size(1),
                "Z: волна заспавнена целиком (4+m/4 = 4 генокрада)");
        kills0 = e.mission.kills;
        while (e.mission.mob_count > 0u) {
            (void)wah_mission_kill_mob_at(
                &e.mission, (int)e.mission.mobs[e.mission.mob_count - 1].x,
                (int)e.mission.mobs[e.mission.mob_count - 1].y);
            e.mission.mob_count--;
        }
        t_check(&t, e.mission.kills > kills0, "Z: мобы убиваются, фраги растут");
        t_frames(&t, 3, 0);
        t_check(&t, e.mission.phase == WAH_WAVE_CLEAR ||
                        e.mission.phase == WAH_WAVE_BREATHE,
                "Z: волна зачищена");
        t_frames(&t, 78, 0); /* 2.6 с: выдох 2.5 с */
        t_check(&t, e.mission.waves_cleared == 1u &&
                        e.mission.phase == WAH_WAVE_IDLE &&
                        e.mission.alarm_mult >= 1.25 &&
                        e.mission.alarm < WAH_ALARM_MAX,
                "Z: после выдоха — IDLE, множитель ×1.25, шкала не 100");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Z T-0107 waves (first 12s non-empty, plaque+hint, HUD counter)=ok\n");
    }

    /* ==== Z2. T-0102 (часть 3-4): Апотекарион — выбор HP/время; вспышка урона,
     * «УКУС», спрайт-терминатор 4 направления ==== */
    {
        static const char Z2_ROWS[] =
            "############"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def Z2_DEF = {
            "z102", 12u, 8u, Z2_ROWS,
            1u, { { 3u, 3u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            1u, { { 10u, 6u, 2u, 1u, WAH_MAP_ZONE_EXIT } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int k;
        uint32_t flashes0;

        /* 1) Апотекарион: [A]/[C] ±10, [B] начать, время 300 с × (HP/10). */
        emu_init(&e, seed + 203u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.progress.requisitionPoints = 100u;
        e.g.marine.hp = 40u;
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 1 &&
                        e.ritual_apoth_hp == 10,
                "Z2: карточка Апотекариона — выбор 10 HP по умолчанию");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.ritual_apoth_hp == 30,
                "Z2: T-0102 [C] +10 → ЛЕЧИТЬ 30 HP");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 22, 56, 224, 100, EMU_COL_WHITE) > 0,
                "Z2: T-0103 — на карточке строка «ЛЕЧИТЬ: 30 HP (3 МИН)»");
        t_shot(&t, "t0102_apoth_choice");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.ritual_apoth_hp == 20, "Z2: T-0102 [A] -10 → 20 HP");
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер Апотекариона проверяем в ×1 */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_quick_kind == 2 && e.g.marine.hp == 40u,
                "Z2: T-0102 Апотекарион 20 HP — таймер пошёл, HP пока 40");
        t_check(&t, emu_ritual_remaining_ms(&e) > 118000.0 &&
                        emu_ritual_remaining_ms(&e) <= 120000.0,
                "Z2: T-0103 Апотекарион 20 HP — ОСТАЛОСЬ 2:00 (120 с)");
        t_skip_ms(&t, 122000.0); /* T-0141: ×1 — 120 с игры = 120 с реальных */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.g.marine.hp == 60u && e.g.progress.requisitionPoints == 88u &&
                        e.ritual_quick_kind == 0,
                "Z2: T-0116 Апотекарион +20 HP за 12 рекв. по таймеру 2 мин");
        t_check(&t, game_ritual_cooldown_left(&e.g, 1, e.epoch) == 0u,
                "Z2: T-0103 — кулдауна Апотекариона нет (вместо него время)");
        /* Ограничение: недостаёт 55 HP, есть 100 рекв. → максимум 50 HP (100 рекв). */
        e.g.marine.hp = 45u;
        e.g.progress.requisitionPoints = 100u;
        emu_advance_offline(&e, 310u);
        e.ritual_card = 0;
        e.ritual_cursor = 1;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_card == 1 && e.ritual_apoth_hp == 10,
                "Z2: карточка Апотекариона снова 10 HP");
        for (k = 0; k < 8; k++) {
            t_tap(&t, SDLK_RIGHT);
        }
        t_check(&t, e.ritual_apoth_hp == 60u,
                "Z2: T-0116 — выбор упирается в недостающее HP: 55 → 60 (шаг 10 вверх)");
        e.ritual_card = 0;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* 2) Карта: спрайт 4 направления, подсказка блока, укус → вспышка. */
        e.g.progress.missionsDone = 0u;
        t_check(&t, emu_map_start(&e, &Z2_DEF) == 1, "Z2: вход в карту z102");
        e.mission.trap_count = 0u;
        e.mission.timer_ms = 1e9; /* волны в этом тесте не нужны */
        e.mission.first_wave = 0u;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, emu_melee_hint_state(&e) == 0,
                "Z2: T-0102 — без генокрадов подсказки блока нет");
        {
            int dirs[4] = { WAH_MAP_DIR_N, WAH_MAP_DIR_E, WAH_MAP_DIR_S,
                            WAH_MAP_DIR_W };
            int d;

            for (d = 0; d < 4; d++) {
                int fx0;
                int fy0;

                selftest_place(&e.walk, 3, 3, dirs[d]);
                emu_render(&e);
                fx0 = wah_walk_px_x(&e.walk) - e.walk.cam_x;
                fy0 = wah_walk_px_y(&e.walk) - e.walk.cam_y;
                t_check(&t,
                        zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                          EMU_COL_RED_BRIGHT) > 0 &&
                            zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                              EMU_COL_GOLD_BRIGHT) > 0 &&
                            zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                              EMU_COL_IRON_LIGHT) > 0 &&
                            zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                              EMU_COL_WHITE) > 0 &&
                            zone_color_pixels(&e, fx0 - 8, fy0 - 8, fx0 + 7, fy0 + 7,
                                              EMU_COL_WHITE) < 40,
                        "Z2: T-0107 — спрайт Кровавый Ангел 16x16 на все 4 направления");
            }
            t_shot(&t, "t0102_map_sprite");
            /* 4 направления различаются кадром (не одна и та же картинка). */
            {
                uint16_t boxN[20 * 20];
                int fx0;
                int fy0;
                int i2;
                int diff = 0;

                selftest_place(&e.walk, 3, 3, WAH_MAP_DIR_N);
                emu_render(&e);
                fx0 = wah_walk_px_x(&e.walk) - e.walk.cam_x;
                fy0 = wah_walk_px_y(&e.walk) - e.walk.cam_y;
                for (i2 = 0; i2 < 20 * 20; i2++) {
                    boxN[i2] = e.fb[(fy0 - 9 + i2 / 20) * EMU_W + (fx0 - 9 + i2 % 20)];
                }
                selftest_place(&e.walk, 3, 3, WAH_MAP_DIR_E);
                emu_render(&e);
                for (i2 = 0; i2 < 20 * 20; i2++) {
                    if (boxN[i2] !=
                        e.fb[(fy0 - 9 + i2 / 20) * EMU_W + (fx0 - 9 + i2 % 20)]) {
                        diff++;
                    }
                }
                t_check(&t, diff > 20,
                        "Z2: T-0102 — спрайт поворачивается (N != E)");
            }
        }
        selftest_place(&e.walk, 3, 3, WAH_MAP_DIR_N);
        t_check(&t, wah_mission_ambush_spawn(&e.mission, 3, 3) == 1,
                "Z2: T-0102 — засадник вплотную");
        t_check(&t, emu_melee_hint_state(&e) == 1,
                "Z2: T-0102 — статус ЖДИ ОКНО");
        emu_render(&e);
        t_shot(&t, "t0102_hint_wait");
        flashes0 = e.dmg_flashes;
        /* Ждём окно [B], не жмём — генокрад кусает. */
        for (k = 0; k < 90 && e.battle.parry_active == 0u; k++) {
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u &&
                        emu_melee_hint_state(&e) == 2,
                "Z2: T-0102 — окно 0.4 с: статус ЖМИ [B]!");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 197, 76, 206, EMU_COL_RED_BRIGHT) +
                            zone_color_pixels(&e, 3, 197, 76, 206, EMU_COL_WHITE) >
                        0,
                "Z2: T-0102 — [B] - БЛОК мигает в окне");
        {
            uint16_t before = 0u;
            int guard = 0;

            emu_render(&e);
            before = e.fb[100 * EMU_W + 150];
            while (e.battle.parry_active && guard++ < 60) {
                e.battle.step_ms[0] = 0.0;
                t_pump(&t);
                emu_update(&e, t.dt);
                t.frames++;
            }
            t_check(&t, e.dmg_flashes == flashes0 + 1u &&
                            e.now_ms < e.dmg_flash_until_ms &&
                            e.now_ms > e.dmg_flash_until_ms - EMU_DMG_FLASH_MS - 100.0,
                    "Z2: T-0102 — укус: красная вспышка ~200 мс");
            t_check(&t, emu_melee_hint_state(&e) == 3,
                    "Z2: T-0102 — после окна статус УКУС");
            emu_render(&e);
            t_shot(&t, "t0102_bite_flash");
            t_check(&t, e.fb[100 * EMU_W + 150] != before,
                    "Z2: T-0102 — вспышка красит экран (пиксель изменился)");
            t_frames(&t, 12, 0); /* 0.4 с: вспышка гаснет, УКУС сходит */
            t_check(&t, e.now_ms >= e.dmg_flash_until_ms &&
                            emu_melee_hint_state(&e) >= 1,
                    "Z2: T-0102 — вспышка гаснет через ~200 мс (снова ЖДИ ОКНО)");
        }
        (void)wah_mission_kill_mob_at(&e.mission, (int)e.mission.mobs[0].x,
                                      (int)e.mission.mobs[0].y);
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Z2 T-0102 apothecary choice + flash/bite + terminator sprite=ok\n");
    }

    /* ==== Z3. T-0104: радар — луч-наведение, тусклые 50%, патроны/перезарядка,
     * только ближний бой ==== */
    {
        int k;

        emu_init(&e, seed + 204u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z3: T-0104 — вылазка стартовала (Скаут)");
        /* Магазин из СБОРа: у Скаута по умолчанию дробовик — 8 патронов. */
        t_check(&t, e.g.radar.melee_only == 0u && e.g.radar.ammo_max == 8u &&
                        e.g.radar.ammo == 8u && e.g.radar.reload_ms == 2300u,
                "Z3: T-0104/T-0111 — магазин из СБОРа: дробовик 8/8, перезарядка 2.3 с");
        /* Магазины по стволам из TZ_V7 §T-0104. */
        t_check(&t, wah_combat_ammo_max(WAH_W_BOLTER) == 30u &&
                        wah_combat_ammo_max(WAH_W_STORM_BOLTER) == 40u &&
                        wah_combat_ammo_max(WAH_W_HEAVY_BOLTER) == 60u &&
                        wah_combat_ammo_max(WAH_W_PLASMA_PISTOL) == 20u &&
                        wah_combat_ammo_max(WAH_W_BOLT_PISTOL) == 12u,
                "Z3: T-0104 — магазины: болтер 30, штормболтер 40, тяж. 60, плазма 20, пистолет 12");
        t_check(&t, wah_combat_reload_ms(WAH_W_BOLTER) == 2300u &&
                        wah_combat_reload_ms(WAH_W_HEAVY_BOLTER) == 3400u,
                "Z3: T-0104/T-0111 — перезарядка 2.3 с / тяжёлый болтер 3.4 с");

        /* 1) Стрельба только по лучу (T-0124: без крестика — холостой). */
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 200u; /* цель вне сектора ±22° (T-0111) */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u && e.g.radar.heat == 8u &&
                        e.g.radar.ammo == 7u && wah_combat_aim_target(&e.g) == -1,
                "Z3: T-0149 — вне луча крестика нет: выстрел в пустоту (hp цела, −1 патрон, +жар)");
        radar_aim(&e, 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 30u,
                "Z3: T-0104 — в луче (сектор ±22°, T-0111) выстрел бьёт по цели");

        /* 2) Яркий блип — 100% попаданий (5 выстрелов, ни одного промаха). */
        {
            uint16_t missed0 = e.g.radar.missed;
            uint16_t hp0;

            clear_radar_blips(&e.g);
            set_blip(&e.g, 0, WAH_BLIP_SWARM, 0u, 500u, 90u, 1u, 0u);
            e.g.radar.blip_count = 1u;
            e.g.radar.heat = 0u;
            hp0 = e.g.radar.blips[0].hp;
            for (k = 0; k < 5; k++) {
                radar_aim(&e, 0);
                e.g.radar.heat = 0u;
                e.g.radar.blips[0].lit = 1u;
                e.g.radar.blips[0].lit_age_ms = 0u;
                t_tap(&t, SDLK_SPACE);
            }
            t_check(&t, e.g.radar.missed == missed0 &&
                            e.g.radar.blips[0].hp < hp0,
                    "Z3: T-0104 — яркий блип: 5/5 попаданий, промахов нет");

            /* 3) Тусклый (только ауспексом) — шанс 50%, промах = missed++ без урона. */
            clear_radar_blips(&e.g);
            set_blip(&e.g, 0, WAH_BLIP_SWARM, 0u, 900u, 90u, 0u, 99999u);
            e.g.radar.blip_count = 1u;
            e.g.radar.heat = 0u;
            missed0 = e.g.radar.missed;
            for (k = 0; k < 24; k++) {
                radar_aim(&e, 0);
                e.g.radar.auspex_ms = 3000u; /* тусклый виден ауспексом */
                e.g.radar.heat = 0u;
                e.g.radar.blips[0].lit = 0u;
                e.g.radar.blips[0].lit_age_ms = 99999u;
                t_tap(&t, SDLK_SPACE);
            }
            {
                uint16_t miss = (uint16_t)(e.g.radar.missed - missed0);
                t_check(&t, miss > 0u && miss < 24u,
                        "Z3: T-0104 — тусклый блип: часть выстрелов мимо (~50%)");
                t_check(&t, e.g.radar.blips[0].hp < 900u && e.g.radar.blips[0].hp > 0u,
                        "Z3: T-0104 — тусклый: попадания наносят урон, промахи hp не трогают");
            }
        }

        /* 4) Магазин: 8 выстрелов → 0 → ПЕРЕЗАРЯДКА 2.3 с, стрельба стоп.
         * T-0124: выстрелы — только по цели в луче. */
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.jammed = 0u;
        e.g.radar.jam_clicks = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 10000u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        for (k = 0; k < 8; k++) {
            e.g.radar.heat = 0u;
            e.g.radar.beam_angle = 90u;
            e.g.radar.blips[0].lit = 1u;
            e.g.radar.blips[0].lit_age_ms = 0u;
            t_tap(&t, SDLK_SPACE);
        }
        t_check(&t, e.g.radar.ammo == 0u && e.g.radar.reload_until_ms > e.g.radar.elapsed_ms,
                "Z3: T-0104 — магазин 0 → пошла ПЕРЕЗАРЯДКА");
        {
            double el0 = e.g.radar.elapsed_ms;
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.ammo == 0u && e.g.radar.elapsed_ms == el0,
                    "Z3: T-0104 — во время перезарядки выстрела нет");
            t_check(&t, strstr(e.flash_text, "ПЕРЕЗАРЯДКА") != NULL,
                    "Z3: T-0104 — вспышка ПЕРЕЗАРЯДКА");
        }
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 198, 60, 206, EMU_COL_FG) +
                            zone_color_pixels(&e, 3, 198, 60, 206, EMU_COL_GOLD_BRIGHT) +
                            zone_color_pixels(&e, 3, 198, 60, 206, EMU_COL_RED_BRIGHT) >
                        0,
                "Z3: T-0104/T-0111 — HUD: строка патронов «ПАТР.» под баром ЖАР (мигает)");
        t_shot(&t, "t0104_reload");
        t_frames(&t, 150, 0); /* 2.5 с; T-0111: перезарядка 2.3 с */
        t_check(&t, e.g.radar.ammo == e.g.radar.ammo_max &&
                        e.g.radar.reload_until_ms == 0u,
                "Z3: T-0104/T-0111 — через 2.5 с магазин снова полный");

        /* 5) Перегрев: сброс клина [A] + перезарядка. */
        wah_combat_radar_loadout(&e.g, WAH_W_BOLTER);
        t_check(&t, e.g.radar.ammo_max == 30u && e.g.radar.reload_ms == 2300u,
                "Z3: T-0104/T-0111 — СБОР болтера: 30 патронов, перезарядка 2.3 с");
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.jammed = 0u;
        e.g.radar.jam_clicks = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 10000u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.heat = 95u;
        e.g.radar.ammo = 10u;
        e.g.radar.reload_until_ms = 0u;
        t_tap(&t, SDLK_SPACE); /* выстрел по цели (T-0124): 95+8 → перегрев */
        t_check(&t, e.g.radar.jammed == 1u && e.g.radar.heat == 100u,
                "Z3: T-0104 — перегрев 100 → КЛИН");
        for (k = 0; k < (int)wah_combat_jam_clear(&e.g); k++) {
            t_tap(&t, SDLK_LEFT);
        }
        t_check(&t, e.g.radar.jammed == 0u && e.g.radar.heat == 0u &&
                        e.g.radar.ammo == 0u &&
                        e.g.radar.reload_until_ms ==
                            e.g.radar.elapsed_ms + e.g.radar.reload_ms,
                "Z3: T-0104/T-0111 — сброс перегрева [A] → добавлена перезарядка (2.3 с)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.ammo == 0u, "Z3: T-0104 — после сброса перегрева стрельбы нет");
        t_frames(&t, 150, 0);
        t_check(&t, e.g.radar.ammo == 30u,
                "Z3: T-0104/T-0111 — после сброса перегрева магазин 30/30");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 3, 198, 60, 206, EMU_COL_FG) > 0,
                "Z3: T-0111 — HUD: «ПАТР 30/30» под баром ЖАР");
        t_shot(&t, "t0104_ammo_hud");

        /* 6) Только ближний бой (в СБОРе нет ranged). */
        wah_combat_radar_loadout(&e.g, -1);
        t_check(&t, e.g.radar.melee_only == 1u && e.g.radar.ammo_max == 0u,
                "Z3: T-0104 — без ствола в СБОРе: стрельбы нет (melee-only)");
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.heat = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 90u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u && e.g.radar.heat == 0u,
                "Z3: T-0104 — ББ: по дальнему блипу (даже под лучом) стрельбы нет");
        e.g.radar.blips[0].ring = (uint8_t)(e.g.radar.rings - 1u); /* ближнее кольцо */
        e.g.radar.beam_angle = 200u; /* T-0134 доп.: ring 1 — мили-цель, не крестик */
        e.g.radar.heat = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == -1,
                "Z3: T-0134 — ББ (melee-only): крестика нет никогда");
        t_check(&t, wah_combat_melee_target(&e.g) == 0,
                "Z3: T-0134 — ББ: вплотную — мили-цель ([B] = мили-удар)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 30u && e.g.radar.heat == 0u,
                "Z3: T-0134 — ББ: [B] по вплотную — мили-удар (урон прошёл, нагрева нет)");
        emu_render(&e);
        {
            int nb = 0;
            int x;
            int y;
            for (y = 198; y <= 206; y++) {
                for (x = 3; x <= 30; x++) {
                    if (e.fb[y * EMU_W + x] != EMU_COL_BG) {
                        nb++;
                    }
                }
            }
            t_check(&t, nb > 0,
                    "Z3: T-0104 — HUD: в ближнем бою вместо патронов надпись «МЕЧ»");
        }
        t_shot(&t, "t0104_melee");
        WAH_PRINTF("selftest: Z3 T-0104 radar beam/dim50/ammo/reload/melee-only=ok\n");
    }

    /* ==== Z4. T-0103: лечение/ремонт — выбор объёма, 60 с за 10 HP/AR,
     * потолок 3600 с, кулдауна нет; таймер остатка ==== */
    {
        emu_init(&e, seed + 205u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.progress.requisitionPoints = 200u;
        e.g.marine.armor = 10u; /* скаут: макс. броня 40 */
        e.g.marine.hp = 100u;
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → ST_LIST (РИТУАЛ) */
        t_tap(&t, SDLK_SPACE); /* [B] — карточка РЕМОНТА (cursor 0) */
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 0 &&
                        e.ritual_repair_ar == 10,
                "Z4: T-0103 — карточка РЕМОНТА, выбор 10 AR по умолчанию");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.ritual_repair_ar == 30, "Z4: T-0103 [C] +10 → РЕМОНТ 30 AR");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 22, 56, 224, 100, EMU_COL_WHITE) > 0,
                "Z4: T-0103 — на карточке строка «РЕМОНТ: 30 AR (3 МИН)»");
        t_shot(&t, "t0103_repair_choice");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.ritual_repair_ar == 20, "Z4: T-0103 [A] -10 → 20 AR");
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер Ремонта проверяем в ×1 */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_quick_kind == 1 && e.g.marine.armor == 10u,
                "Z4: T-0103 — ремонт 20 AR: таймер пошёл, броня пока 10");
        t_check(&t, emu_ritual_remaining_ms(&e) > 118000.0 &&
                        emu_ritual_remaining_ms(&e) < 120001.0,
                "Z4: T-0103 — на 20 AR осталось 2:00 (120 с)");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 20, 148, 220, 164, EMU_COL_WHITE) > 0,
                "Z4: T-0103 — таймер остатка на экране ритуала");
        t_shot(&t, "t0103_repair_timer");
        t_skip_ms(&t, 122000.0); /* T-0141: ×1 — 120 с игры = 120 с реальных */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.g.marine.armor == 30u &&
                        e.g.progress.requisitionPoints == 188u &&
                        e.ritual_quick_kind == 0,
                "Z4: T-0116 — ремонт +20 AR за 12 рекв. по таймеру 2 мин");
        t_check(&t, game_ritual_cooldown_left(&e.g, 0, e.epoch) == 0u &&
                        game_ritual_repair_choice(&e.g, e.epoch, 10) == 0 &&
                        e.g.marine.armor == 40u,
                "Z4: T-0103 — кулдауна нет: новый ремонт сразу");
        t_check(&t, game_ritual_apothecary_sec(NULL, 10) == 60u &&
                        game_ritual_apothecary_sec(NULL, 100) == 600u &&
                        game_ritual_apothecary_sec(NULL, 600) == 3600u &&
                        game_ritual_apothecary_sec(NULL, 1000) == 3600u &&
                        game_ritual_repair_sec(NULL, 30) == 180u &&
                        game_ritual_repair_sec(NULL, 600) == 3600u,
                "Z4: T-0103 — 60 с за 10 HP/AR и потолок 3600 с");
        e.g.marine.hp = 40u;
        e.g.progress.requisitionPoints = 100u;
        t_check(&t, game_ritual_apothecary_choice(&e.g, e.epoch, 10) == 0 &&
                        e.g.marine.hp == 50u &&
                        game_ritual_apothecary_choice(&e.g, e.epoch, 10) == 0 &&
                        e.g.marine.hp == 60u,
                "Z4: T-0103 — Апотекарион: два лечения подряд без отката");
        WAH_PRINTF("selftest: Z4 T-0103 heal/repair volume, 60s/10, cap 3600, no cooldown=ok\n");
    }

    /* ==== Z5. T-0103 (доп. 23.12): во время процедуры активности закрыты —
     * «ЗАНЯТ: АПОТЕКАРИОН (01:25)»; на Мостике строка «АПОТЕКАРИОН · 01:25» ==== */
    {
        char bl[48];
        emu_init(&e, seed + 206u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.progress.requisitionPoints = 200u;
        e.g.marine.hp = 40u;
        e.g.marine.armor = 20u;
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → ST_LIST (РИТУАЛ) */
        t_tap(&t, SDLK_RIGHT); /* cursor 1 — АПОТЕКАРИОН */
        t_tap(&t, SDLK_SPACE); /* карточка */
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 1 &&
                        e.ritual_apoth_hp == 10,
                "Z5: T-0103 — карточка АПОТЕКАРИОНА (10 HP)");
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер процедуры проверяем в ×1 */
        t_tap(&t, SDLK_SPACE); /* НАЧАТЬ → таймер 60 с */
        t_check(&t, e.ritual_quick_kind == 2 && emu_ritual_active_kind(&e) == 2,
                "Z5: T-0103 — Апотекарион запущен (kind=2)");
        t_check(&t, emu_busy_line(&e, bl, sizeof(bl)) == 1 &&
                        strcmp(bl, "ЗАНЯТ: АПОТЕКАРИОН (01:00)") == 0,
                "Z5: T-0103 — строка «ЗАНЯТ: АПОТЕКАРИОН (01:00)»");

        /* Мостик: одна строка с обратным отсчётом «АПОТЕКАРИОН · 01:00». */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 104, 148, 232, 158,
                                      EMU_COL_GOLD_BRIGHT) > 0,
                "Z5: T-0103 — на Мостике строка «АПОТЕКАРИОН · 01:00»");
        t_shot(&t, "t0103_bridge_busy");

        /* [B] на Мостике — миссии недоступны, тост «ЗАНЯТ: ...». */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_menu_active == 0 && e.g.state == ST_MAIN &&
                        strstr(e.toast, "ЗАНЯТ: АПОТЕКАРИОН") != NULL,
                "Z5: T-0103 — Мостик [B] во время процедуры → «ЗАНЯТ: АПОТЕКАРИОН»");
        /* Высадка/поисковые — недоступны. */
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN &&
                        strstr(e.toast, "ЗАНЯТ: АПОТЕКАРИОН") != NULL,
                "Z5: T-0103 — ВЫСАДКА [B] во время процедуры заблокирована");
        /* Список миссий (ВЫСАДКА → МИССИИ) — брифинг не открывается. */
        e.g.state = ST_LIST;
        e.page = EMU_PAGE_SORTIE;
        e.sortie_screen = 2;
        e.mission_cursor = 0;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 0 &&
                        strstr(e.toast, "ЗАНЯТ: АПОТЕКАРИОН") != NULL,
                "Z5: T-0103 — миссия кампании во время процедуры заблокирована");
        /* Список высадки — экран миссий не открывается. */
        e.page = EMU_PAGE_SORTIE;
        e.sortie_screen = 0;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.sortie_screen == 0 &&
                        strstr(e.toast, "ЗАНЯТ: АПОТЕКАРИОН") != NULL,
                "Z5: T-0103 — поисковая/зачистка во время процедуры заблокированы");
        /* Ритуалы — карточка не открывается. */
        e.page = EMU_PAGE_RITUAL;
        e.ritual_card = 0;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_card == 0 &&
                        strstr(e.toast, "ЗАНЯТ: АПОТЕКАРИОН") != NULL,
                "Z5: T-0103 — ритуал во время процедуры заблокирован");
        /* Экран высадки — плашка «ЗАНЯТ: ...» (не сухое «БОЕЦ ЗАНЯТ»). */
        e.page = EMU_PAGE_SORTIE;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 10, 176, 230, 194,
                                      EMU_COL_GOLD_BRIGHT) > 0,
                "Z5: T-0103 — на экране высадки плашка «ЗАНЯТ: ...»");
        t_shot(&t, "t0103_sortie_busy");

        /* Процедура завершилась — активности снова доступны. */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.toast[0] = '\0';
        t_skip_ms(&t, 61000.0); /* T-0141: ×1 — 60 с игры = 60 с реальных */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.hp == 50u &&
                        emu_busy_line(&e, bl, sizeof(bl)) == 0,
                "Z5: T-0103 — процедура завершена (+10 HP), боец свободен");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_menu_active == 0 && e.mission_brief_active == 0 &&
                        e.g.state == ST_LIST && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 1,
                "Z5: T-0130 — после процедуры [B] на Мостике миссии не открывает (подэкран ДОСЬЕ)");

        /* Ремонт — та же блокировка и своя строка «ЗАНЯТ: РЕМОНТ (01:00)». */
        e.dossier_open = 0;
        e.g.state = ST_MAIN;
        e.g.marine.armor = 20u;
        e.page = EMU_PAGE_RITUAL;
        e.ritual_cursor = 0;
        e.ritual_card = 0;
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → ST_LIST */
        t_tap(&t, SDLK_SPACE); /* карточка РЕМОНТА (cursor 0) */
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер процедуры проверяем в ×1 */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.ritual_quick_kind == 1 &&
                        emu_busy_line(&e, bl, sizeof(bl)) == 1 &&
                        strcmp(bl, "ЗАНЯТ: РЕМОНТ (01:00)") == 0,
                "Z5: T-0103 — «ЗАНЯТ: РЕМОНТ (01:00)»");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 104, 148, 232, 158,
                                      EMU_COL_GOLD_BRIGHT) > 0,
                "Z5: T-0103 — на Мостике строка «РЕМОНТ · 01:00»");
        t_shot(&t, "t0103_bridge_repair_busy");
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_skip_ms(&t, 61000.0); /* T-0141: ×1 — 60 с игры = 60 с реальных */
        t_check(&t, e.ritual_quick_kind == 0 && e.g.marine.armor == 30u,
                "Z5: T-0103 — ремонт завершён (+10 AR), боец свободен");
        WAH_PRINTF("selftest: Z5 T-0103 busy lock + bridge countdown=ok\n");
    }

    /* ==== Z6. T-0107: маркеры, автобой болтером, смерть на карте, иконки ==== */
    {
        static const char Z6_ROWS[] =
            "############"
            "#..........#"
            "#..!.......#"
            "#..........#"
            "#....^.....#"
            "#..........#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def Z6_DEF = {
            "t107", 12u, 9u, Z6_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            1u, { { 2u, 6u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } },
            1u, { { 4u, 1u, 0u } },
            0u
        };
        const int T = WAH_MAP_TILE;
        int k;
        int ox;
        int oy;
        uint32_t shots0;

        /* 1) Маркеры: декоративные объекты/'!'/'^' в миссии «найти выход» не
         * рисуются; в миссии «запечатать улей» крест '!' на месте. */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.rank = WAH_RANK_TACTICAL;
        e.g.marine.level = 1u;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, st_map_start(&e, &Z6_DEF) == 1, "Z6: вход в карту t107");
        t_check(&t, wah_mission_init(&e.mission, &Z6_DEF, 1, 7u) == 1,
                "Z6: миссия 1 (найти выход)");
        wah_mission_setup_goals(&e.mission, (int)e.walk.x, (int)e.walk.y);
        t_check(&t, e.mission.goal == WAH_GOAL_EXIT, "Z6: цель миссии 1 — выход");
        emu_render(&e);
        ox = 2 * T + T / 2 - e.walk.cam_x;
        oy = 6 * T + T / 2 - e.walk.cam_y;
        t_check(&t,
                zone_color_pixels(&e, ox - 6, oy - 6, ox + 6, oy + 6,
                                  EMU_COL_GOLD_BRIGHT) == 0,
                "Z6: T-0107 декоративный объект-маркер не рисуется");
        ox = 3 * T + T / 2 - e.walk.cam_x;
        oy = 2 * T + T / 2 - e.walk.cam_y;
        t_check(&t,
                zone_color_pixels(&e, ox - 6, oy - 6, ox + 6, oy + 6,
                                  EMU_COL_GOLD_BRIGHT) == 0,
                "Z6: T-0107 '!' не рисуется в миссии без печати улья");
        ox = 5 * T + T / 2 - e.walk.cam_x;
        oy = 4 * T + T / 2 - e.walk.cam_y;
        t_check(&t,
                zone_color_pixels(&e, ox - 6, oy - 6, ox + 6, oy + 6,
                                  EMU_COL_RED) == 0,
                "Z6: T-0107 '^' (опасность) не рисуется");
        /* Миссия 2 «запечатать улей» — крест '!' золотой на месте. */
        t_check(&t, wah_mission_init(&e.mission, &Z6_DEF, 2, 3u) == 1,
                "Z6: миссия 2 (запечатать улей)");
        t_check(&t, e.mission.goal == WAH_GOAL_SEAL_EXIT, "Z6: цель миссии 2 — улей");
        emu_render(&e);
        ox = 3 * T + T / 2 - e.walk.cam_x;
        oy = 2 * T + T / 2 - e.walk.cam_y;
        t_check(&t,
                zone_color_pixels(&e, ox - 6, oy - 6, ox + 6, oy + 6,
                                  EMU_COL_GOLD_BRIGHT) > 0,
                "Z6: T-0107 в миссии-печати '!' нарисован");

        /* 2) Иконка генокрада — фиолетовый кружок r=3 (как на радаре), не квадрат. */
        e.mission.mob_count = 0u;
        bt_put(&e, 0, 6, 2);
        emu_render(&e);
        ox = 6 * T + T / 2 - e.walk.cam_x;
        oy = 2 * T + T / 2 - e.walk.cam_y;
        t_check(&t, e.fb[oy * EMU_W + (ox - 3)] == EMU_COL_PURPLE &&
                        e.fb[oy * EMU_W + (ox + 3)] == EMU_COL_PURPLE &&
                        e.fb[(oy - 3) * EMU_W + ox] == EMU_COL_PURPLE &&
                        e.fb[(oy + 3) * EMU_W + (ox + 3)] != EMU_COL_PURPLE,
                "Z6: T-0107 генокрад — фиолетовый кружок r=3, не квадрат");
        selftest_place(&e.walk, 4, 4, WAH_MAP_DIR_E);
        emu_render(&e);
        t_shot(&t, "t0107_map_icons");
        t_check(&t, e.walk.x == 4u && e.walk.y == 4u, "Z6: боец для скрина иконок");
        {
            static const int z6dirs[4] = { WAH_MAP_DIR_N, WAH_MAP_DIR_E,
                                           WAH_MAP_DIR_S, WAH_MAP_DIR_W };
            int d;

            for (d = 0; d < 4; d++) {
                selftest_place(&e.walk, 4, 4, z6dirs[d]);
                emu_render(&e);
                t_shot(&t, "t0107_sprite");
            }
        }

        /* 3) Автобой болтером: Тактик с болтером, старт волны — ствол заряжен,
         *    цель в 2–4 тайлах по прямой с LOS → выстрел сразу. */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.rank = WAH_RANK_TACTICAL;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, emu_loadout_open(&e, &Z6_DEF) == 1, "Z6: СБОР перед картой t107");
        t_check(&t, e.loadout.w[WAH_LSLOT_MAIN] == WAH_W_BOLTER,
                "Z6: T-0107 Тактик — БОЛТЕР в СБОРе");
        e.loadout_row = 3;
        t_tap(&t, SDLK_SPACE); /* [B] В БОЙ */
        t_check(&t, e.map_active == 1 && e.battle.use_loadout == 1u &&
                        e.battle.w_range == WAH_BATTLE_RANGE_TILES,
                "Z6: T-0107 карта с болтером, дальность 3 (T-0115)");
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.mission_no = 1u;
        e.mission.alarm = WAH_ALARM_MAX; /* T-0140 */
        e.mission.first_wave = 1u;
        e.mission.mob_count = 0u;
        t_frames(&t, 4, 0);
        t_check(&t, e.map_pause == 1 && e.map_pause_kind == EMU_PLAQUE_WAVE,
                "Z6: T-0107 волна — плашка-пауза");
        t_plaque_c(&t);
        shots0 = e.battle.shots;
        {
            uint8_t mx[16];
            uint8_t my[16];
            int known = 0;
            int j;

            for (j = 0; j < 16; j++) {
                mx[j] = 0u;
                my[j] = 0u;
            }
            for (k = 0; k < 300; k++) { /* спавн всей волны -> HUNT */
                t_pump(&t);
                emu_update(&e, t.dt);
                t.frames++;
                while (known < (int)e.mission.mob_count && known < 16) {
                    mx[known] = e.mission.mobs[known].x;
                    my[known] = e.mission.mobs[known].y;
                    known++;
                }
                for (j = 0; j < known; j++) { /* держим на спавн-тайлах */
                    e.mission.mobs[j].x = mx[j];
                    e.mission.mobs[j].y = my[j];
                    e.battle.step_ms[j] = 0.0;
                }
                if (k >= 20 && e.mission.phase == WAH_WAVE_HUNT &&
                    wah_battle_aim_active(&e.battle) == 1u) {
                    break;
                }
            }
        }
        t_check(&t, e.mission.mob_count >= 1u, "Z6: T-0107 волна заспавнена");
        t_check(&t, e.mission.phase == WAH_WAVE_HUNT &&
                        wah_battle_aim_active(&e.battle) == 1u,
                "Z6: T-0107 цель 2–4 тайла с LOS — ползунок в прицеле");
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1, "Z6: T-0107 [B] — выстрел");
        t_check(&t, e.battle.shots > shots0,
                "Z6: T-0107 ручной выстрел болтером по цели 2–4 тайла с LOS");
        {
            int mdx = (int)e.mission.mobs[0].x - (int)e.walk.x;
            int mdy = (int)e.mission.mobs[0].y - (int)e.walk.y;
            if (mdx < 0) {
                mdx = -mdx;
            }
            if (mdy < 0) {
                mdy = -mdy;
            }
            t_check(&t, mdx + mdy >= 2 && mdx + mdy <= 3,
                    "Z6: T-0107 цель выстрела — 2–3 тайла по прямой (T-0115)");
        }
        /* Скрин выстрела: боец и цель вне HUD. */
        selftest_place(&e.walk, 2, 2, WAH_MAP_DIR_E);
        e.mission.mob_count = 0u;
        bt_put(&e, 0, 5, 2);
        e.battle.hp[0] = 500u;
        shots0 = e.battle.shots;
        for (k = 0; k < 120; k++) { /* HUNT + цель в прицеле */
            e.mission.mobs[0].x = 5u;
            e.mission.mobs[0].y = 2u;
            e.battle.step_ms[0] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
            if (k >= 20 && e.mission.phase == WAH_WAVE_HUNT &&
                wah_battle_aim_active(&e.battle) == 1u) {
                break;
            }
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 1,
                "Z6: T-0107 [B] — выстрел для скрина");
        t_check(&t, e.battle.shots > shots0 && e.battle.shot_flash_ms > 0.0,
                "Z6: T-0107 выстрел болтера — луч на экране");
        t_shot(&t, "t0107_bolter_fire");

        /* 4) Генокрад вплотную больше не глушит ствол: бьёт дальнего. */
        e.mission.mob_count = 0u;
        bt_put(&e, 0, 2, 1); /* соседний тайл — мили-зона */
        bt_put(&e, 1, 5, 1); /* 3 тайла по прямой — дальняя цель */
        e.battle.hp[0] = 500u;
        e.battle.hp[1] = 500u;
        shots0 = e.battle.shots;
        for (k = 0; k < 80; k++) {
            e.mission.mobs[0].x = 2u;
            e.mission.mobs[0].y = 1u;
            e.mission.mobs[1].x = 5u;
            e.mission.mobs[1].y = 1u;
            e.battle.step_ms[0] = 0.0;
            e.battle.step_ms[1] = 0.0;
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, t_fire(&t, WAH_AIM_IDEAL) == 0 && e.battle.shots == shots0 &&
                        e.battle.hp[1] == 500u && e.battle.hp[0] == 500u,
                "Z6: T-0107 вплотную враг — мили-зона, [B] по дальнему не стреляет");

        /* 5) Смерть HP 0 в миссии: сразу гибель/ГИБЕЛЬ, конец миссии; огромный
         *    урон не переполняет uint16 (не «49 HP»); без Дредноута; таймер не
         *    пишет провал; миссия не засчитана. */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.rank = WAH_RANK_TACTICAL;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, st_map_start(&e, &Z6_DEF) == 1, "Z6: карта для смерти");
        t_check(&t, wah_mission_init(&e.mission, &Z6_DEF, 1, 9u) == 1,
                "Z6: миссия для смерти");
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.timer_ms = 100000.0;
        e.mission.mobs[0].alive = 0u;
        e.mission.mob_count = 0u;
        e.g.marine.hp = 50u;
        e.g.marine.armor = 0u;
        wah_combat_damage_apply(&e.g, 42949673u); /* *100 переполнило бы uint32 */
        t_check(&t, e.g.pendingDeath == 1u &&
                        e.g.deathCause == WAH_DEATH_SORTIE,
                "Z6: T-0107 огромный урон не переполняет uint16 — гибель");
        for (k = 0; k < 3; k++) {
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.map_active == 0 && e.g.state == ST_DEATH,
                "Z6: T-0107 смерть — конец миссии и экран ГИБЕЛЬ");
        t_check(&t, e.g.marine.rank == WAH_RANK_SCOUT,
                "Z6: T-0107 без перерождения в Дредноута (новый Скаут)");
        t_check(&t, e.g.progress.missionsDone == 0u && e.mission.failed == 0u,
                "Z6: T-0107 миссия не засчитана, провала по таймеру нет");
        t_check(&t, e.g.marine.hp > 0u &&
                        e.g.marine.hp <= wah_max_hp(&e.g.progress, &e.g.marine),
                "Z6: T-0107 новый боец — HP в пределах максимума (не 320)");
        t_shot(&t, "t0107_death_mission");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Z6 T-0107 markers/bolter autofire/mission death/icons=ok\n");
    }

    /* ==== Z7. T-0110: рамка-когитатор поверх миссии + зум карты 19 px ==== */
    {
        static const char Z7_ROWS[] =
            "############"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "#..........#"
            "############";
        static const wah_map_def Z7_DEF = {
            "t110", 12u, 9u, Z7_ROWS,
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        int k;
        int x;
        int y;
        int opaque = 0;
        int transp = 0;
        int drawn = 0;
        int hits = 0;

        /* 1) Ассет: 240x240, окно 31..209 x 31..210 прозрачное (32220 px),
         * бордюр 25380 px — считаем по RLE, без картинки. */
        t_check(&t, wah_frame_gothic_a.w == 240 && wah_frame_gothic_a.h == 240 &&
                        wah_frame_gothic_a.transparent == 15,
                "Z7: T-0110 рамка готик-A 240x240, прозрачный индекс 15");
        for (k = 0; k + 1 < (int)wah_frame_gothic_a.rle_len; k += 2) {
            int n = (int)wah_frame_gothic_a.rle[k];
            if (wah_frame_gothic_a.rle[k + 1] == wah_frame_gothic_a.transparent) {
                transp += n;
            } else {
                opaque += n;
            }
        }
        t_check(&t, opaque == 25380 && transp == 32220,
                "Z7: T-0110 рамка: бордюр 25380 px, окно 32220 px");
        t_check(&t, frame_pixel_at(&wah_frame_gothic_a, 120, 120) == 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 15, 15) != 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 120, 31) == 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 120, 30) != 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 120, 210) == 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 120, 211) != 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 209, 120) == 0xFFFFu &&
                        frame_pixel_at(&wah_frame_gothic_a, 210, 120) != 0xFFFFu,
                "Z7: T-0110 окно 31..209 x 31..210 прозрачно, бордюр вокруг непрозрачен");
        t_check(&t, WAH_MAP_TILE == 19 && WAH_MAP_VIEW == 13 &&
                        WAH_MAP_VIEW_PX == 247 && WAH_MAP_VIEW_PX >= EMU_W,
                "Z7: T-0110 доп.: зум +20% — тайл 19 px, вид 13 тайлов (247 px)");

        /* 2) Экран миссии: карта (12x9 -> cam 0) -> рамка -> HUD. */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.rank = WAH_RANK_TACTICAL;
        e.g.marine.level = 1u;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, st_map_start(&e, &Z7_DEF) == 1, "Z7: T-0110 вход в карту t110");
        t_check(&t, wah_mission_init(&e.mission, &Z7_DEF, 1, 11u) == 1,
                "Z7: T-0110 миссия на выход");
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.mob_count = 0u;
        e.mission.mobs[0].alive = 0u;
        e.walk.x = 1u;
        e.walk.y = 1u;
        e.walk.from_x = 1u;
        e.walk.from_y = 1u;
        e.walk.to_x = 1u;
        e.walk.to_y = 1u;
        wah_walk_camera(&e.walk);
        emu_render(&e);
        t_shot(&t, "t0110_mission_frame");
        t_check(&t, e.fb[5 * EMU_W + 120] == frame_pixel_at(&wah_frame_gothic_a, 120, 5) &&
                        e.fb[120 * EMU_W + 5] == frame_pixel_at(&wah_frame_gothic_a, 5, 120) &&
                        e.fb[120 * EMU_W + 235] ==
                            frame_pixel_at(&wah_frame_gothic_a, 235, 120),
                "Z7: T-0110 рамка поверх карты (верх/лево/право бордюра)");
        t_check(&t, e.fb[120 * EMU_W + 120] == EMU_COL_DARK,
                "Z7: T-0110 окно прозрачно — в центре пол карты (EMU_COL_DARK), не рамка");
        t_check(&t, e.fb[1 * EMU_W + 1] == EMU_COL_BG &&
                        zone_color_pixels(&e, 0, 0, 66, 28, EMU_COL_WHITE) > 0,
                "Z7: T-0110 HUD HP/AR поверх рамки (плашка и текст)");
        t_check(&t, e.fb[230 * EMU_W + 150] == EMU_COL_BG &&
                        zone_color_pixels(&e, 0, 226, 239, 235, EMU_COL_WHITE) > 0,
                "Z7: T-0110 HUD таймера ЭВАК поверх рамки");
        for (y = 0; y < EMU_H; y++) {
            for (x = 0; x < EMU_W; x++) {
                uint16_t f = frame_pixel_at(&wah_frame_gothic_a, x, y);
                if (f != 0xFFFFu && e.fb[y * EMU_W + x] == f) {
                    drawn++;
                }
            }
        }
        WAH_PRINTF("selftest: Z7 T-0110 видимых пикселей рамки %d\n", drawn);
        t_check(&t, drawn > 15000,
                "Z7: T-0110 рамка реально нарисована (видимых пикселей бордюра > 15000)");

        /* 3) Вне миссии (Мостик, радар) рамки нет. */
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        emu_render(&e);
        t_shot(&t, "t0110_bridge_noframe");
        for (x = 40; x <= 200; x += 8) {
            uint16_t f = frame_pixel_at(&wah_frame_gothic_a, x, 3);
            if (f != 0xFFFFu && e.fb[3 * EMU_W + x] == f) {
                hits++;
            }
        }
        e.g.state = ST_SORTIE;
        emu_render(&e);
        t_shot(&t, "t0110_radar_noframe");
        for (x = 40; x <= 200; x += 8) {
            uint16_t f = frame_pixel_at(&wah_frame_gothic_a, x, 3);
            if (f != 0xFFFFu && e.fb[3 * EMU_W + x] == f) {
                hits++;
            }
        }
        t_check(&t, hits == 0, "Z7: T-0110 на Мостике и радаре рамки нет");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Z7 T-0110 frame gothic-A + map zoom 19=ok\n");
    }

    /* ==== Z8. T-0111: радар — сектор ±22°, генокрады медленнее, возрождение
     * блипов лучом, кольца 100/50/0, приоритет ближних, HUD бар ЖАР + «ПАТР.» ==== */
    {
        int k;
        uint32_t step0;
        uint32_t lit0;
        int h0;
        int h1;

        emu_init(&e, seed + 211u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z8: T-0111 — вылазка стартовала (Скаут)");

        /* 1) Сектор луча ±22° (было ±15°): 22° — в секторе, 23° — уже нет. */
        t_check(&t, WAH_BEAM_SECTOR_HALF_DEG == 22u,
                "Z8: T-0111 — сектор луча ±22° (44°), было ±15°");
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 100u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 122u; /* разница 22° */
        t_check(&t, wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[0]) == 1,
                "Z8: T-0111 — блип на 22° от луча в секторе");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 30u,
                "Z8: T-0111 — выстрел на 22° попадает (сектор 44°)");
        clear_radar_blips(&e.g);
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 100u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 123u; /* разница 23° */
        t_check(&t, wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[0]) == 0,
                "Z8: T-0111 — блип на 23° вне сектора");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u,
                "Z8: T-0111 — выстрел на 23° цель не трогает");

        /* 2) Генокрады медленнее: шаг блипа 1918 мс (T-0149; было 1475 при обороте 5000). */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 45u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        step0 = wah_radar_blip_step_ms(&e.g, &e.g.radar.blips[0]);
        t_check(&t, step0 == 1918u && step0 > 1475u,
                "Z8: T-0149 — шаг блипа 1918 мс (медленнее на 18%)");

        /* 3) Блип появляется независимо от положения луча (lit с рождения). */
        clear_radar_blips(&e.g);
        e.g.radar.elapsed_ms = 0u;
        e.g.radar.beam_angle = 180u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.next_spawn_ms = 0u;
        wah_radar_advance(&e.g, 1u);
        {
            int nb = 0;
            int nlit = 0;
            for (k = 0; k < (int)WAH_MAX_BLIPS; k++) {
                if (e.g.radar.blips[k].active) {
                    nb++;
                    if (e.g.radar.blips[k].lit && e.g.radar.blips[k].lit_age_ms < 200u) {
                        nlit++;
                    }
                }
            }
            t_check(&t, nb > 0 && nlit == nb,
                    "Z8: T-0111 — блип появляется горящим независимо от луча");
        }

        /* 4) Кольца состояния: яркое 100% / тусклое 50% / «еле видно» 0%. */
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.elapsed_ms = 400u;
        set_blip(&e.g, 0, WAH_BLIP_SWARM, 0u, 30u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        lit0 = wah_radar_blip_lit_ms(&e.g.radar, &e.g.radar.blips[0]);
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 2u,
                "Z8: T-0111 — свежий блип: яркое кольцо (100%)");
        e.g.radar.blips[0].lit_age_ms = lit0 / 2u + 10u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 1u,
                "Z8: T-0111 — вторая половина затухания: тусклое кольцо (50%)");
        e.g.radar.blips[0].lit_age_ms = lit0 + 1u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 0u,
                "Z8: T-0111 — погас: «еле видно» (попасть нельзя)");
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.missed = 0u;
        e.g.radar.beam_angle = 90u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u && e.g.radar.ammo == 7u &&
                        e.g.radar.heat == 8u && e.g.radar.missed == 1u,
                "Z8: T-0149 — по «еле видно» выстрел в пустоту: патрон, жар, промах, без урона");

        /* 5) Пересечение лучом возрождает погасшую цель. */
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 0u, 99999u);
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.elapsed_ms = 0u;
        e.g.radar.beam_angle = 0u;
        e.g.radar.beam_period_ms = 5000u;
        e.g.radar.next_spawn_ms = 100000000u;
        e.g.radar.next_cool_ms = 100000000u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 0u,
                "Z8: T-0111 — до пересечения лучом цель погашена");
        wah_radar_advance(&e.g, 1300u); /* луч 0° → 93.6°, пересёк 90° */
        t_check(&t, e.g.radar.blips[0].lit == 1u &&
                        wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 2u,
                "Z8: T-0111 — луч пересёк цель — снова яркая (100%)");
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.beam_angle = 90u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 30u,
                "Z8: T-0111 — возрождённую цель снова можно бить");

        /* 6) T-0134: вне луча — не цель (исключение T-0129 отменено): луч на
         * дальней цели, ближний (ring 1) вне луча — крестика нет; выстрел бьёт
         * дальнюю в луче; луч ушёл на ближнего — крестик перешёл к нему. */
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.elapsed_ms = 400u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 90u, 1u, 0u);
        set_blip(&e.g, 1, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 100u, 270u,
                 0u, 99999u); /* T-0137: малое кольцо (ring 2 из 3): ближний бой, но ВНЕ луча */
        e.g.radar.blip_count = 2u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        t_check(&t, wah_radar_blip_point_blank(&e.g.radar, &e.g.radar.blips[1]) == 1u &&
                        wah_radar_blip_point_blank(&e.g.radar, &e.g.radar.blips[0]) == 0u,
                "Z8: T-0137 — ближний бой = малое кольцо (ring rings-1), ring 1/0 — нет");
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[1]) == 2u,
                "Z8: T-0111 — блип на ring 1 виден постоянно (не затухает)");
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z8: T-0134 — крестик на дальней в луче, ближний (ring 1) — мили-цель");
        t_check(&t, wah_combat_melee_target(&e.g) == 1,
                "Z8: T-0134 доп. — ближний (ring 1) — мили-цель, приоритет у [B]");
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[1].hp < 100u && e.g.radar.blips[0].hp == 100u &&
                        e.g.radar.ammo == 8u && e.g.radar.heat == 0u,
                "Z8: T-0134 доп. — [B] при ближнем бьёт мили (ближний ранен, дальний цел, патрон/нагрев целы)");
        e.g.radar.blips[1].active = 0u; /* ближних нет — [B] стреляет по крестику */
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z8: T-0134 — ближних нет: крестик на дальней в луче");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 100u && e.g.radar.ammo == 7u,
                "Z8: T-0134 — выстрел бьёт цель под крестиком (патрон −1)");
        emu_render(&e);
        t_shot(&t, "t0111_priority_melee");

        /* 7) HUD: бар перегрева заполняется (0..100) + подпись «ПАТР.» и «8/8». */
        clear_radar_blips(&e.g);
        e.g.radar.melee_only = 0u;
        e.g.radar.ammo = 8u;
        e.g.radar.ammo_max = 8u;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.heat = 0u;
        emu_render(&e);
        h0 = zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_FG) +
             zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_GOLD_BRIGHT) +
             zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_RED_BRIGHT);
        t_check(&t, zone_color_pixels(&e, 3, 198, 30, 206, EMU_COL_FG) > 0,
                "Z8: T-0111 — HUD: подпись «ПАТР» под баром ЖАР");
        e.g.radar.heat = 50u;
        emu_render(&e);
        h1 = zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_FG) +
             zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_GOLD_BRIGHT) +
             zone_color_pixels(&e, 25, 190, 58, 195, EMU_COL_RED_BRIGHT);
        t_check(&t, h1 > h0,
                "Z8: T-0111 — HUD: бар перегрева заполняется (0 → 50)");
        t_shot(&t, "t0111_hud_heat50");

        /* 8) T-0124: состояния на экране (яркое / тусклое / еле видно) — только
         * затуханием, без колец вокруг целей. */
        clear_radar_blips(&e.g);
        e.g.radar.auspex_ms = 0u;
        e.g.radar.elapsed_ms = 400u;
        e.g.radar.heat = 20u;
        e.g.radar.ammo = 6u;
        e.g.radar.ammo_max = 8u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 60u, 1u, 0u);      /* яркое */
        set_blip(&e.g, 1, WAH_BLIP_SINGLE, 0u, 30u, 225u, 1u, 0u);     /* тусклое */
        set_blip(&e.g, 2, WAH_BLIP_SINGLE, 0u, 30u, 300u, 0u, 99999u); /* еле видно */
        {
            uint32_t l1 = wah_radar_blip_lit_ms(&e.g.radar, &e.g.radar.blips[1]);
            e.g.radar.blips[1].lit_age_ms = l1 / 2u + 10u;
        }
        e.g.radar.blip_count = 3u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 2u &&
                        wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[1]) == 1u &&
                        wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[2]) == 0u,
                "Z8: T-0111 — на экране три состояния: 100 / 50 / 0");
        emu_render(&e);
        t_shot(&t, "t0124_states_no_rings");
        WAH_PRINTF("selftest: Z8 T-0111 sector22/slow/revive/states100-50-0/T-0124-beam-only/HUD=ok\n");
    }

    /* ==== Z9. T-0113: лорные цели/результаты, засада 0.8/1.4 с, XP 25..250,
     * реликвия 15% / гарантия на relic-цели (cmp01) ==== */
    {
        static const uint16_t XP[6] = { 25u, 50u, 80u, 120u, 170u, 250u };
        int k;
        int no;
        const wah_goal_lore *l;

        /* 1) Тайминги засады: окно 0.8 с, интервал укуса 1.4 с. */
        t_check(&t, WAH_BATTLE_PARRY_MS == 800.0 &&
                        WAH_BATTLE_MELEE_INTERVAL_MS == 1400.0,
                "Z9: T-0113 — окно [B] 0.8 с, интервал укуса 1.4 с");

        /* 2) Лорные имена/результаты (API) — примеры TZ. */
        l = wah_mission_goal_lore(1, WAH_GOAL_POINT_EXAMINE);
        t_check(&t, l != NULL &&
                        strcmp(l->name, "КОГИТАТОРНАЯ КЕЛЬЯ") == 0 &&
                        strcmp(l->result,
                               "КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ") == 0,
                "Z9: T-0113 — лор кельи (tut3)");
        l = wah_mission_goal_lore(3, WAH_GOAL_POINT_EXAMINE); /* T-0141: cmp01 — миссия 3 */
        t_check(&t, l != NULL && strcmp(l->name, "РЕЛИКВАРИЙ") == 0 &&
                        strcmp(l->hud, "РЕЛИКВ.") == 0,
                "Z9: T-0113 — лор реликвария (cmp01)");

        /* 3) Бриф миссии 4 (cmp01): строки целей с лорными именами. */
        emu_init(&e, seed + 213u, NULL, 1);
        emu_finish_boot(&e);
        e.g.progress.missionsDone = 0x3Fu;
        e.g.marine.level = 35u;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.mission_cursor = 2; /* T-0141: cmp01 — миссия 3, индекс 2 */
        e.mission_brief_active = 1;
        t_frames(&t, 8, 0); /* T-0130: дождаться конца шторки перехода */
        emu_render(&e);
        t_check(&t, e.mission_brief_active == 1,
                "Z9: T-0113 — бриф cmp01 открыт");
        t_check(&t, zone_color_pixels(&e, 8, 58, 232, 112, EMU_COL_WHITE) > 50,
                "Z9: T-0113 — в брифе есть строки целей (текст)");
        t_shot(&t, "t0113_brief");
        e.mission_brief_active = 0;

        /* 4) Плашка цели: tut3 — лор кельи и результат вместо «ОСМОТРЕНО». */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.g.progress.missionsDone = 0u;
        e.g.marine.level = 1u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z9: T-0113 — вход в tut3");
        t_check(&t, e.mission.goal_point_count == 1u,
                "Z9: T-0113 — на tut3 одна цель-точка");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[0],
                       (int)e.mission.goal_point_y[0], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 && e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, "ВЫХОД ОТКРЫТ") == 0 &&
                        e.map_pause_sub != NULL &&
                        strcmp(e.map_pause_sub,
                               "КЕЛЬЯ ПУСТА — СЛЕДОВ СКВЕРНЫ НЕТ") == 0,
                "Z9: T-0113 — плашка цели tut3: лорный результат кельи");
        t_shot(&t, "t0113_plaque_lore");
        t_plaque_c(&t);
        emu_map_stop(&e);

        /* 4a) cmp01: плашка «РЕЛИКВАРИЙ» / «ПЕЧАТЬ ЦЕЛА — РЕЛИКВИЯ РЯДОМ». */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, emu_map_start(&e, emu_mission_map(3)) == 1,
                "Z9: T-0113 — вход в cmp01");
        t_check(&t, e.mission.goal_point_count == 2u &&
                        e.mission.goal_point_type[0] == WAH_GOAL_POINT_EXAMINE &&
                        e.mission.goal_point_type[1] == WAH_GOAL_POINT_SWITCH_OFF,
                "Z9: T-0113 — на cmp01 2 цели-точки (T-0141: m % 4 == 3)");
        selftest_place(&e.walk, (int)e.mission.goal_point_x[0],
                       (int)e.mission.goal_point_y[0], 0);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.map_pause == 1 &&
                        e.map_pause_kind == EMU_PLAQUE_GOAL_POINT &&
                        e.map_pause_title != NULL &&
                        strcmp(e.map_pause_title, "РЕЛИКВАРИЙ") == 0 &&
                        e.map_pause_sub != NULL &&
                        strcmp(e.map_pause_sub,
                               "ПЕЧАТЬ ЦЕЛА — РЕЛИКВИЯ РЯДОМ") == 0,
                "Z9: T-0113 — плашка cmp01: РЕЛИКВАРИЙ / результат");
        t_shot(&t, "t0113_plaque_cmp01");
        t_plaque_c(&t);
        /* HUD: краткое имя следующей невыполненной точки (ТЕЛЕПОРТ). */
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0113_hud_goal");
        emu_map_stop(&e);

        /* 5) Засада в бою: первый укус через 1.4 с, окно [B] 0.8 с. */
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z9: T-0113 — перезаход в tut3 для засады");
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.timer_ms = 1e9; /* волна не мешает */
        t_check(&t, wah_mission_ambush_spawn(&e.mission, (int)e.walk.x,
                                             (int)e.walk.y) >= 1,
                "Z9: T-0113 — засадник заспавнен вплотную");
        for (k = 0; k < 41; k++) { /* 1.37 с < 1.4 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 0u,
                "Z9: T-0113 — до 1.4 с засадник не кусает");
        for (k = 0; k < 3; k++) { /* 1.47 с > 1.4 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u,
                "Z9: T-0113 — первый укус через 1.4 с после спавна");
        emu_render(&e);
        t_shot(&t, "t0113_ambush");
        for (k = 0; k < 15; k++) { /* 0.5 с < 0.8 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 1u && e.battle.mob_hits == 0u,
                "Z9: T-0113 — окно [B] 0.8 с: на 0.5 с ещё открыто");
        for (k = 0; k < 12; k++) { /* 0.9 с > 0.8 с */
            t_pump(&t);
            emu_update(&e, t.dt);
            t.frames++;
        }
        t_check(&t, e.battle.parry_active == 0u && e.battle.mob_hits >= 1u,
                "Z9: T-0113 — окно 0.8 с истекло — укус прошёл");
        emu_map_stop(&e);

        /* 6) XP миссий 25/50/80/120/170/250. */
        for (no = 1; no <= 6; no++) {
            wah_game g;
            wah_mission m;
            wah_mission_reward rw;

            game_init(&g, 9000u + (uint64_t)no, 0u);
            memset(&m, 0, sizeof(m));
            m.mission_no = (uint8_t)no;
            m.mission_done = 1u;
            t_check(&t, wah_mission_grant_reward(&m, &g, &rw) == 1 &&
                            rw.xp == (int)XP[no - 1],
                    "Z9: T-0113 — XP миссии по таблице 25..250");
        }

        /* 7) T-0146: реликвии тира 4 за миссии 11..20, pity 25/50/75/100 %;
         * миссии 1..10 — без реликвии. */
        {
            wah_game g;
            wah_mission m;
            wah_mission_reward rw;
            int k;
            int bad = 0;

            game_init(&g, 444u, 0u);
            memset(&m, 0, sizeof(m));
            m.mission_no = 3u;
            m.mission_done = 1u;
            m.goal = WAH_GOAL_OBJECT_EXIT;
            rw.relic = -1;
            t_check(&t, wah_mission_grant_reward(&m, &g, &rw) == 1 &&
                            m.reward_relic_guaranteed == 0u &&
                            m.reward_relic_roll == 0u && rw.relic == -1,
                    "Z9: T-0146 — миссия 3: реликвии нет (миссии 1..10 без реликвии)");
            for (k = 1; k <= 10; k++) {
                wah_game gk;
                wah_mission mk;
                wah_mission_reward rwk;

                game_init(&gk, 12000u + (uint64_t)k, 0u);
                memset(&mk, 0, sizeof(mk));
                mk.mission_no = (uint8_t)k;
                mk.mission_done = 1u;
                mk.rng = (uint32_t)(k + 1);
                rwk.relic = -1;
                if (wah_mission_grant_reward(&mk, &gk, &rwk) != 1 ||
                    mk.reward_relic_roll != 0u || rwk.relic != -1 ||
                    gk.progress.missionRelicTries[k - 1] != 0u) {
                    bad++;
                }
            }
            t_check(&t, bad == 0,
                    "Z9: T-0146 — все 10 миссий 1..10: реликвии нет");
            /* 4-я попытка (tries=3) — 100 %: своя реликвия миссии 12 (Перо). */
            game_init(&g, 445u, 0u);
            memset(&m, 0, sizeof(m));
            m.mission_no = 12u;
            m.mission_done = 1u;
            m.rng = 99u;
            g.progress.missionRelicTries[11] = 3u;
            rw.relic = -1;
            t_check(&t, wah_mission_grant_reward(&m, &g, &rw) == 1 &&
                            rw.relic == (int)wah_mission_relic_index(12u) &&
                            m.reward_relic_guaranteed == 1u &&
                            wah_relic_has(&g.progress, WCH_RELIC_FEATHER_IDX) == 1 &&
                            g.progress.missionRelicTries[11] == 0u,
                    "Z9: T-0146 — миссия 12: 4-я попытка 100 %, Перо, счётчик сброшен");
            /* Уже есть — не падает. */
            memset(&m, 0, sizeof(m));
            m.mission_no = 12u;
            m.mission_done = 1u;
            m.rng = 100u;
            rw.relic = -1;
            t_check(&t, wah_mission_grant_reward(&m, &g, &rw) == 1 &&
                            rw.relic == -1 && g.progress.missionRelicTries[11] == 0u,
                    "Z9: T-0146 — Перо уже есть: не падает второй раз");
        }
        WAH_PRINTF("selftest: Z9 T-0113 lore-goals/ambush0.8-1.4/xp25-250/relic15=ok\n");
    }

    /* ==== Z10. T-0114: волны минимум 5–6 генокрадов ====
     * wave_total = 5 + rand % (mission_no + 1): м1 — 5–6, м6 — 5–11. ==== */
    {
        int k;
        int seed;
        int min1 = 99, max1 = 0, min6 = 99, max6 = 0;
        int seen = 0;
        uint16_t pre_alive = 0;

        /* 1) Формула на картах миссий: м1 (tut3) 5–6, м6 (cm5) 5–11. */
        for (seed = 1; seed <= 160; seed++) {
            wah_mission m;
            double tt;

            t_check(&t, wah_mission_init(&m, emu_map_find("tut3"), 1,
                                         (uint32_t)(seed * 2654435761u)) == 1,
                    "Z10: T-0114 — init миссии 1");
            (void)tt;
            m.alarm = WAH_ALARM_MAX; /* T-0140: волна по шкале ТРЕВОГА */
            wah_mission_update(&m, 100.0, 1, 2);
            if (m.phase == WAH_WAVE_SPAWN && !m.wave_empty) {
                if (m.wave_total != (uint8_t)wah_mission_wave_size(1)) {
                    min1 = -1;
                }
                if ((int)m.wave_total < min1) {
                    min1 = (int)m.wave_total;
                }
                if ((int)m.wave_total > max1) {
                    max1 = (int)m.wave_total;
                }
            }
            t_check(&t, wah_mission_init(&m, emu_map_find("cm5"), 6,
                                         (uint32_t)(seed * 40503u + 11u)) == 1,
                    "Z10: T-0114 — init миссии 6");
            (void)tt;
            m.alarm = WAH_ALARM_MAX; /* T-0140: волна по шкале ТРЕВОГА */
            wah_mission_update(&m, 100.0, 1, 2);
            if (m.phase == WAH_WAVE_SPAWN && !m.wave_empty) {
                if (m.wave_total != (uint8_t)wah_mission_wave_size(6)) {
                    min6 = -1;
                }
                if ((int)m.wave_total < min6) {
                    min6 = (int)m.wave_total;
                }
                if ((int)m.wave_total > max6) {
                    max6 = (int)m.wave_total;
                }
            }
        }
        t_check(&t, min1 == 4 && max1 == 4,
                "Z10: T-0140/T-0142 — м1: волна 4+m/4 = 4 генокрада");
        t_check(&t, min6 == 5 && max6 == 5,
                "Z10: T-0140/T-0142 — м6: волна 4+m/4 = 5 генокрадов");

        /* 2) Волна на живой карте tut3: спавн 1.2 с, мобы есть, кадр-скрин. */
        emu_init(&e, seed + 214u, NULL, 1);
        emu_finish_boot(&e);
        e.g.progress.missionsDone = 0u;
        e.g.marine.level = 1u;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z10: T-0114 — вход в tut3");
        /* T-0142: стартовая плотность до волны (по генокраду на спавн-точку). */
        {
            int i2;
            uint16_t pre = 0;

            for (i2 = 0; i2 < (int)e.mission.mob_count; i2++) {
                if (e.mission.mobs[i2].alive) {
                    pre++;
                }
            }
            t_check(&t, pre >= 1u && pre <= (uint16_t)wah_bal_total(1),
                    "Z10: T-0142 — стартовая плотность м1 >0 и в бюджете B(1)");
            pre_alive = pre;
        }
        e.mission.alarm = WAH_ALARM_MAX; /* T-0140: волна по шкале */
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.waves_started >= 1u && e.mission.wave_empty == 0u,
                "Z10: T-0114 — первая волна не пустая");
        t_check(&t, e.mission.wave_total == (uint8_t)wah_mission_wave_size(1),
                "Z10: T-0140/T-0142 — на карте м1 wave_total 4 (4+m/4)");
        if (e.map_pause == 1) {
            t_plaque_c(&t);
        }
        {
            int guard = 0;
            while (e.mission.wave_spawned < e.mission.wave_total && guard++ < 400) {
                t_frames(&t, 1, 0);
                if (e.map_pause == 1) {
                    t_plaque_c(&t);
                }
            }
        }
        t_check(&t, e.mission.wave_spawned == e.mission.wave_total &&
                        e.mission.wave_alive ==
                            (uint16_t)(e.mission.wave_total + pre_alive),
                "Z10: T-0114 — все 5–6 генокрадов волны заспавнены (T-0142: + плотность)");
        t_check(&t, e.mission.mobs[0].x < emu_map_find("tut3")->width &&
                        e.mission.mobs[0].y < emu_map_find("tut3")->height,
                "Z10: T-0114 — моб на тайле карты");
        /* Кадр волны: боец — к живому генокраду (спавн-точки на краях 25×25). */
        {
            const wah_map_def *def = emu_map_find("tut3");
            static const int dxs[4] = { 1, -1, 0, 0 };
            static const int dys[4] = { 0, 0, 1, -1 };
            int mi, d, placed = 0;
            for (mi = 0; mi < (int)e.mission.mob_count && !placed; mi++) {
                int mx, my;
                if (!e.mission.mobs[mi].alive) {
                    continue;
                }
                mx = (int)e.mission.mobs[mi].x;
                my = (int)e.mission.mobs[mi].y;
                for (d = 0; d < 4 && !placed; d++) {
                    int nx = mx + dxs[d];
                    int ny = my + dys[d];
                    int occ = 0, j;
                    if (nx < 0 || ny < 0 || nx >= (int)def->width ||
                        ny >= (int)def->height) {
                        continue;
                    }
                    if (def->rows[ny * (int)def->width + nx] == '#') {
                        continue;
                    }
                    for (j = 0; j < (int)e.mission.mob_count; j++) {
                        if (e.mission.mobs[j].alive && e.mission.mobs[j].x == nx &&
                            e.mission.mobs[j].y == ny) {
                            occ = 1;
                        }
                    }
                    if (occ) {
                        continue;
                    }
                    selftest_place(&e.walk, nx, ny, 0);
                    placed = 1;
                }
            }
            t_check(&t, placed == 1, "Z10: T-0114 — боец у волны для кадра");
        }
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 30, 239, 210, EMU_COL_PURPLE) >= 10,
                "Z10: T-0114 — генокрады волны видны на экране");
        t_shot(&t, "t0114_wave_m1");
        /* Все дохнут -> волна чистится. */
        for (k = 0; k < (int)e.mission.mob_count; k++) {
            if (e.mission.mobs[k].alive) {
                (void)wah_mission_kill_mob_at(&e.mission, e.mission.mobs[k].x,
                                              e.mission.mobs[k].y);
            }
        }
        t_check(&t, e.mission.wave_alive == 0u,
                "Z10: T-0114 — все генокрады волны убиты");
        t_frames(&t, 1, 0);
        t_check(&t, e.mission.phase == WAH_WAVE_CLEAR ||
                        e.mission.phase == WAH_WAVE_BREATHE,
                "Z10: T-0114 — зачистка -> CLEAR/выдох");
        seen++;
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;

        /* 3) Волна миссии 6 (cm5): 5–11 мобов, кадр-скрин. */
        emu_init(&e, seed + 215u, NULL, 1);
        emu_finish_boot(&e);
        e.g.progress.missionsDone = 0x1Fu;
        e.g.marine.level = 26u;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, emu_map_start(&e, emu_mission_map(6)) == 1,
                "Z10: T-0114 — вход в cm5");
        e.mission.alarm = WAH_ALARM_MAX; /* T-0140: волна по шкале */
        t_frames(&t, 2, 0);
        t_check(&t, e.mission.waves_started >= 1u && e.mission.wave_empty == 0u,
                "Z10: T-0114 — первая волна cm5 не пустая");
        t_check(&t, e.mission.wave_total == (uint8_t)wah_mission_wave_size(6),
                "Z10: T-0140/T-0142 — на карте м6 wave_total 5 (4+m/4)");
        if (e.map_pause == 1) {
            t_plaque_c(&t);
        }
        {
            int guard = 0;
            while (e.mission.wave_spawned < e.mission.wave_total && guard++ < 500) {
                t_frames(&t, 1, 0);
                if (e.map_pause == 1) {
                    t_plaque_c(&t);
                }
            }
        }
        t_check(&t, e.mission.wave_spawned == e.mission.wave_total,
                "Z10: T-0114 — все генокрады волны cm5 заспавнены");
        /* Кадр волны см5: боец — к живому генокраду. */
        {
            const wah_map_def *def = emu_map_find("cm5");
            static const int dxs6[4] = { 1, -1, 0, 0 };
            static const int dys6[4] = { 0, 0, 1, -1 };
            int mi, d, placed = 0;
            for (mi = 0; mi < (int)e.mission.mob_count && !placed; mi++) {
                int mx, my;
                if (!e.mission.mobs[mi].alive) {
                    continue;
                }
                mx = (int)e.mission.mobs[mi].x;
                my = (int)e.mission.mobs[mi].y;
                for (d = 0; d < 4 && !placed; d++) {
                    int nx = mx + dxs6[d];
                    int ny = my + dys6[d];
                    int occ = 0, j;
                    if (nx < 0 || ny < 0 || nx >= (int)def->width ||
                        ny >= (int)def->height) {
                        continue;
                    }
                    if (def->rows[ny * (int)def->width + nx] == '#') {
                        continue;
                    }
                    for (j = 0; j < (int)e.mission.mob_count; j++) {
                        if (e.mission.mobs[j].alive && e.mission.mobs[j].x == nx &&
                            e.mission.mobs[j].y == ny) {
                            occ = 1;
                        }
                    }
                    if (occ) {
                        continue;
                    }
                    selftest_place(&e.walk, nx, ny, 0);
                    placed = 1;
                }
            }
            t_check(&t, placed == 1, "Z10: T-0114 — боец у волны cm5 для кадра");
        }
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 30, 239, 210, EMU_COL_PURPLE) >= 10,
                "Z10: T-0114 — генокрады волны cm5 видны на экране");
        t_shot(&t, "t0114_wave_m6");
        for (k = 0; k < (int)e.mission.mob_count; k++) {
            if (e.mission.mobs[k].alive) {
                (void)wah_mission_kill_mob_at(&e.mission, e.mission.mobs[k].x,
                                              e.mission.mobs[k].y);
            }
        }
        t_check(&t, e.mission.wave_alive == 0u,
                "Z10: T-0114 — волна cm5 вычищена до нуля");
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        (void)seen;
        (void)emu_save(&e);
        WAH_PRINTF("selftest: Z10 T-0114 waves5-6 (m1 5-6, m6 5-11, spawn/kill, shots)=ok\n");
    }

    /* ==== Z11. T-0115: круги без функции, пауза таймеров на засаде,
     * дальность 3, тяж. болтер (heat 20, очередь 600 мс), лаг по направлению ==== */
    {
        static const char Z11_ROWS[] =
            "##############"
            "#....+.......#"
            "#....#.......#"
            "#....#.......#"
            "#............#"
            "#............#"
            "##############";
        static const wah_map_def Z11_DEF = {
            "t115", 14u, 7u, Z11_ROWS,
            1u, { { 1u, 1u, 1u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u, 0u, 0u } },
            0u, { { 0u, 0u, 0u } },
            0u
        };
        wah_loadout lo;
        wah_relic_effect re;
        wah_mission m;
        wah_walk w;
        wah_battle b;
        double t0;
        uint32_t sh0;
        int k;

        t_check(&t, WAH_BATTLE_RANGE_TILES == 3,
                "Z11: T-0115 дальность ствола 3 тайла");
        memset(&re, 0, sizeof(re));
        t_check(&t, wah_walk_init(&w, &Z11_DEF) == 1, "Z11: тестовая карта t115");

        /* 1) Тяжёлый болтер: 26 урона / 2 в очереди / дальность 3 / heat 20;
         *    очередь — 2 выстрела через 600 мс (2 патрона). */
        wah_loadout_default(&lo, WAH_RANK_DEVASTATOR);
        t_check(&t, wah_loadout_kit_apply(&lo, 0) == 1,
                "Z11: набор Опустошителя — тяж. болтер");
        wah_battle_init(&b, &Z11_DEF, 1u);
        wah_battle_apply_loadout(&b, &lo, &re);
        t_check(&t, b.w_damage == 26 && b.w_burst == 2 && b.w_range == 3 &&
                        b.w_heat == 20 && b.w_burst_ms == 600,
                "Z11: T-0115 тяж. болтер 26/2/3/20, очередь 600 мс");
        t_check(&t, wah_mission_init(&m, &Z11_DEF, 1, 1u) == 1,
                "Z11: миссия t115");
        m.mobs[0].alive = 1u;
        m.mobs[0].x = 4u;
        m.mobs[0].y = 1u;
        m.mob_count = 1u;
        m.wave_total = 1u;
        m.wave_spawned = 1u;
        m.wave_alive = 1u;
        m.phase = WAH_WAVE_HUNT;
        m.timer_ms = 100000.0;
        wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
        b.hp[0] = 500u;
        for (k = 0; k < 80 && b.react_ms[0] > 0.0; k++) {
            m.mobs[0].x = 4u;
            m.mobs[0].y = 1u;
            b.step_ms[0] = 0.0;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
        }
        t_check(&t, b.react_ms[0] == 0.0 && b.shots == 0,
                "Z11: T-0115 до конца лага [B] не бьёт");
        t_check(&t, wah_battle_try_fire(&b, &m, &e.g, (int)WAH_AIM_IDEAL) == 1,
                "Z11: T-0115 [B] — выстрел");
        t_check(&t, b.shots == 1 && b.heat == 20.0 && b.burst_left == 1,
                "Z11: T-0115 первый выстрел очереди — heat 20, ждёт второй");
        for (k = 0; k < 59; k++) {
            m.mobs[0].x = 4u;
            m.mobs[0].y = 1u;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
            m.mobs[0].x = 4u;
            m.mobs[0].y = 1u;
        }
        t_check(&t, b.shots == 1, "Z11: T-0115 второй выстрел не раньше 600 мс");
        m.mobs[0].x = 4u;
        m.mobs[0].y = 1u;
        wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 1);
        t_check(&t, b.shots == 2 && b.burst_left == 0,
                "Z11: T-0115 второй выстрел через 600 мс (2 патрона за очередь)");

        /* 2) Лаг реакции по направлению: сбоку 600 мс, сзади 1200 мс. */
        wah_battle_init(&b, &Z11_DEF, 1u);
        t_check(&t, wah_mission_init(&m, &Z11_DEF, 1, 1u) == 1, "Z11: миссия (лаг)");
        m.mobs[0].alive = 1u;
        m.mobs[0].x = 1u;
        m.mobs[0].y = 1u; /* игрок (1,4), facing E -> цель на севере = сбоку */
        m.mob_count = 1u;
        m.wave_total = 1u;
        m.wave_spawned = 1u;
        m.wave_alive = 1u;
        m.phase = WAH_WAVE_HUNT;
        m.timer_ms = 100000.0;
        b.beam_ms = WAH_BATTLE_BEAM_PERIOD_MS;
        for (k = 0; k < 50; k++) {
            m.mobs[0].x = 1u;
            m.mobs[0].y = 1u;
            b.step_ms[0] = 0.0;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 4);
        }
        t_check(&t, b.contacted[0] == 1u && b.shots == 0,
                "Z11: T-0115 сбоку — 600 мс без выстрела");
        t_check(&t, wah_battle_try_fire(&b, &m, &e.g, (int)WAH_AIM_IDEAL) == 0,
                "Z11: T-0115 сбоку — [B] в лаге молчит");
        for (k = 0; k < 15; k++) {
            m.mobs[0].x = 1u;
            m.mobs[0].y = 1u;
            b.step_ms[0] = 0.0;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 1, 4);
        }
        t_check(&t, wah_battle_try_fire(&b, &m, &e.g, (int)WAH_AIM_IDEAL) == 1 &&
                        b.shots == 1,
                "Z11: T-0115 сбоку — выстрел после 600 мс");

        wah_battle_init(&b, &Z11_DEF, 1u);
        t_check(&t, wah_mission_init(&m, &Z11_DEF, 1, 1u) == 1, "Z11: миссия (сзади)");
        m.mobs[0].alive = 1u;
        m.mobs[0].x = 1u;
        m.mobs[0].y = 4u; /* игрок (4,4), facing E -> цель на западе = сзади */
        m.mob_count = 1u;
        m.wave_total = 1u;
        m.wave_spawned = 1u;
        m.wave_alive = 1u;
        m.phase = WAH_WAVE_HUNT;
        m.timer_ms = 100000.0;
        b.beam_ms = WAH_BATTLE_BEAM_PERIOD_MS;
        for (k = 0; k < 110; k++) {
            m.mobs[0].x = 1u;
            m.mobs[0].y = 4u;
            b.step_ms[0] = 0.0;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 4, 4);
        }
        t_check(&t, b.contacted[0] == 1u && b.shots == 0,
                "Z11: T-0115 сзади — 1200 мс без выстрела");
        t_check(&t, wah_battle_try_fire(&b, &m, &e.g, (int)WAH_AIM_IDEAL) == 0,
                "Z11: T-0115 сзади — [B] в лаге молчит");
        for (k = 0; k < 15; k++) {
            m.mobs[0].x = 1u;
            m.mobs[0].y = 4u;
            b.step_ms[0] = 0.0;
            wah_battle_update(&b, &m, &w, NULL, 10.0, 4, 4);
        }
        t_check(&t, wah_battle_try_fire(&b, &m, &e.g, (int)WAH_AIM_IDEAL) == 1 &&
                        b.shots == 1,
                "Z11: T-0115 сзади — выстрел после 1200 мс");

        /* 3) Таймеры миссии стоят, пока идёт засада (и по таймеру не провал). */
        t_check(&t, wah_mission_init(&m, &Z11_DEF, 1, 9u) == 1, "Z11: миссия (засада)");
        m.phase = WAH_WAVE_IDLE;
        m.timer_ms = 5000.0;
        m.ambush_active = 1u;
        m.ambush_left = 1u;
        t0 = m.time_left_ms;
        for (k = 0; k < 100; k++) {
            wah_mission_update(&m, 100.0, 1, 2);
        }
        t_check(&t, m.time_left_ms == t0 && m.timer_ms == 5000.0,
                "Z11: T-0115 засада — таймер миссии и таймер волны стоят");
        m.ambush_active = 0u;
        m.ambush_left = 0u;
        wah_mission_update(&m, 1000.0, 1, 2);
        t_check(&t, m.time_left_ms == t0 - 1000.0 && m.timer_ms == 0.0,
                "Z11: T-0115 после засады счётчик времени тикает, таймера волны нет");

        /* 4) Отрисовка миссии: статические def->aliens (cm1 — 19 шт.) не
         *    рисуются; живые генокрады волны — рисуются. Плашка-пауза держит
         *    таймеры. Скрин миссии. */
        emu_init(&e, seed + 216u, NULL, 1);
        emu_finish_boot(&e);
        e.g.progress.missionsDone = 1u;
        e.g.marine.level = 10u;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        t_check(&t, emu_map_start(&e, emu_mission_map(2)) == 1,
                "Z11: T-0115 вход в cm1 (19 статических маркеров)");
        t_check(&t, emu_map_find("cm1")->alien_count == 19u,
                "Z11: T-0115 в cm1 19 статических def->aliens");
        e.mission.phase = WAH_WAVE_IDLE;
        e.mission.timer_ms = 100000.0;
        e.mission.mob_count = 0u;
        e.mission.wave_alive = 0u;
        e.mission.ambush_active = 0u;
        e.map_pause = 0;
        e.map_pause_kind = EMU_PLAQUE_NONE;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 30, 239, 210, EMU_COL_PURPLE) == 0,
                "Z11: T-0115 фиолетовые круги без функции не рисуются");

        /* Плашка-пауза: таймеры стоят. */
        t0 = e.mission.time_left_ms;
        e.map_pause = 1;
        e.map_pause_kind = EMU_PLAQUE_AMBUSH;
        for (k = 0; k < 10; k++) {
            t_frames(&t, 1, 0);
        }
        t_check(&t, e.mission.time_left_ms == t0,
                "Z11: T-0115 плашка-пауза — таймер миссии стоит");
        e.map_pause = 0;
        e.map_pause_kind = EMU_PLAQUE_NONE;
        e.mission.ambush_active = 1u;
        e.mission.ambush_left = 1u;
        e.mission.timer_ms = 5000.0;
        t0 = e.mission.time_left_ms;
        t_frames(&t, 20, 0);
        t_check(&t, e.mission.time_left_ms == t0 && e.mission.timer_ms == 5000.0,
                "Z11: T-0115 засада в эмуляторе — таймеры стоят");
        e.mission.ambush_active = 0u;
        e.mission.ambush_left = 0u;

        /* Живой генокрад на карте рисуется (фиолетовый кружок). */
        {
            int px = (int)e.walk.x;
            int py = (int)e.walk.y;
            static const int ddx[4] = { 1, -1, 0, 0 };
            static const int ddy[4] = { 0, 0, 1, -1 };
            int d, placed = 0;

            for (d = 0; d < 4 && !placed; d++) {
                int nx = px + ddx[d];
                int ny = py + ddy[d];
                if (nx < 0 || ny < 0 || nx >= (int)e.walk.def->width ||
                    ny >= (int)e.walk.def->height) {
                    continue;
                }
                if (e.walk.def->rows[ny * (int)e.walk.def->width + nx] == '#') {
                    continue;
                }
                bt_put(&e, 0, nx, ny);
                placed = 1;
            }
            t_check(&t, placed == 1, "Z11: T-0115 генокрад поставлен рядом");
            emu_render(&e);
            t_check(&t, zone_color_pixels(&e, 0, 30, 239, 210, EMU_COL_PURPLE) >= 10,
                    "Z11: T-0115 живой генокрад нарисован фиолетовым кружком");
            t_shot(&t, "t0115_mission");
        }
        sh0 = 0;
        (void)sh0;
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        (void)emu_save(&e);
        WAH_PRINTF("selftest: Z11 T-0115 circles/mission-timers/range3/heavy-bolter/lag=ok\n");
    }

    /* ==== Z12. T-0116: Апотекарион/Ремонт — потолок выбора по недостающему
     * HP/AR (шаг 10, вверх), цена 10 рекв. + 1 за каждые 10, время 60 с × (HP/10) ==== */
    {
        int k;

        emu_init(&e, seed + 207u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → ST_LIST */
        e.g.marine.level = 6u;  /* max HP 110 = 100 + 2·(6−1) */
        e.g.progress.requisitionPoints = 100u;
        e.g.marine.hp = 22u;
        t_check(&t, wah_max_hp(&e.g.progress, &e.g.marine) == 110u,
                "Z12: T-0116 max HP = 110 (уровень 6)");
        t_check(&t, game_ritual_apothecary_max_choice(&e.g) == 90,
                "Z12: T-0116 22/110 → потолок выбора 90 HP (шаг 10 вверх)");
        t_check(&t, game_ritual_apothecary_cost(&e.g, 90) == 19,
                "Z12: T-0116 цена 90 HP = 19 рекв. (10 + 90/10)");
        t_check(&t, game_ritual_apothecary_cost(&e.g, 10) == 11,
                "Z12: T-0116 цена 10 HP = 11 рекв.");
        t_check(&t, game_ritual_apothecary_sec(NULL, 90) == 540u,
                "Z12: T-0116 время 90 HP = 540 с (9 мин)");
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE); /* в список ритуалов */
        t_tap(&t, SDLK_RIGHT); /* cursor 1 — АПОТЕКАРИОН */
        t_tap(&t, SDLK_SPACE); /* карточка */
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 1 &&
                        e.ritual_apoth_hp == 10,
                "Z12: карточка Апотекариона — по умолчанию 10 HP");
        for (k = 0; k < 12; k++) {
            t_tap(&t, SDLK_RIGHT); /* +10, упирается в потолок 90 */
        }
        t_check(&t, e.ritual_apoth_hp == 90,
                "Z12: T-0116 [C] ×12 — выбор упирается в 90 HP (недостающее 88 → 90)");
        emu_render(&e);
        t_shot(&t, "t0116_apoth_choice");
        game_set_time_scale(&e.g, 1u, e.epoch); /* T-0141: таймер 9 мин проверяем в ×1 */
        t_tap(&t, SDLK_SPACE); /* НАЧАТЬ: 90 HP → 9 мин игры */
        t_check(&t, e.ritual_quick_kind == 2 &&
                        emu_ritual_remaining_ms(&e) > 539000.0 &&
                        emu_ritual_remaining_ms(&e) <= 540000.0,
                "Z12: T-0116 Апотекарион 90 HP — таймер 9:00 пошёл, HP пока 22");
        t_check(&t, emu_busy_line(&e, (char[48]){0}, 48) == 1,
                "Z12: T-0116 — на время процедуры боец занят");
        t_skip_ms(&t, 541000.0); /* T-0141: ×1 — 540 с игры = 540 с реальных */
        game_set_time_scale(&e.g, 1u, e.epoch);
        t_check(&t, e.g.marine.hp == 110u && e.g.progress.requisitionPoints == 81u &&
                        e.ritual_quick_kind == 0,
                "Z12: T-0116 Апотекарион 90 HP — +88 до 110 за 19 рекв. по таймеру 9 мин");

        /* Ремонт — та же арифметика по AR: 97/110 → потолок 20, цена 12, 2 мин. */
        emu_init(&e, seed + 208u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.marine.level = 6u;
        e.g.progress.requisitionPoints = 100u;
        e.g.marine.armor = (uint16_t)(wah_max_armor(&e.g.progress, &e.g.marine) - 13u);
        t_check(&t, game_ritual_repair_max_choice(&e.g) == 20,
                "Z12: T-0116 Ремонт: недостаёт 13 AR → потолок 20 AR");
        t_check(&t, game_ritual_repair_cost(&e.g, 20) == 12,
                "Z12: T-0116 Ремонт: цена 20 AR = 12 рекв. (10 + 2)");
        t_check(&t, game_ritual_repair_sec(NULL, 20) == 120u,
                "Z12: T-0116 Ремонт: время 20 AR = 120 с (2 мин)");
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* карточка РЕМОНТА (cursor 0) */
        t_check(&t, e.ritual_card == 1 && e.ritual_cursor == 0 &&
                        e.ritual_repair_ar == 10,
                "Z12: карточка Ремонта — по умолчанию 10 AR");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.ritual_repair_ar == 20,
                "Z12: T-0116 [C] — выбор упирается в 20 AR (недостающее 13 → 20)");
        emu_render(&e);
        t_shot(&t, "t0116_repair_choice");
        WAH_PRINTF("selftest: Z12 T-0116 apothecary/repair choice cap/cost/time=ok\n");
    }

    /* ==== Z13. T-0112: жажда/Рота Смерти — срыв только на барже, медленнее TH,
     * «КРАСНАЯ ЖАЖДА» от 90 ==== */
    {
        uint8_t rank0;
        int guard;

        emu_init(&e, seed + 209u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "Z13: T-0112 Мостик");
        rank0 = e.g.marine.rank;
        /* Новые ставки TH (Скаут): фраг 0.05, парирование 4, прорыв 3 */
        t_check(&t, wah_combat_th_gain_centi(&e.g, 5u) == 5 &&
                        wah_combat_th_gain(&e.g, 4u) == 4 &&
                        wah_combat_th_gain(&e.g, 3u) == 3,
                "Z13: T-0112 ставки TH — фраг 0.05, парирование 4, прорыв 3");
        /* Во время вылазки RG=100 — только флаг «на грани» */
        e.g.state = ST_SORTIE;
        e.page = EMU_PAGE_SORTIE;
        wah_radar_start(&e.g, 2u, e.epoch);
        e.g.marine.rage = 100u;
        t_frames(&t, 30, 0);
        t_check(&t, e.g.marine.rank == rank0 && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z13: T-0112 в вылазке RG 100 — Рота Смерти не наступает");
        t_check(&t, e.g.marine.rage == 100u && wah_curse_on_edge(&e.g) == 1,
                "Z13: T-0112 в вылазке RG 100 — флаг «на грани»");
        t_check(&t, wah_curse_on_rage(&e.g) == WAH_RAGE_CALM &&
                        wah_curse_check_rage_online(&e.g) == WAH_RAGE_CALM,
                "Z13: T-0112 проверка в вылазке молчит");
        /* То же в миссии на карте (mapMission=1) — тоже только флаг */
        e.g.mapMission = 1u;
        t_check(&t, wah_curse_check_rage_online(&e.g) == WAH_RAGE_CALM &&
                        e.g.marine.rank == rank0,
                "Z13: T-0112 в миссии на карте RG 100 — не срывает");
        e.g.mapMission = 0u;
        /* Вылазка кончилась: итоги — ещё не Рота */
        e.g.marine.hp = 100u;
        wah_radar_finish(&e.g, 0u, 0u);
        t_frames(&t, 2, 0);
        t_check(&t, e.g.state == ST_RESULT && e.g.marine.rank == rank0,
                "Z13: T-0112 итоги вылазки — боец ещё не в Роте");
        /* [C] на итогах → баржа: проверка Ярости и экран Роты Смерти */
        e.g.marine.rage = 100u;
        t_tap(&t, SDLK_RIGHT);
        guard = 0;
        while (e.g.marine.rank != WAH_RANK_DEATH_COMPANY && guard++ < 50) {
            e.g.marine.rage = 100u;
            (void)wah_curse_on_rage(&e.g);
        }
        t_frames(&t, 1, 0);
        t_check(&t, e.g.marine.rank == WAH_RANK_DEATH_COMPANY &&
                        e.g.pendingDcScreen == 1u && e.g.state == ST_DEATH_COMPANY,
                "Z13: T-0112 на барже RG 100 -> Рота Смерти и экран перехода");
        emu_render(&e);
        t_shot(&t, "t0112_dc_barge");
        t_tap(&t, SDLK_RIGHT); /* [C] закрыть экран Роты */
        t_check(&t, e.g.state == ST_MAIN && e.g.pendingDcScreen == 0u,
                "Z13: T-0112 экран Роты закрыт -> Мостик");
        /* «КРАСНАЯ ЖАЖДА» на Мостике — от 90 */
        e.g.marine.thirst = 92u;
        e.g.marine.rage = 30u;
        e.g.marine.rank = WAH_RANK_SCOUT;
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        e.page = EMU_PAGE_BRIDGE;
        e.now_ms = 100.0;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0112_bridge_thirst92");
        e.g.marine.thirst = 60u;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0112_bridge_thirst60");
        e.g.marine.thirst = 0u;
        WAH_PRINTF("selftest: Z13 T-0112 curse barge-only/th-rates/alarm90=ok\n");
    }

    /* ==== Z14. T-0117: Жажда/Ярость v2 — RG не уменьшается, перелив 1 RG/4ч (T-0120),
     * проверка 100→75% с повтором через 24 ч, новые ставки ==== */
    {
        wah_game g2;
        uint32_t ep = 1000000000u;
        int k;
        int got_resist = 0;
        int got_fell = 0;

        emu_init(&e, seed + 210u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "Z14: T-0117 Мостик");
        /* Ставки: парирование 1, прорыв 2 TH; прорыв 2 RG, промах 1, эвакуация 3 */
        t_check(&t, wah_combat_th_gain(&e.g, 1u) == 1 &&
                        wah_combat_th_gain(&e.g, 2u) == 2,
                "Z14: T-0117 ставки TH — парирование 1, прорыв 2");
        t_check(&t, wah_curse_rg_src(&e.g, WAH_CURSE_SRC_EVAC) == 0,
                "Z14: T-0117 старт — копилка RG пуста");
        /* RG не уменьшается ничем */
        e.g.marine.rage = 50u;
        e.g.marine.rageFrac = 0u;
        e.g.marine.rageCheckEpoch = 0u;
        wah_curse_add_rage_src(&e.g, -12, WAH_CURSE_SRC_VICTORY);
        t_check(&t, e.g.marine.rage == 50u, "Z14: T-0117 победа не снижает RG");
        e.g.marine.thirst = 60u;
        e.g.progress.requisitionPoints = 100u;
        t_check(&t, game_ritual_chalice(&e.g, e.epoch) == 0 && e.g.marine.rage == 50u,
                "Z14: T-0117 Чаша не снижает RG");
        /* Перелив TH=100 → RG: T-0120 +1 RG / 4 ч (25 сотых/ч) онлайн, ×0.5 оффлайн */
        e.g.marine.thirst = 100u;
        e.g.marine.thirstFrac = 0u;
        e.g.marine.rage = 10u;
        e.g.marine.rageFrac = 0u;
        for (k = 0; k < 4; k++) {
            wah_tick_passive_one(&e.g, 0u);
        }
        t_check(&t, e.g.marine.rage == 11u && e.g.marine.rageFrac == 0u,
                "Z14: T-0120 перелив +1 RG/4ч онлайн");
        e.g.marine.rage = 10u;
        e.g.marine.rageFrac = 0u;
        e.g.marine.thirst = 100u;
        e.g.marine.thirstFrac = 0u;
        wah_tick_passive_one(&e.g, 1u);
        t_check(&t, e.g.marine.rage == 10u && e.g.marine.rageFrac == 12u,
                "Z14: T-0120 перелив оффлайн ×0.5 (12 сотых/ч)");
        /* Бросок: успех оставляет RG=100 (hadBlackRage), повтор через 24 ч */
        g2 = e.g;
        g2.marine.lastUpdateEpoch = ep;
        for (k = 0; k < 200 && !got_resist; k++) {
            wah_game t2 = g2;
            t2.marine.rank = WAH_RANK_SCOUT;
            t2.marine.level = 1u;
            t2.marine.rage = 100u;
            t2.marine.rageFrac = 0u;
            t2.marine.rageCheckEpoch = 0u;
            t2.marine.hadBlackRage = 0u;
            {
            int roll_out = wah_curse_roll(&t2);
            g2.rng = t2.rng;
            if (roll_out == WAH_RAGE_RESISTED) {
                got_resist = 1;
                t_check(&t, t2.marine.rage == 100u,
                        "Z14: T-0117 успех броска — RG остаётся 100");
                t_check(&t, t2.marine.hadBlackRage == 1u &&
                                t2.marine.rageCheckEpoch == ep,
                        "Z14: T-0117 успех — флаг hadBlackRage и отметка времени");
                /* через час — проверки нет */
                t2.marine.lastUpdateEpoch = ep + 3600u;
                t_check(&t, t2.marine.rage == 100u &&
                                wah_curse_roll(&t2) == WAH_RAGE_CALM,
                        "Z14: T-0117 повторный бросок раньше 24 ч — не бросается");
                /* через 24 ч + 1 с — бросается снова (на этих сидах — срыв) */
                t2.marine.rank = WAH_RANK_SCOUT;
                t2.marine.rage = 100u;
                t2.marine.lastUpdateEpoch = ep + 86401u;
                got_fell = (wah_curse_roll(&t2) != WAH_RAGE_CALM);
                t_check(&t, t2.marine.rank == WAH_RANK_DEATH_COMPANY || got_fell,
                        "Z14: T-0117 через 24 ч проверка воли повторяется");
            }
            }
        }
        t_check(&t, got_resist == 1, "Z14: T-0117 успех броска найден");
        /* T-0117 доп.: модификатор Жажды от ранга ×(1 + 0.05·ранг) */
        t_check(&t, wah_curse_th_rank_pct(&e.g) == 100,
                "Z14: T-0117 доп. — Скаут ×1.00");
        e.g.marine.level = 31u;
        e.g.marine.rank = WAH_RANK_SANGUINARY_GUARD;
        t_check(&t, wah_curse_th_rank_pct(&e.g) == 130,
                "Z14: T-0117 доп. — Сангвинарная гвардия ×1.30");
        /* Скрины: Мостик с ЖАЖДА/ЯРОСТЬ и вылазка с «на грани» */
        emu_init(&e, seed + 211u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.g.marine.thirst = 100u;
        e.g.marine.rage = 70u;
        e.page = EMU_PAGE_BRIDGE;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0117_bridge_thirst100_rage70");
        e.g.state = ST_SORTIE;
        e.page = EMU_PAGE_SORTIE;
        wah_radar_start(&e.g, 2u, e.epoch);
        e.g.marine.rage = 100u;
        t_frames(&t, 30, 0);
        emu_render(&e);
        t_shot(&t, "t0117_sortie_rage100");
        WAH_PRINTF("selftest: Z14 T-0117 rage never drops/roll24h/spill1-4h/rates=ok\n");
    }

    /* ==== Z15. T-0118: Досье — сводка баффов от носимых реликвий
     * (агрегат по ключам, «РЕЛИКВИЙ НЕТ» без реликвий, скролл [A]/[C]) ==== */
    {
        wah_relic_summary sum;
        int i;

        emu_init(&e, seed + 212u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "Z15: T-0118 Мостик");

        /* Пусто: 0 реликвий — строк нет, экран рисует «РЕЛИКВИЙ НЕТ». */
        wah_relic_summary_build(&e.g.progress, &sum);
        t_check(&t, sum.relic_count == 0u && sum.line_count == 0u,
                "Z15: T-0118 без реликвий — сводка пуста (РЕЛИКВИЙ НЕТ)");

        /* T-0121: агрегат 5 реликвий v2 → XP +3+5=+8%, ауспекс −30%,
         * окно крита +5%, AR +10 (T-0127: числа утверждены владельцем). */
        wah_relic_unlock(&e.g.progress, 0u);  /* Жетон 10-й роты: XP +3% */
        wah_relic_unlock(&e.g.progress, 1u);  /* Треснувший ауспекс: ауспекс −10% */
        wah_relic_unlock(&e.g.progress, 2u);  /* Гильза болтера: окно крита +2% */
        wah_relic_unlock(&e.g.progress, 5u);  /* Осколок керамита: AR +5 */
        wah_relic_unlock(&e.g.progress, 14u); /* Фрагмент штандарта: XP +5% */
        wah_relic_summary_build(&e.g.progress, &sum);
        t_check(&t, sum.relic_count == 5u, "Z15: T-0118 счётчик реликвий 5");
        t_check(&t, sum.line_count == 4u, "Z15: T-0118 сводка — 4 строки");
        t_check(&t, t_sum_has(&sum, "ПОЛУЧАЕМЫЙ XP +8%"),
                "Z15: T-0121 XP суммирован 3+5");
        t_check(&t, t_sum_has(&sum, "ПЕРЕЗАРЯДКА АУСПЕКС -30%"),
                "Z15: T-0127 ауспекс −30% кулдаун");
        t_check(&t, t_sum_has(&sum, "ОКНО КРИТА +5%"), "Z15: T-0127 окно крита +5%");
        t_check(&t, t_sum_has(&sum, "МАКС AR +10"), "Z15: T-0127 макс AR +10");

        /* T-0121: Клинок Чемпиона — окно парирования +15% (флаг-строки AR/жажды нет). */
        wah_relic_unlock(&e.g.progress, 20u);
        wah_relic_summary_build(&e.g.progress, &sum);
        t_check(&t, sum.relic_count == 6u && sum.line_count == 5u,
                "Z15: T-0121 Клинок Чемпиона добавляет 1 строку");
        t_check(&t, t_sum_has(&sum, "ОКНО ПАРИРОВАНИЯ +15%"),
                "Z15: T-0121 окно парирования +15%");
        t_check(&t, !t_sum_has(&sum, "ПАРИРОВАНИЕ БЕЗ ЖАЖДЫ"),
                "Z15: T-0121 флага «парирование без жажды» нет");

        /* Скрины: Досье с реликвиями (T-0130: подэкран Мостика), без реликвий, Рота/Дредноут. */
        e.g.state = ST_LIST;
        e.page = EMU_PAGE_BRIDGE;
        e.dossier_open = 1;
        e.dossier_scroll = 0;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_check(&t, e.g.state == ST_LIST && e.dossier_scroll == 0,
                "Z15: T-0118 Досье — подэкран Мостика, скролл 0");
        t_shot(&t, "t0118_dossier_relics_top");

        e.dossier_scroll = 0;
        for (i = 0; i < 40; i++) {
            (void)wah_relic_unlock(&e.g.progress, (uint8_t)i);
        }
        wah_relic_summary_build(&e.g.progress, &sum);
        t_check(&t, sum.relic_count == 40u && sum.line_count == 38u,
                "Z15: T-0127 все 40 реликвий — 38 агрегированных строк");
        t_check(&t, t_sum_has(&sum, "МАКС HP +35"),
                "Z15: T-0127 МАКС HP +15+20=+35");
        t_check(&t, t_sum_has(&sum, "ПОЛУЧАЕМЫЙ XP +28%"),
                "Z15: T-0121 XP +3+5+20=+28%");
        t_check(&t, t_sum_has(&sum, "ИДЕАЛЬНЫЙ ПРИЦЕЛ (ТУСКЛАЯ 100%)"),
                "Z15: T-0121 флаг Маски Героя");
        t_check(&t, t_sum_has(&sum, "СПАСЕНИЕ В ДРЕДНОУТА 100%"),
                "Z15: T-0118 флаг гарантии дредноута");
        emu_render(&e); /* первый кадр — клампит скролл по видимым строкам */
        t_check(&t, e.dossier_scroll == 0, "Z15: T-0118 скролл наверху");
        t_shot(&t, "t0118_dossier_relics_all");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        emu_render(&e);
        t_check(&t, e.dossier_scroll == 3, "Z15: T-0118 [C] листает сводку вниз (+3)");
        t_shot(&t, "t0118_dossier_relics_scroll");
        for (i = 0; i < 60; i++) {
            t_tap(&t, SDLK_RIGHT);
        }
        emu_render(&e);
        t_check(&t, e.dossier_scroll > 3 && e.dossier_scroll < (int)sum.line_count,
                "Z15: T-0118 скролл зажат по последней строке");
        t_shot(&t, "t0118_dossier_relics_bottom");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.dossier_scroll > 0 && e.dossier_scroll < (int)sum.line_count,
                "Z15: T-0118 [A] листает сводку вверх");

        /* Рота Смерти и Дредноут — тот же блок реликвий. */
        e.g.marine.rank = WAH_RANK_DEATH_COMPANY;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0118_dossier_death_company");
        e.g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0118_dossier_dreadnought");

        /* Без реликвий: «РЕЛИКВИЙ НЕТ». T-0130: Досье — подэкран Мостика (Мостик [B]). */
        emu_init(&e, seed + 213u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE); /* TITLE -> MAIN (Мостик) */
        t_tap(&t, SDLK_SPACE); /* [B] на Мостике -> подэкран ДОСЬЕ */
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 1 && e.dossier_scroll == 0,
                "Z15: T-0130 пустое Досье открыто с Мостика (подэкран)");
        t_shot(&t, "t0118_dossier_no_relics");
        WAH_PRINTF("selftest: Z15 T-0118 dossier relic summary/aggregate/scroll/none=ok\n");
    }

    /* ==== Z16. T-0119: Чаша — только Жажда (−40 TH, RG не трогает);
     * Молитва — выбор 6/12 ч, Жажда в ноль, Ярость −5/−12, сон не ускоряет ==== */
    {
        wah_tick_result zres;

        emu_init(&e, seed + 214u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "Z16: T-0119 Мостик");

        /* Чаша: −40 TH, Ярость не тронута (T-0117). */
        e.g.progress.requisitionPoints = 100u;
        e.g.marine.thirst = 70u;
        e.g.marine.rage = 40u;
        t_check(&t, game_ritual_chalice_trial(&e.g, e.epoch, 3) == 0 &&
                        e.g.marine.thirst == 30u && e.g.marine.rage == 40u &&
                        e.g.progress.requisitionPoints == 80u,
                "Z16: T-0119 Чаша — Жажда −40, Ярость не тронута, 20 рекв.");

        /* Карточка Молитвы: выбор 6/12 ч, [A]/[C] переключают. */
        e.g.marine.thirst = 80u;
        e.g.marine.rage = 40u;
        e.page = EMU_PAGE_RITUAL;
        t_tap(&t, SDLK_SPACE); /* ST_MAIN → ST_LIST (РИТУАЛ) */
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT); /* cursor 3 — МОЛИТВА */
        t_tap(&t, SDLK_SPACE); /* [B] — карточка */
        t_check(&t, e.g.state == ST_LIST && e.ritual_card == 1 &&
                        e.ritual_cursor == 3 && e.ritual_prayer_hours == 6,
                "Z16: T-0119 карточка Молитвы — по умолчанию 6 ч");
        emu_render(&e);
        t_shot(&t, "t0119_prayer_card_6h");
        t_tap(&t, SDLK_RIGHT); /* [C] → 12 ч */
        t_check(&t, e.ritual_prayer_hours == 12, "Z16: T-0119 [C] — 12 ч");
        emu_render(&e);
        t_shot(&t, "t0119_prayer_card_12h");
        t_tap(&t, SDLK_LEFT); /* [A] → снова 6 ч */
        t_check(&t, e.ritual_prayer_hours == 6, "Z16: T-0119 [A] — 6 ч");

        /* 12 ч, испытание 3/3 → таймер 43200 с. */
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE); /* [B] НАЧАТЬ → испытание 3 импульса */
        t_check(&t, emu_ritual_trial_active(&e) && emu_ritual_trial_kind(&e) == 4,
                "Z16: T-0119 Молитва — сначала испытание");
        trial_hit_frame(&t);
        trial_hit_frame(&t);
        trial_hit_frame(&t);
        t_check(&t, !emu_ritual_trial_active(&e) &&
                        e.g.marine.activeActionType == WAH_ACTION_RITUAL_ART &&
                        e.g.marine.prayerHours == 12u &&
                        e.g.marine.actionEndEpoch > e.epoch + 43100u &&
                        e.g.marine.actionEndEpoch <= e.epoch + 43200u,
                "Z16: T-0119 Молитва 12 ч — таймер 43200 с пошёл");
        t_frames(&t, 1, 0);
        emu_render(&e);
        t_shot(&t, "t0119_prayer_12h_timer");
        {
            char bl[48];
            t_check(&t, emu_busy_line(&e, bl, sizeof(bl)) == 1 &&
                            strcmp(bl, "ЗАНЯТ: МОЛИТВА (12:00:00)") == 0,
                    "Z16: T-0119 — строка «ЗАНЯТ: МОЛИТВА (12:00:00)»");
        }
        /* Чаша во время Молитвы закрыта. */
        t_check(&t, game_ritual_chalice(&e.g, e.epoch) == -4,
                "Z16: T-0119 — Чаша закрыта, пока идёт Молитва");
        /* Сон/оффлайн не ускоряет: 6 ч — ещё идёт, 12 ч — завершена. */
        emu_advance_offline(&e, 21600u);
        t_check(&t, e.g.marine.activeActionType == WAH_ACTION_RITUAL_ART,
                "Z16: T-0119 — через 6 ч Молитва 12 ч ещё идёт");
        emu_advance_offline(&e, 21600u);
        t_check(&t, e.g.marine.activeActionType == WAH_ACTION_NONE &&
                        e.g.marine.thirst == 0u && e.g.marine.rage == 28u,
                "Z16: T-0119 Молитва 12 ч — Жажда 0, Ярость −12");
        t_frames(&t, 1, 0);
        t_check(&t, strstr(e.toast, "МОЛИТВА: ЖАЖДА В НОЛЬ") != NULL,
                "Z16: T-0119 — тост «МОЛИТВА: ЖАЖДА В НОЛЬ, ЯРОСТЬ -12»");
        t_shot_toast(&t, "t0119_prayer_done_toast");

        /* Ядро: 6 ч / 12 ч без промахов, RG не ниже 0, сон не ускоряет. */
        game_init(&e.g, seed + 215u, 0u);
        e.g.marine.thirst = 90u;
        e.g.marine.rage = 40u;
        t_check(&t, game_ritual_art_start_choice(&e.g, 0u, 6u, 3) == 0 &&
                        e.g.marine.actionEndEpoch == 21600u,
                "Z16: T-0119 Молитва 6 ч — 21600 с");
        game_art_complete(&e.g);
        t_check(&t, e.g.marine.thirst == 0u && e.g.marine.rage == 35u,
                "Z16: T-0119 Молитва 6 ч — Жажда 0, Ярость −5");
        game_init(&e.g, seed + 216u, 0u);
        e.g.marine.thirst = 90u;
        e.g.marine.rage = 40u;
        t_check(&t, game_ritual_art_start_choice(&e.g, 0u, 12u, 3) == 0 &&
                        e.g.marine.actionEndEpoch == 43200u,
                "Z16: T-0119 Молитва 12 ч — 43200 с");
        game_art_complete(&e.g);
        t_check(&t, e.g.marine.thirst == 0u && e.g.marine.rage == 28u,
                "Z16: T-0119 Молитва 12 ч — Жажда 0, Ярость −12");
        game_init(&e.g, seed + 217u, 0u);
        e.g.marine.thirst = 50u;
        e.g.marine.rage = 2u;
        t_check(&t, game_ritual_art_start_choice(&e.g, 0u, 12u, 3) == 0,
                "Z16: T-0119 RG 2 — Молитва 12 ч стартует");
        game_art_complete(&e.g);
        t_check(&t, e.g.marine.rage == 0u, "Z16: T-0119 — Ярость не ниже 0");
        game_init(&e.g, seed + 218u, 0u);
        e.g.marine.thirst = 80u;
        e.g.marine.rage = 25u;
        t_check(&t, game_ritual_art_start_choice(&e.g, 0u, 6u, 3) == 0,
                "Z16: T-0119 6 ч стартует для проверки сна");
        wah_tick_advance_ex(&e.g, 10800u, 1u, &zres);
        t_check(&t, zres.art_done == 0u &&
                        e.g.marine.activeActionType == WAH_ACTION_RITUAL_ART,
                "Z16: T-0119 — оффлайн 3 ч не ускоряет Молитву");
        wah_tick_advance_ex(&e.g, 21600u, 1u, &zres);
        t_check(&t, zres.art_done == 1u && e.g.marine.thirst == 0u &&
                        e.g.marine.rage == 20u,
                "Z16: T-0119 — оффлайн 6 ч: завершена, Жажда 0, Ярость −5");
        WAH_PRINTF("selftest: Z16 T-0119 chalice/prayer 6-12h/choose/clamp/sleep=ok\n");
    }

    /* ==== Z17. T-0121: реликвии v2 — таймеры ритуалов, Маска Героя
     * (DIM_NO_MISS = 100% по тусклой), эвакуация с 1 HP, окно парирования,
     * шансы/кап 75%, Молитва с доп. Яростью ==== */
    {
        int k;

        emu_init(&e, seed + 219u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "Z17: T-0121 Мостик");

        /* Таймеры: база 60 с; с реликвиями −5% (ремонт/лечение) и −10% (Молитва). */
        t_check(&t, game_ritual_repair_sec(&e.g, 10) == 60u &&
                        game_ritual_apothecary_sec(&e.g, 10) == 60u &&
                        game_ritual_art_duration_sec(&e.g, 6u) == 21600u,
                "Z17: T-0121 базовые таймеры 60 с / 6 ч");
        wah_relic_unlock(&e.g.progress, 3u);  /* Инфопланшет: ремонт −5% */
        wah_relic_unlock(&e.g.progress, 6u);  /* Фляга: лечение −5% */
        wah_relic_unlock(&e.g.progress, 13u); /* Резцовый нож: Молитва −10% */
        t_check(&t, game_ritual_repair_sec(&e.g, 10) == 51u &&
                        game_ritual_apothecary_sec(&e.g, 10) == 51u &&
                        game_ritual_art_duration_sec(&e.g, 6u) == 19440u &&
                        game_ritual_art_duration_sec(&e.g, 12u) == 38880u,
                "Z17: T-0127 таймеры: ремонт 51, лечение 51, Молитва 19440/38880 с");
        t_check(&t, game_prayer_rg_relief(&e.g, 6u) == 5 &&
                        game_prayer_rg_relief(&e.g, 12u) == 12,
                "Z17: T-0121 Молитва без бонусов: −5/−12 Ярости");
        wah_relic_unlock(&e.g.progress, 23u); /* Чаша жреца: +2 (6 ч) / +5 (12 ч) */
        t_check(&t, game_prayer_rg_relief(&e.g, 6u) == 7 &&
                        game_prayer_rg_relief(&e.g, 12u) == 17,
                "Z17: T-0121 Чаша жреца: Молитва −7 / −17 Ярости");

        /* Окно парирования: 400 мс → 460 мс с Клинком Чемпиона (+15%). */
        t_check(&t, wah_combat_parry_window_ms(&e.g) == 400u,
                "Z17: T-0121 окно парирования 400 мс");
        wah_relic_unlock(&e.g.progress, 20u);
        t_check(&t, wah_combat_parry_window_ms(&e.g) == 460u,
                "Z17: T-0121 окно парирования +15% → 460 мс");

        /* Шансы: эвакуация 10%, блок удара 6%, мгновенное 15%, кап 75%. */
        t_check(&t, wah_relic_chance_sum(&e.g.progress, WCH_RP_EVAC_CHANCE_PCT) == 0,
                "Z17: T-0121 эвакуация без Медальона — 0%");
        wah_relic_unlock(&e.g.progress, 16u); /* Медальон: эвакуация 10% */
        wah_relic_unlock(&e.g.progress, 10u); /* Печать чистоты: блок 6% */
        wah_relic_unlock(&e.g.progress, 38u); /* Хроника: мгновенное 15% */
        t_check(&t, wah_relic_chance_sum(&e.g.progress, WCH_RP_EVAC_CHANCE_PCT) == 15 &&
                        wah_relic_chance_sum(&e.g.progress, WCH_RP_MELEE_BLOCK_PCT) == 15 &&
                        wah_relic_chance_sum(&e.g.progress, WCH_RP_INSTANT_FINISH_PCT) == 15,
                "Z17: T-0127 шансы: эвакуация 15%, блок 15%, мгновенное 15%");
        t_check(&t, wah_relic_chance_cap(120) == 75 && wah_relic_chance_cap(37) == 37 &&
                        wah_relic_chance_cap(-5) == 0,
                "Z17: T-0121 кап шансов 75%");

        /* Эвакуация Медальона: на переборе сидов — hp 1 и отчёт EVAC (без Дредноута). */
        {
            wah_game tmp;
            int found_evac = 0;

            for (k = 0; k < 2000 && found_evac == 0; k++) {
                game_init(&tmp, (uint64_t)(9000 + k), 1000u);
                (void)wah_relic_unlock(&tmp.progress, 16u);
                tmp.state = ST_SORTIE;
                wah_radar_start(&tmp, 2u, 1000u);
                tmp.marine.activeActionType = WAH_ACTION_SORTIE;
                tmp.marine.hp = 0u;
                if (wah_progression_handle_zero_hp(&tmp) == 1 &&
                    tmp.radar.status == WAH_RADAR_EVAC && tmp.marine.hp == 1u &&
                    tmp.report.kind == WAH_REPORT_EVAC) {
                    found_evac = 1;
                }
            }
            t_check(&t, found_evac == 1,
                    "Z17: T-0121 эвакуация Медальона: 1 HP + отчёт «тяжёлое ранение»");
        }

        /* Тусклая цель: с Маской Героя (DIM_NO_MISS) 10 выстрелов — 0 промахов. */
        emu_init(&e, seed + 220u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z17: T-0121 вылазка стартовала");
        (void)wah_relic_unlock(&e.g.progress, 34u); /* Маска Героя: DIM_NO_MISS */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SWARM, 0u, 900u, 90u, 0u, 99999u);
        e.g.radar.blip_count = 1u;
        e.g.radar.heat = 0u;
        e.g.radar.missed = 0u;
        for (k = 0; k < 10; k++) {
            radar_aim(&e, 0);
            e.g.radar.auspex_ms = 3000u; /* тусклый виден ауспексом */
            e.g.radar.heat = 0u;
            e.g.radar.ammo = e.g.radar.ammo_max;
            e.g.radar.reload_until_ms = 0u;
            e.g.radar.blips[0].lit = 0u;
            e.g.radar.blips[0].lit_age_ms = 99999u;
            t_tap(&t, SDLK_SPACE);
        }
        t_check(&t, e.g.radar.missed == 0u && e.g.radar.blips[0].hp < 900u,
                "Z17: T-0121 Маска Героя: тусклая цель — 10/10 попаданий, 0 промахов");

        /* Блок удара генокрада: 6% — за 400 касаний центра броня иногда цела. */
        emu_init(&e, seed + 221u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        {
            int blocked = 0;

            for (k = 0; k < 400; k++) {
                uint16_t ar0;

                game_init(&e.g, (uint64_t)(6000 + k), 1000u);
                (void)wah_relic_unlock(&e.g.progress, 10u);
                e.g.state = ST_SORTIE;
                e.page = EMU_PAGE_SORTIE;
                wah_radar_start(&e.g, 2u, 1000u);
                clear_radar_blips(&e.g);
                set_blip(&e.g, 0, WAH_BLIP_SINGLE, 2u, 30u, 0u, 1u, 0u);
                e.g.radar.blip_count = 1u;
                ar0 = e.g.marine.armor;
                wah_combat_center_attack(&e.g, 0u);
                if (e.g.marine.armor == ar0) {
                    blocked++;
                }
            }
            t_check(&t, blocked > 20 && blocked < 110,
                    "Z17: T-0127 блок удара генокрада: ~15% (броня цела)");
        }
        WAH_PRINTF("selftest: Z17 T-0121 relics v2 timers/dim100/evac/parry/block/chances=ok\n");
    }

    /* ==== Z18. T-0124: радар — крестик-цель только в луче (ближайшая, потом
     * следующая по дальности), вне луча холостой, кольца вокруг целей убраны ==== */
    {
        int bx = 198; /* яркая одиночка: ring 0, angle 90 → R=78, центр (120,122) */
        int by = 122;

        emu_init(&e, seed + 221u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* T-0125: пункт ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z18: T-0124 — вылазка стартовала (Скаут)");
        e.g.radar.auspex_ms = 0u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;

        /* 1) T-0129: дальний вне луча — не цель, холостой; вплотную (ring 1) вне
         * луча — теперь цель: крестик есть, выстрел бьёт. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 200u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.heat = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == -1,
                "Z18: T-0124 — дальний вне луча: крестика нет");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u &&
                        e.g.radar.ammo == (uint16_t)(e.g.radar.ammo_max - 1u) &&
                        e.g.radar.heat == 8u && e.g.radar.missed == 1u &&
                        e.g.marine.rage >= 1u && strstr(e.flash_text, "ПРОМАХ") != NULL,
                "Z18: T-0149 — без крестика выстрел в пустоту: −1 патрон, +жар, missed++, +Ярость");
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 30u, 270u,
                 0u, 99999u); /* вплотную, вне луча */
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.heat = 0u;
        t_check(&t, wah_radar_blip_point_blank(&e.g.radar, &e.g.radar.blips[0]) == 1u &&
                        wah_combat_aim_target(&e.g) == -1,
                "Z18: T-0134 — вплотную вне луча: крестика нет");
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 2u,
                "Z18: T-0134 — вплотную вне луча цель остаётся видимой");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 30u && e.g.radar.ammo == e.g.radar.ammo_max &&
                        e.g.radar.heat == 0u,
                "Z18: T-0134 доп. — вплотную вне луча: [B] — мили-удар (патрон/нагрев не тронуты)");

        /* 2) Две цели в луче: крестик на ближайшей; выстрел — в неё. */
        clear_radar_blips(&e.g);
        e.g.radar.elapsed_ms = 400u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 88u, 1u, 0u); /* дальняя в луче */
        set_blip(&e.g, 1, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 100u, 96u, 1u, 0u); /* ближняя (малое кольцо) в луче */
        e.g.radar.blip_count = 2u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        t_check(&t, wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[0]) == 1 &&
                        wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[1]) == 1,
                "Z18: T-0124 — обе цели в секторе ±22°");
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z18: T-0134 доп. — ближняя (ring 1) — мили-цель; крестик на дальней в луче");
        t_check(&t, wah_combat_melee_target(&e.g) == 1 &&
                        wah_radar_blip_point_blank(&e.g.radar, &e.g.radar.blips[1]) == 1u,
                "Z18: T-0134 доп. — ближняя в луче всё равно мили-цель (не стреляется)");
        emu_render(&e);
        t_shot(&t, "t0124_two_targets_in_beam");
        e.g.radar.beam_angle = 90u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        e.g.radar.blips[1].lit = 1u;
        e.g.radar.blips[1].lit_age_ms = 0u;
        {
            uint16_t ammo0 = e.g.radar.ammo;
            uint16_t heat0 = e.g.radar.heat;

            t_tap(&t, SDLK_SPACE); /* [B]: приоритет у ближней — мили-удар */
            t_check(&t, e.g.radar.blips[1].hp < 100u && e.g.radar.blips[0].hp == 100u &&
                            e.g.radar.ammo == ammo0 && e.g.radar.heat == heat0,
                    "Z18: T-0134 доп. — [B] при ближнем: мили по ближней, дальняя цела, патрон/нагрев целы");
        }

        /* 3) Ближних нет — [B] стреляет по крестику в луче. */
        e.g.radar.blips[1].active = 0u;
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == 0 &&
                        wah_combat_melee_target(&e.g) == -1,
                "Z18: T-0134 — ближних нет: [B] стреляет по крестику");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 100u,
                "Z18: T-0124 — выстрел следом бьёт следующую по дальности");

        /* 4) «Еле видно» в луче — не цель: крестика нет, холостой. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 0u, 99999u);
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.heat = 0u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 0u &&
                        wah_combat_aim_target(&e.g) == -1,
                "Z18: T-0124 — «еле видно» в луче — не цель, крестика нет");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp == 30u &&
                        e.g.radar.ammo == (uint16_t)(e.g.radar.ammo_max - 1u) &&
                        e.g.radar.heat == 8u,
                "Z18: T-0149 — по «еле видно» выстрел в пустоту: −1 патрон, +жар, без урона");

        /* 5) Визуал: крестик (белый) вокруг цели под лучом, круга-индикатора нет. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 1u, 500u); /* яркая, окно крита истекло */
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.beam_angle = 90u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[0]) == 2u &&
                        wah_combat_aim_target(&e.g) == 0,
                "Z18: T-0124 — яркая цель в луче под крестиком");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, bx - 14, by - 14, bx + 14, by + 14, EMU_COL_WHITE) > 8,
                "Z18: T-0124 — крестик нарисован вокруг цели (белый)");
        t_check(&t, e.fb[(by - 5) * EMU_W + bx] != EMU_COL_PURPLE,
                "Z18: T-0124 — круга-индикатора вокруг цели нет");
        t_shot(&t, "t0124_crosshair");
        e.g.radar.beam_angle = 200u;
        e.g.radar.shot_flash_ms = 0u; /* T-0133: трассер — отдельный слой, гасим для проверки крестика */
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, bx - 14, by - 14, bx + 14, by + 14, EMU_COL_WHITE) == 0,
                "Z18: T-0124 — цель вне луча: крестика нет");
        t_shot(&t, "t0124_no_crosshair");
        e.g.radar.beam_angle = 90u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        e.g.radar.shot_flash_ms = 0u; /* T-0133: трассер — отдельный слой */
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, bx - 14, by - 14, bx + 14, by + 14, EMU_COL_GOLD_BRIGHT) > 4 &&
                        zone_color_pixels(&e, bx - 14, by - 14, bx + 14, by + 14, EMU_COL_WHITE) == 0,
                "Z18: T-0124 — цель в окне крита: крестик золотой");
        t_shot(&t, "t0124_crosshair_crit");
        WAH_PRINTF("selftest: Z18 T-0124 beam-only/crosshair/nearest-next/no-rings=ok\n");
    }

    /* ==== Z19. T-0125: навигация — миссии в ВЫСАДКЕ, имена миссий ==== */
    {
        /* T-0141: 20 миссий (TZ_V9 §3); 3 — cmp01, 4 — orig4. */
        static const char *const NAMES[20] = {
            "СЛЕДЫ В ТРЮМЕ", "ПЕЧАТЬ КАРАНТИНА", "ПЕЧАТЬ РЕЛИКВИИ",
            "СКЛАДЫ СЕРВИТОРОВ", "ИНКУБАТОР", "КАПИТАНСКИЙ МОСТИК",
            "ХОЛОДНЫЕ ТРЮМЫ", "НИЖНИЕ ПАЛУБЫ", "ГИБЕЛЬНЫЙ ГРУЗ", "СУХОЙ ДОК",
            "ГОСПИТАЛЬ", "РЕАКТОРНЫЙ КОРИДОР", "ОРУЖЕЙНАЯ", "ГЕНЕРАТОРНАЯ",
            "ХРЕБЕТ СКИТАЛЬЦА", "ВЕРФЬ", "ГНЕЗДО УЛЬЯ", "ТИХАЯ ПАЛУБА",
            "ВРАТА ГНЕЗДА", "ГНЕЗДО ПАТРИАРХА"
        };
        static const char *const IDS[20] = {
            "tut3", "cm1", "cmp01", "orig4", "cmp03", "cm5",
            "cmp17", "cmp18", "cmp19", "cmp20", "hist4_2", "cmp09",
            "hist3_4", "hist4_1", "cmp12", "cmp04", "hist3_3", "cmp10",
            "cmp11", "hist2_4"
        };
        int i;

        emu_init(&e, seed + 125u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE,
                "Z19: MAIN на Мостике");

        t_check(&t, EMU_PAGE_COUNT == 6 && EMU_PAGE_SORTIE == 1 &&
                        EMU_PAGE_RITUAL == 2 && EMU_PAGE_RELIQUARY == 3 &&
                        EMU_PAGE_CHRONICLE == 4 && EMU_PAGE_COGITATOR == 5,
                "Z19: T-0130 меню из 6 разделов (ДОСЬЕ вкладкой не является)");
        for (i = 1; i <= 20; i++) {
            t_check(&t, strcmp(emu_mission_name(i), NAMES[i - 1]) == 0 &&
                            emu_mission_map(i) != NULL &&
                            strcmp(emu_mission_map(i)->id, IDS[i - 1]) == 0,
                    "Z19: T-0125 имя миссии вместо id карты");
        }
        t_check(&t, strcmp(emu_mission_name(0), "?") == 0 &&
                        strcmp(emu_mission_name(21), "?") == 0,
                "Z19: T-0125 вне 1..20 — «?»");

        /* 1) С Мостика миссии недоступны: [B] открывает ДОСЬЕ (подэкран
         * Мостика, T-0130); долгое [B] — назад на Мостик. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 1 &&
                        e.mission_menu_active == 0 && e.mission_brief_active == 0 &&
                        e.loadout_active == 0 && e.map_active == 0,
                "Z19: T-0130 [B] на Мостике открывает ДОСЬЕ (подэкран), миссии недоступны");
        emu_render(&e);
        t_shot(&t, "t0125_bridge_dossier");
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое [B] в Досье — назад на Мостик */
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 0,
                "Z19: T-0130 из Досье назад — Мостик (раздел 1/6)");
        emu_render(&e);
        t_shot(&t, "t0125_menu");

        /* 2) ВЫСАДКА → первый пункт МИССИИ → список 6 миссий. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE,
                "Z19: T-0125 [C] → ВЫСАДКА (2/7)");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE &&
                        e.sortie_screen == 0 && e.sortie_list_cursor == 0,
                "Z19: T-0125 ВЫСАДКА — список, первый пункт МИССИИ");
        emu_render(&e);
        t_shot(&t, "t0125_sortie");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.sortie_list_cursor == 1, "Z19: T-0125 [C] — пункт ЗАЧИСТКА СКИТАЛЬЦА");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.sortie_list_cursor == 2, "Z19: T-0125 [C] — пункт ПОИСКОВАЯ МИССИЯ");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.sortie_list_cursor == 0, "Z19: T-0125 список ВЫСАДКИ по кругу");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                        e.mission_cursor == 0 && emu_mission_unlocked(&e, 1) &&
                        !emu_mission_unlocked(&e, 2),
                "Z19: T-0125 МИССИИ — список 6 миссий (1 открыта, 2 замок)");
        emu_render(&e);
        t_shot(&t, "t0125_mission_list");

        /* 3) Бриф миссии 1: имя вместо id, [C] НАЗАД → список миссий. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 && e.mission_brief_back == 1 &&
                        e.mission_cursor == 0 && e.loadout_active == 0,
                "Z19: T-0125 список → бриф миссии 1");
        emu_render(&e);
        t_shot(&t, "t0125_brief");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.mission_brief_active == 0 && e.g.state == ST_LIST &&
                        e.sortie_screen == 2 && e.mission_cursor == 0,
                "Z19: T-0125 бриф [C] НАЗАД → список миссий");

        /* 4) Все 20 миссий открываются в бриф по имени (кампания пройдена). */
        e.g.progress.missionsDone = 0xFFFFFu;
        e.g.marine.level = 35u;
        for (i = 1; i <= 20; i++) {
            e.mission_cursor = i - 1;
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.mission_brief_active == 1 && e.mission_cursor == i - 1 &&
                            strcmp(emu_mission_name(e.mission_cursor + 1), NAMES[i - 1]) == 0,
                    "Z19: T-0125 бриф по имени — миссия из 20");
            t_tap(&t, SDLK_RIGHT); /* [C] НАЗАД */
        }
        t_check(&t, e.mission_brief_active == 0 && e.g.state == ST_LIST &&
                        e.sortie_screen == 2,
                "Z19: T-0125 после 20 брифов снова список миссий");
        e.g.progress.missionsDone = 0u;
        e.g.marine.level = 1u;

        /* 5) Навигация списка ВЫСАДКИ после возврата из миссий. */
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0 &&
                        e.sortie_list_cursor == 0,
                "Z19: T-0125 долгое [B] из списка миссий → список ВЫСАДКИ");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.sortie_screen == 1 && e.sortie_mode == 0,
                "Z19: T-0125 пункт ЗАЧИСТКА → экран радара");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.sortie_screen == 0 && e.sortie_list_cursor == 1,
                "Z19: T-0125 назад к списку ВЫСАДКИ (пункт ЗАЧИСТКА)");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE,
                "Z19: T-0125 долгое [B] из ВЫСАДКИ → в карусель");
        WAH_PRINTF("selftest: Z19 T-0125 nav (7 pages/no-missions-on-bridge/sortie-missions/names/brief/list-back)=ok\n");
    }


    /* ==== Z20. T-0127: числа реликвий по T-0122 (владелец, 24.12):
     * 25 правок чисел, #5 −50% Ярости за прорыв (2→1), #31 −25% всей Ярости
     * в бою, #40 −50% нагрев + +5 к магазину, #38 окно крита не зависит от
     * fade (луч +15%), округление отрицательных % вниз ==== */
    {
        struct z20_row {
            uint8_t relic;
            uint8_t key;
            int val;
        };
        static const struct z20_row rows[] = {
            { 0u, WCH_RP_XP_BONUS_PCT, 3 },            /* №1 без изменений */
            { 1u, WCH_RP_AUSPEX_COOLDOWN_PCT, -30 },   /* №2 */
            { 2u, WCH_RP_CRIT_WINDOW_BONUS_PCT, 5 },   /* №3 */
            { 3u, WCH_RP_TIMER_REPAIR_PCT, -15 },      /* №4 */
            { 4u, WCH_RP_COMBAT_RAGE_GROWTH_PCT, -50 },/* №5 */
            { 5u, WCH_RP_ARMOR_MAX_BONUS, 10 },        /* №6 */
            { 6u, WCH_RP_TIMER_HEAL_PCT, -15 },        /* №7 */
            { 7u, WCH_RP_PATROL_LOOT_BONUS_PCT, 1 },   /* №8 */
            { 8u, WCH_RP_PASSIVE_THIRST_PCT, -10 },    /* №9 */
            { 9u, WCH_RP_DAY_ORDER_REWARD_PCT, 50 },   /* №10 */
            { 10u, WCH_RP_MELEE_BLOCK_PCT, 15 },       /* №11 */
            { 11u, WCH_RP_COOLING_BONUS_PCT, 20 },     /* №12 охлаждение */
            { 11u, WCH_RP_HEAT_GAIN_PCT, -15 },        /* №12 нагрев */
            { 12u, WCH_RP_ARMOR_MAX_BONUS, 15 },       /* №13 */
            { 13u, WCH_RP_TIMER_PRAYER_PCT, -10 },     /* №14 без изменений */
            { 15u, WCH_RP_CRIT_WINDOW_BONUS_PCT, 8 },  /* №16 */
            { 16u, WCH_RP_EVAC_CHANCE_PCT, 15 },       /* №17 */
            { 17u, WCH_RP_HP_MAX_BONUS, 15 },          /* №18 */
            { 19u, WCH_RP_POST_BATTLE_THIRST_PCT, -15 }, /* №20 */
            { 22u, WCH_RP_PATROL_LOOT_BONUS_PCT, 3 },  /* №23 патруль */
            { 22u, WCH_RP_RELIC_FIND_MISSION_PCT, 8 }, /* №23 миссии */
            { 24u, WCH_RP_ARMOR_DAMAGE_TAKEN_PCT, -15 }, /* №25 */
            { 26u, WCH_RP_CRIT_WINDOW_BONUS_PCT, 12 }, /* №27 */
            { 27u, WCH_RP_AUSPEX_COOLDOWN_PCT, -35 },  /* №28 */
            { 28u, WCH_RP_HP_MAX_BONUS, 20 },          /* №29 HP */
            { 28u, WCH_RP_ARMOR_MAX_BONUS, 20 },       /* №29 AR */
            { 29u, WCH_RP_PATROL_LOOT_BONUS_PCT, 5 },  /* №30 патруль */
            { 29u, WCH_RP_RELIC_FIND_MISSION_PCT, 15 }, /* №30 миссии */
            { 29u, WCH_RP_TIER3_LOOT_BONUS_PCT, 15 },  /* №30 вес III */
            { 30u, WCH_RP_PASSIVE_THIRST_PCT, -25 },   /* №31 Жажда */
            { 30u, WCH_RP_COMBAT_RAGE_ALL_PCT, -25 },  /* №31 Ярость в бою */
            { 37u, WCH_RP_BEAM_SPEED_PCT, 15 },        /* №38 луч */
            { 37u, WCH_RP_BLIP_FADE_PCT, 15 },         /* №38 fade */
            { 39u, WCH_RP_HEAT_GAIN_PCT, -50 },        /* №40 нагрев */
            { 39u, WCH_RP_AMMO_MAX_BONUS, 5 }          /* №40 магазин */
        };
        size_t zi;
        int zbad = 0;
        wah_game tg;

        for (zi = 0; zi < sizeof(rows) / sizeof(rows[0]); zi++) {
            game_init(&tg, seed + 400u + (uint64_t)zi, 0u);
            (void)wah_relic_unlock(&tg.progress, rows[zi].relic);
            if (wah_relic_param_sum(&tg.progress, rows[zi].key) != rows[zi].val) {
                zbad++;
                WAH_PRINTF("selftest: Z20 MISMATCH relic %u key %u: %d != %d\n",
                           (unsigned)rows[zi].relic, (unsigned)rows[zi].key,
                           (int)wah_relic_param_sum(&tg.progress, rows[zi].key),
                           rows[zi].val);
            }
        }
        t_check(&t, zbad == 0,
                "Z20: T-0127 числа 35 проверок (25 реликвий) совпадают с T-0122");

        /* #5: прорыв цели к центру — база 2 RG, с «Клятвой» (−50%) 1 RG. */
        {
            int base_rg, oath_rg;

            game_init(&tg, seed + 460u, 0u);
            tg.marine.rank = WAH_RANK_SERGEANT;
            tg.marine.rage = 0u;
            tg.state = ST_SORTIE;
            wah_radar_start(&tg, 2u, 1000u);
            clear_radar_blips(&tg);
            set_blip(&tg, 0, WAH_BLIP_SINGLE, 2u, 300u, 0u, 1u, 0u);
            tg.radar.blip_count = 1u;
            wah_combat_center_attack(&tg, 0u);
            base_rg = (int)tg.marine.rage;

            game_init(&tg, seed + 461u, 0u);
            tg.marine.rank = WAH_RANK_SERGEANT;
            tg.marine.rage = 0u;
            (void)wah_relic_unlock(&tg.progress, 4u); /* №5 Клятва на пергаменте */
            tg.state = ST_SORTIE;
            wah_radar_start(&tg, 2u, 1000u);
            clear_radar_blips(&tg);
            set_blip(&tg, 0, WAH_BLIP_SINGLE, 2u, 300u, 0u, 1u, 0u);
            tg.radar.blip_count = 1u;
            wah_combat_center_attack(&tg, 0u);
            oath_rg = (int)tg.marine.rage;

            t_check(&t, base_rg == 2 && oath_rg == 1,
                    "Z20: T-0127 #5 Клятва: прорыв 2 RG → 1 RG (округление вниз)");
        }

        /* #31: «Слеза Сангвиния» — −25% всей Ярости в бою (прорыв 2→1, эвакуация 3→2). */
        {
            int breach_rg, evac_rg;

            game_init(&tg, seed + 462u, 0u);
            tg.marine.rank = WAH_RANK_SERGEANT;
            tg.marine.rage = 0u;
            (void)wah_relic_unlock(&tg.progress, 30u); /* №31 Слеза Сангвиния */
            tg.state = ST_SORTIE;
            wah_radar_start(&tg, 2u, 1000u);
            clear_radar_blips(&tg);
            set_blip(&tg, 0, WAH_BLIP_SINGLE, 2u, 300u, 0u, 1u, 0u);
            tg.radar.blip_count = 1u;
            wah_combat_center_attack(&tg, 0u);
            breach_rg = (int)tg.marine.rage;

            game_init(&tg, seed + 463u, 0u);
            tg.marine.rank = WAH_RANK_SERGEANT;
            tg.marine.rage = 0u;
            (void)wah_relic_unlock(&tg.progress, 30u);
            wah_curse_add_rage_src(&tg, 3, WAH_CURSE_SRC_EVAC);
            evac_rg = (int)tg.marine.rage;

            t_check(&t, breach_rg == 1 && evac_rg == 2,
                    "Z20: T-0127 #31 Слеза: Ярость боя −25% (прорыв 2→1, эвакуация 3→2)");
        }

        /* #40: «Первый Капитан» — +5 к магазину (болтер 30→35); у Гвардии
         * (только ближний бой) магазина нет — 0, без поломки. */
        {
            game_init(&tg, seed + 464u, 0u);
            tg.radar.status = WAH_RADAR_ACTIVE;
            wah_combat_radar_loadout(&tg, WAH_W_BOLTER);
            t_check(&t, tg.radar.ammo_max == 30u, "Z20: T-0127 болтер без реликвии — 30");
            (void)wah_relic_unlock(&tg.progress, 39u); /* №40 Первый Капитан */
            wah_combat_radar_loadout(&tg, WAH_W_BOLTER);
            t_check(&t, tg.radar.ammo_max == 35u && tg.radar.ammo == 35u,
                    "Z20: T-0127 #40 капитан: магазин болтера 30→35 (+5)");
            wah_combat_radar_loadout(&tg, -1); /* Гвардия: глефа, ближний бой */
            t_check(&t, tg.radar.ammo_max == 0u && tg.radar.melee_only == 1u,
                    "Z20: T-0127 #40 у Гвардии (ближний бой) магазин 0, не ломается");
        }

        /* #38: «Кристалл Астрономикона» — луч +15% (6500→5652), блипы +15%
         * (T-0133: fade 1300→1495), окно крита то же (225 мс) — от fade не зависит. */
        {
            game_init(&tg, seed + 465u, 0u);
            t_check(&t, wah_combat_crit_window_ms(&tg) == 225u &&
                            wah_combat_beam_period_ms(&tg) == WAH_RADAR_BEAM_MS,
                    "Z20: T-0127 база: окно крита 225 мс, луч 5000 мс");
            (void)wah_relic_unlock(&tg.progress, 37u); /* №38 Кристалл */
            tg.state = ST_SORTIE;
            wah_radar_start(&tg, 2u, 1000u);
            t_check(&t, wah_combat_crit_window_ms(&tg) == 225u &&
                            wah_combat_beam_period_ms(&tg) == 5652u &&
                            tg.radar.fade_ms == 1495u,
                    "Z20: T-0127 #38 кристалл: луч 5652 мс, fade 1495 мс, окно крита 225 мс");
        }
        WAH_PRINTF("selftest: Z20 T-0127 relic numbers (#5 2->1, #31 -25%%, #40 ammo+5, #38 crit window)=ok\n");
    }

    /* ==== Z21. T-0134: радар — крестик и огонь ТОЛЬКО по цели в луче
     * (исключение T-0129 для ring 1 отменено); луч ушёл — крестика нет;
     * после гибели — следующая В ЛУЧЕ; очередь пересчитывает цель по лучу ==== */
    {
        emu_init(&e, seed + 222u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_frames(&t, 8, 0); /* T-0130: дождаться конца шторки перехода */
        t_check(&t, e.sortie_screen == 1 && e.g.state == ST_LIST,
                "Z21: T-0134 — экран описания ЗАЧИСТКИ СКИТАЛЬЦА");
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z21: T-0134 — вылазка стартовала (Скаут)");
        e.g.radar.auspex_ms = 0u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.elapsed_ms = 400u;

        /* 1) Дальний (ring 0) в луче + ближний (ring 1) вне луча: крестик на
         * дальнем в луче, на ближнем крестика нет (красный круг); [B] при
         * ближнем бьёт мили (приоритет ring 1), патрон/нагрев целы; ближних нет
         * — [B] стреляет по крестику в луче. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 90u, 1u, 500u); /* яркая, окно крита истекло */
        set_blip(&e.g, 1, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 100u, 270u, 0u, 99999u);
        e.g.radar.blip_count = 2u;
        e.g.radar.beam_angle = 90u;
        t_check(&t, wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[0]) == 1 &&
                        wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[1]) == 0,
                "Z21: T-0134 — дальний в луче, ближний вне луча");
        t_check(&t, wah_radar_blip_point_blank(&e.g.radar, &e.g.radar.blips[1]) == 1u &&
                        wah_radar_blip_state(&e.g.radar, &e.g.radar.blips[1]) == 2u,
                "Z21: T-0134 — ближний (ring 1) виден, но вне луча — не цель");
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z21: T-0134 — крестик на дальней в луче, не на ближнем");
        t_check(&t, wah_combat_melee_target(&e.g) == 1,
                "Z21: T-0134 доп. — ближний вне луча — мили-цель (приоритет [B])");
        e.flash_until_ms = 0u; /* убрать «ХОЛОСТОЙ» от тапов старта для чистого скрина */
        e.flash_text[0] = '\0';
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 198 - 14, 122 - 14, 198 + 14, 122 + 14, EMU_COL_WHITE) > 8 &&
                        zone_color_pixels(&e, 106 - 8, 122 - 8, 106 + 8, 122 + 8,
                                          EMU_COL_WHITE) == 0,
                "Z21: T-0134 — визуал: крестик на дальней в луче, на ближнем вне луча пусто");
        t_shot(&t, "t0134_crosshair_in_beam");
        {
            uint16_t ammo0 = e.g.radar.ammo;
            uint16_t heat0 = e.g.radar.heat;

            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.blips[1].hp < 100u && e.g.radar.blips[0].hp == 100u &&
                            e.g.radar.ammo == ammo0 && e.g.radar.heat == heat0,
                    "Z21: T-0134 доп. — [B] при ближнем: мили-удар, дальняя цела, патрон/нагрев целы");
        }
        e.g.radar.blips[1].active = 0u; /* ближних нет — [B] стреляет по крестику */
        e.g.radar.blip_count = 1u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 500u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 100u && e.g.radar.ammo == e.g.radar.ammo_max - 1u,
                "Z21: T-0134 — ближних нет: выстрел бьёт дальнего в луче (патрон −1)");

        /* 2) Луч ушёл (200°), ближних нет — в луче никого: крестика нет, [B] холостой. */
        e.g.radar.beam_angle = 200u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.heat = 0u;
        e.g.radar.missed = 0u;
        e.g.radar.shot_flash_ms = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == -1 && wah_combat_melee_target(&e.g) == -1,
                "Z21: T-0134 — луч ушёл, ближних нет: крестика нет, бить некого");
        e.flash_until_ms = 0u;
        e.flash_text[0] = '\0';
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 198 - 14, 122 - 14, 198 + 14, 122 + 14, EMU_COL_WHITE) == 0 &&
                        zone_color_pixels(&e, 106 - 8, 122 - 8, 106 + 8, 122 + 8, EMU_COL_WHITE) == 0,
                "Z21: T-0134 — визуал: луч ушёл — крестиков нет");
        t_shot(&t, "t0134_target_out_beam");
        {
            uint16_t hp0 = e.g.radar.blips[0].hp;

            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.blips[0].hp == hp0 &&
                            e.g.radar.ammo == (uint16_t)(e.g.radar.ammo_max - 1u) &&
                            e.g.radar.missed == 1u &&
                            strstr(e.flash_text, "ПРОМАХ") != NULL,
                    "Z21: T-0149 — без цели в луче и без ближних выстрел в пустоту (−1 патрон)");
        }
        /* вернуть ближнюю (ring 1 вне луча, целую) для блока 3 */
        e.g.radar.blips[1].active = 1u;
        e.g.radar.blips[1].hp = 100u;
        e.g.radar.blips[1].max_hp = 100u;
        e.g.radar.blips[1].kind = WAH_BLIP_SINGLE;
        e.g.radar.blips[1].ring = (uint8_t)(e.g.radar.rings - 1u);
        e.g.radar.blips[1].angle = 270u;
        e.g.radar.blips[1].lit = 0u;
        e.g.radar.blips[1].lit_age_ms = 99999u;
        e.g.radar.blip_count = 2u;

        /* 3) T-0134 поправка 24.12: ближний (ring 1) в луче — всё равно
         * мили-цель: крестика нет, [B] = мили-удар по нему (без патронов и без
         * нагрева), визуал — КРАСНЫЙ КРУГ вокруг блипа. */
        e.g.radar.beam_angle = 270u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.heat = 0u;
        e.g.radar.reload_until_ms = 0u;
        t_check(&t, wah_combat_aim_target(&e.g) == -1,
                "Z21: T-0134 доп. — луч на ближнем (ring 1): крестика нет");
        t_check(&t, wah_combat_melee_target(&e.g) == 1,
                "Z21: T-0134 доп. — ближний (ring 1) в луче — мили-цель");
        e.flash_until_ms = 0u;
        e.flash_text[0] = '\0';
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 106 - 16, 122 - 16, 106 + 16, 122 + 16,
                                      EMU_COL_RED_BRIGHT) > 8 &&
                        zone_color_pixels(&e, 106 - 8, 122 - 8, 106 + 8, 122 + 8,
                                          EMU_COL_WHITE) == 0,
                "Z21: T-0134 доп. — визуал: красный круг вокруг ближней, крестика нет");
        t_shot(&t, "t0134_melee_red_circle");
        {
            uint16_t ammo0 = e.g.radar.ammo;
            uint16_t heat0 = e.g.radar.heat;

            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.blips[1].hp < 100u && e.g.radar.ammo == ammo0 &&
                            e.g.radar.heat == heat0,
                    "Z21: T-0134 доп. — [B] по ближнему в луче — мили-удар (патрон/нагрев целы)");
        }

        /* 4) Дальняя в луче + две ближние (в луче и вне луча): крестик только на
         * дальней (вне мили-зоны); [B] при ближних — мили-удар по ближайшей
         * (приоритет ring 1), дальняя цела, патрон/нагрев целы; ближних нет —
         * [B] стреляет по крестику в луче. */
        clear_radar_blips(&e.g);
        e.g.radar.elapsed_ms = 400u;
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 88u, 1u, 0u);       /* дальняя в луче */
        set_blip(&e.g, 1, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 100u, 96u, 1u, 0u);       /* ближняя (малое кольцо) в луче */
        set_blip(&e.g, 2, WAH_BLIP_SINGLE, 1u, 100u, 270u, 0u, 99999u);  /* ближняя вне луча */
        e.g.radar.blip_count = 3u;
        e.g.radar.beam_angle = 90u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        t_check(&t, wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[1]) == 1 &&
                        wah_combat_blip_in_beam(&e.g, &e.g.radar.blips[2]) == 0,
                "Z21: T-0134 — две в луче и одна ближняя вне луча");
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z21: T-0134 — крестик только на дальней в луче (вне мили-зоны)");
        t_check(&t, wah_combat_melee_target(&e.g) == 1,
                "Z21: T-0134 доп. — ближняя в луче (ring 1) — мили-цель, не крестик");
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        e.g.radar.blips[1].lit = 1u;
        e.g.radar.blips[1].lit_age_ms = 0u;
        {
            uint16_t ammo0 = e.g.radar.ammo;
            uint16_t heat0 = e.g.radar.heat;

            t_tap(&t, SDLK_SPACE); /* [B]: у ближних приоритет — мили-удар по ближней */
            t_check(&t, e.g.radar.blips[1].hp < 100u &&
                            e.g.radar.blips[0].hp == 100u && e.g.radar.blips[2].hp == 100u &&
                            e.g.radar.ammo == ammo0 && e.g.radar.heat == heat0,
                    "Z21: T-0134 доп. — [B] с ближними: мили по ближней, дальняя цела, патрон/нагрев целы");
        }
        e.g.radar.blips[1].active = 0u; /* ближние убраны: [B] стреляет по крестику */
        e.g.radar.blips[2].active = 0u;
        e.g.radar.blip_count = 1u;
        e.g.radar.blips[0].hp = 100u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.blips[0].lit = 1u;
        e.g.radar.blips[0].lit_age_ms = 0u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.blips[0].hp < 100u &&
                        e.g.radar.ammo == e.g.radar.ammo_max - 1u,
                "Z21: T-0134 — ближних нет: [B] стреляет по крестику в луче (патрон −1)");

        /* 5) Очередь Опустошителя (2 выстрела): при ближних [B] — мили-удар,
         * патроны целы; без ближних 1-й выстрел убивает дальнюю в луче, 2-й
         * патрон не тратит (в луче больше нет крестика). */
        {
            uint16_t ammo0;

            e.g.marine.rank = WAH_RANK_DEVASTATOR;
            wah_combat_radar_loadout(&e.g, WAH_W_HEAVY_BOLTER);
            e.g.radar.reload_until_ms = 0u;
            e.g.radar.heat = 0u;
            clear_radar_blips(&e.g);
            set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 90u, 1u, 0u);       /* дальняя в луче */
            set_blip(&e.g, 1, WAH_BLIP_SINGLE, (uint8_t)(e.g.radar.rings - 1u), 100u, 96u, 1u, 0u);       /* ближняя (малое кольцо) в луче */
            set_blip(&e.g, 2, WAH_BLIP_SINGLE, 1u, 100u, 270u, 0u, 99999u);  /* ближняя ВНЕ луча */
            e.g.radar.blip_count = 3u;
            e.g.radar.beam_angle = 90u;
            ammo0 = e.g.radar.ammo;
            t_check(&t, wah_combat_weapon(WAH_RANK_DEVASTATOR)->shots == 2u,
                    "Z21: T-0134 — Опустошитель: очередь 2 выстрела");
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.blips[1].hp < 100u && e.g.radar.blips[0].hp == 100u &&
                            e.g.radar.ammo == ammo0,
                    "Z21: T-0134 доп. — при ближних [B] бьёт мили, патроны не тратятся");
            e.g.radar.blips[1].active = 0u;
            e.g.radar.blips[2].active = 0u;
            e.g.radar.blip_count = 1u;
            e.g.radar.blips[0].hp = 1u;
            e.g.radar.blips[0].lit = 1u;
            e.g.radar.blips[0].lit_age_ms = 0u;
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.radar.blips[0].active == 0u && e.g.radar.ammo == ammo0 - 1u,
                    "Z21: T-0134 — очередь: 1-й убил дальнюю в луче, 2-й не тратится (в луче пусто)");
            e.g.marine.rank = WAH_RANK_SCOUT;
        }
        WAH_PRINTF("selftest: Z21 T-0134 beam-only + melee ring1 (red circle/[B] melee/priority/queue)=ok\n");

    }

    /* ==== Z22. T-0131: отзыв патруля — ОТОЗВАТЬ? [B] ДА / [C] НЕТ, 0 наград,
     * TH +5, HP = min(текущее, 20% maxHP), RG +3, патруль снят, боец свободен ==== */
    {
        int maxhp;
        int cap;
        uint32_t req0;
        uint32_t xp0;
        uint32_t kills0;
        uint32_t sorties0;

        emu_init(&e, seed + 260u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE); /* TITLE -> MAIN */
        e.g.marine.hp = 80u;
        e.g.marine.armor = 50u;
        e.g.marine.thirst = 20u;
        e.g.marine.rage = 10u;
        e.g.progress.requisitionPoints = 7u;
        e.g.marine.xp = 0u;
        e.g.marine.killsTotal = 0u;
        e.g.marine.sortiesDone = 0u;
        req0 = e.g.progress.requisitionPoints;
        xp0 = e.g.marine.xp;
        kills0 = e.g.marine.killsTotal;
        sorties0 = e.g.marine.sortiesDone;
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* список ВЫСАДКИ */
        t_sortie_pick_mode(&t, 2); /* ПОИСКОВАЯ МИССИЯ */
        t_check(&t, e.sortie_screen == 1 && e.sortie_mode == 1,
                "Z22: экран поисковой миссии (патрули)");
        t_tap(&t, SDLK_SPACE); /* патруль 1 ч -> заставка «ВЫСАДКА» */
        t_tap(&t, SDLK_SPACE); /* [B] скип заставки */
        t_check(&t, e.g.state == ST_PATROL_AWAY &&
                        e.g.marine.activeActionType == WAH_ACTION_PATROL &&
                        e.g.marine.actionParam == 1u,
                "Z22: патруль 1 ч активен");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 195, 239, 206, EMU_COL_RED_BRIGHT) > 0,
                "Z22: экран патруля — подсказка «ДОЛГО [B] — ОТОЗВАТЬ»");
        t_shot(&t, "t0131_patrol_away");
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое [B] */
        t_check(&t, e.patrol_cancel_confirm == 1 &&
                        e.g.marine.activeActionType == WAH_ACTION_PATROL &&
                        e.g.state == ST_PATROL_AWAY,
                "Z22: долгое [B] — подтверждение «ОТОЗВАТЬ?»");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 20, 62, 219, 173, EMU_COL_RED_BRIGHT) > 0 &&
                        zone_color_pixels(&e, 20, 62, 219, 173, EMU_COL_GOLD_BRIGHT) > 0,
                "Z22: модалка ОТОЗВАТЬ? [B] ДА / [C] НЕТ нарисована");
        t_shot(&t, "t0131_confirm");
        t_tap(&t, SDLK_RIGHT); /* [C] НЕТ */
        t_check(&t, e.patrol_cancel_confirm == 0 &&
                        e.g.marine.activeActionType == WAH_ACTION_PATROL &&
                        e.g.state == ST_PATROL_AWAY && e.g.marine.thirst == 20u &&
                        e.g.marine.hp == 80u,
                "Z22: [C] НЕТ — патруль не отменён");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.patrol_cancel_confirm == 1, "Z22: повторно открыта модалка");
        t_tap(&t, SDLK_SPACE); /* [B] ДА */
        t_check(&t, e.patrol_cancel_confirm == 0 && e.g.state == ST_RESULT &&
                        e.g.report.valid == 1u &&
                        e.g.report.kind == WAH_REPORT_PATROL_CANCEL &&
                        e.g.report.evac == 1u,
                "Z22: [B] ДА — патруль отозван, сводка");
        t_check(&t, e.g.report.xp == 0u && e.g.report.req == 0u &&
                        e.g.report.kills == 0u && e.g.report.missed == 0u &&
                        e.g.report.ar_dmg == 0u && e.g.report.hp_dmg == 0u &&
                        e.g.report.relic == -1,
                "Z22: награды 0 (XP/рекв/фраги/урон/реликвии)");
        t_check(&t, e.g.progress.requisitionPoints == req0 && e.g.marine.xp == xp0 &&
                        e.g.marine.killsTotal == kills0 &&
                        e.g.marine.sortiesDone == sorties0,
                "Z22: счётчики наград не изменились");
        maxhp = (int)wah_max_hp(&e.g.progress, &e.g.marine);
        cap = maxhp * (int)WAH_PATROL_CANCEL_HP_PCT / 100;
        if (maxhp > 0 && cap == 0) {
            cap = 1;
        }
        t_check(&t, e.g.marine.hp == (uint16_t)cap && e.g.marine.hp <= 80u,
                "Z22: HP = min(80, 20% maxHP) — тяжёлое ранение");
        t_check(&t, e.g.marine.thirst == 25u && e.g.marine.rage == 13u &&
                        wah_curse_rg_src(&e.g, WAH_CURSE_SRC_EVAC) == 3 &&
                        e.g.marine.activeActionType == WAH_ACTION_RESULT &&
                        e.g.marine.actionParam == 0u &&
                        e.g.marine.actionEndEpoch == e.g.marine.lastUpdateEpoch,
                "Z22: TH +5, RG +3 (ЭВАК), таймер/счётчик патруля сняты");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 168, 239, 180, EMU_COL_RED_BRIGHT) > 0,
                "Z22: сводка — «ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН»");
        t_shot(&t, "t0131_result_cancel");
        t_tap(&t, SDLK_RIGHT); /* [C] ПРОДОЛЖИТЬ */
        t_check(&t, e.g.state == ST_MAIN && e.g.marine.activeActionType == WAH_ACTION_NONE,
                "Z22: после сводки патруль снят, боец свободен");
        t_check(&t, fsm_start_patrol(&e.g, 1u, e.epoch) == 0,
                "Z22: после отмены снова можно в патруль");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 196, 239, 205, EMU_COL_RED_BRIGHT) > 0,
                "Z22: в Логове на Мостике подсказка «ДОЛГО [C] — ОТОЗВАТЬ»");
        t_shot(&t, "t0131_bridge_patrol");
        t_hold(&t, SDLK_RIGHT, 1100.0); /* долгое [C] */
        t_check(&t, e.patrol_cancel_confirm == 1 && e.g.state == ST_MAIN,
                "Z22: долгое [C] в Логове — подтверждение ОТОЗВАТЬ?");
        t_tap(&t, SDLK_RIGHT); /* [C] НЕТ */
        t_check(&t, e.patrol_cancel_confirm == 0 &&
                        e.g.marine.activeActionType == WAH_ACTION_PATROL,
                "Z22: [C] НЕТ в Логове — патруль жив");
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* список ВЫСАДКИ (активное задание) */
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 0,
                "Z22: список ВЫСАДКИ при активном патруле");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 0, 176, 239, 192, EMU_COL_RED_BRIGHT) > 0,
                "Z22: в списке активное задание — «[B] ОТОЗВАТЬ»");
        t_shot(&t, "t0131_list_recall");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.patrol_cancel_confirm == 1 && e.g.state == ST_LIST,
                "Z22: [B] в списке активных заданий — ОТОЗВАТЬ?");
        e.g.marine.hp = 10u; /* ниже потолка 20% — остаётся 10 */
        t_tap(&t, SDLK_SPACE); /* [B] ДА */
        t_check(&t, e.g.state == ST_RESULT &&
                        e.g.report.kind == WAH_REPORT_PATROL_CANCEL &&
                        e.g.marine.hp == 10u,
                "Z22: HP 10 < 20% — остаётся 10; сводка отзыва");
        t_tap(&t, SDLK_RIGHT); /* [C] ПРОДОЛЖИТЬ */
        t_check(&t, e.g.state == ST_MAIN && e.g.marine.activeActionType == WAH_ACTION_NONE,
                "Z22: патруль снят, боец свободен");
        t_check(&t, fsm_start_sortie(&e.g, 2u, e.epoch) == 0,
                "Z22: после отмены снова можно в вылазку");
        WAH_PRINTF("selftest: Z22 T-0131 recall patrol (confirm/0 rewards/TH+5/HP20/RG+3/freed)=ok\n");
    }

    /* ==== Z23. T-0132: «УСКОРЕНИЕ ×5» — ускоряет ТОЛЬКО XP ×5, таймеры Логова /5
     * и патрули /5; тики TH/RG, радар, вылазки, сон/оффлайн, Рота Смерти — ×1;
     * маркер [X5] в шапке и подпись «УСКОРЕНИЕ: X5/X1» в Когитаторе ==== */
    {
        wah_game g;
        wah_tick_result tr;
        int p0;
        int p1;

        /* выкл: всё ×1 */
        game_init(&g, seed + 223u, 0u);
        t_check(&t, game_time_scale(&g) == 1u && game_xp_mult(&g) == 1u &&
                        fsm_indicator_x5(&g) == 0,
                "Z23: T-0132 — выкл: масштаб 1, XP ×1, маркера нет");
        t_check(&t, game_patrol_duration_sec(&g, 1u) == 3600u &&
                        game_ritual_art_start_choice(&g, 0u, 6u, 3) == 0 &&
                        g.marine.actionEndEpoch == 21600u,
                "Z23: T-0132 — выкл: патруль 1 ч = 3600 с, Молитва 6 ч = 21600 с");

        /* вкл: XP ×5, маркер, Молитва /5, патруль /5 */
        game_set_time_scale(&g, 5u, 0u);
        t_check(&t, game_time_scale(&g) == 5u && game_xp_mult(&g) == 5u &&
                        fsm_indicator_x5(&g) == 1,
                "Z23: T-0132 — вкл: масштаб 5, XP ×5, маркер [X5]");
        game_init(&g, seed + 224u, 0u);
        game_set_time_scale(&g, 5u, 0u);
        t_check(&t, game_ritual_art_start_choice(&g, 0u, 6u, 3) == 0 &&
                        g.marine.actionEndEpoch == 4320u,
                "Z23: T-0132 — вкл: Молитва 6 ч = 4320 с (3600×6/5)");
        game_init(&g, seed + 224u, 1000u);
        game_set_time_scale(&g, 5u, 1000u);
        t_check(&t, game_ritual_art_start_choice(&g, 1000u, 12u, 3) == 0 &&
                        g.marine.actionEndEpoch == 1000u + 8640u,
                "Z23: T-0132 — вкл: Молитва 12 ч = 8640 с (43200/5)");
        game_init(&g, seed + 225u, 0u);
        game_set_time_scale(&g, 5u, 0u);
        t_check(&t, game_patrol_duration_sec(&g, 1u) == 720u &&
                        game_patrol_duration_sec(&g, 2u) == 1440u &&
                        game_patrol_duration_sec(&g, 3u) == 2160u,
                "Z23: T-0132 — вкл: патрули 1/2/3 ч = 720/1440/2160 с (÷5)");

        /* тики TH/RG — ×1 (пассивный тик всегда 60 мин) */
        game_init(&g, seed + 226u, 0u);
        game_set_time_scale(&g, 5u, 0u);
        g.marine.thirst = 15u;
        g.marine.lastUpdateEpoch = 0u;
        wah_tick_advance_ex(&g, 300u, 0u, &tr);
        t_check(&t, tr.ticks == 0u && g.marine.thirst == 15u &&
                        wah_tick_interval_sec(&g) == 3600u,
                "Z23: T-0132 — тики TH/RG не ускорены (300 с = 0 тиков, интервал 3600 с)");
        wah_tick_advance_ex(&g, 3600u, 0u, &tr);
        t_check(&t, tr.ticks == 1u && g.marine.thirst == 16u,
                "Z23: T-0132 — за 60 мин ровно 1 тик (+1 TH), как при ×1");

        /* радар/вылазка — ×1 */
        game_init(&g, seed + 227u, 1000u);
        game_set_time_scale(&g, 5u, 1000u);
        g.state = ST_SORTIE;
        wah_radar_start(&g, 5u, 1000u);
        t_check(&t, g.radar.duration_ms == 300000u && g.radar.scale == 1u &&
                        g.radar.boss_at_ms == WAH_BOSS_SPAWN_BASE_MS,
                "Z23: T-0132 — вылазка 5 мин = 300000 мс, босс на 4:30 (радар ×1)");

        /* Рота Смерти: выгорание −3 HP / 2 ч — ×1 */
        game_init(&g, seed + 228u, 0u);
        game_set_time_scale(&g, 5u, 0u);
        g.marine.rank = WAH_RANK_DEATH_COMPANY;
        g.marine.level = 5u;
        g.marine.hp = 50u;
        g.marine.rage = 100u;
        g.marine.lastUpdateEpoch = 0u;
        wah_tick_advance_ex(&g, 7200u, 0u, &tr);
        t_check(&t, g.marine.hp == 47u && g.marine.dcSeconds == 7200u,
                "Z23: T-0132 — выгорание Роты Смерти ×1 (−3 HP за 7200 с)");
        game_set_time_scale(&g, 1u, 0u);
        t_check(&t, game_xp_mult(&g) == 1u && fsm_indicator_x5(&g) == 0,
                "Z23: T-0132 — вернули X1: XP ×1, маркера нет");

        /* Эмулятор: маркер [X5] на Мостике и подпись Когитатора */
        emu_init(&e, seed + 229u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        emu_render(&e);
        p0 = zone_color_pixels(&e, 200, 2, 236, 16, EMU_COL_GOLD) +
             zone_color_pixels(&e, 200, 2, 236, 16, EMU_COL_GOLD_BRIGHT);
        game_set_time_scale(&e.g, 5u, e.epoch);
        emu_render(&e);
        p1 = zone_color_pixels(&e, 200, 2, 236, 16, EMU_COL_GOLD) +
             zone_color_pixels(&e, 200, 2, 236, 16, EMU_COL_GOLD_BRIGHT);
        t_check(&t, p1 > p0 && p1 - p0 >= 10,
                "Z23: T-0132 — маркер [X5] в шапке Мостика (золотые пиксели)");
        t_shot(&t, "t0132_bridge_x5");
        e.page = EMU_PAGE_COGITATOR;
        e.g.state = ST_MAIN;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST, "Z23: T-0132 — Когитатор список");
        emu_render(&e);
        t_shot(&t, "t0132_cogitator_x5");
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_COGITATOR;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, game_time_scale(&e.g) == 1u &&
                        strstr(e.toast, "УСКОРЕНИЕ: X1") != NULL,
                "Z23: T-0132 — переключатель вернул X1");
        WAH_PRINTF("selftest: Z23 T-0132 accel-x5 xp/heal/patrol x5, ticks/radar/dc x1=ok\n");
    }

    /* ==== Z24. T-0133: радар — видимый трассер выстрела + затухание 1800 → 1300 мс ==== */
    {
        wah_blip *b;
        uint32_t lit;
        uint32_t bright;

        emu_init(&e, seed + 233u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_RIGHT); /* ЗАЧИСТКА СКИТАЛЬЦА */
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE);
        t_tap(&t, SDLK_SPACE); /* [B]-скип заставки «ВЫСАДКА» */
        t_check(&t, e.g.state == ST_SORTIE && e.g.radar.status == WAH_RADAR_ACTIVE,
                "Z24: T-0133 — вылазка стартовала");
        t_check(&t, WAH_RADAR_FADE_MS == 1300u && e.g.radar.fade_ms == 1300u &&
                        WAH_RADAR_FADE_REF_MS == 1800u,
                "Z24: T-0133 — база затухания 1300 мс (было 1800; опора движения REF=1800)");

        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 1u, 0u);
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.beam_angle = 90u;
        b = &e.g.radar.blips[0];

        /* 1) T-0149: оборот 6500 → lit_ms 13000*1300/1800 = 9388 (было 7222 при 5000). */
        lit = wah_radar_blip_lit_ms(&e.g.radar, b);
        t_check(&t, e.g.radar.beam_period_ms == 6500u && lit == 9388u,
                "Z24: T-0149 — lit_ms 9388 мс (оборот 6500, −28% затухание)");
        bright = lit * WAH_RADAR_BRIGHT_PCT / 100u;
        t_check(&t, bright == 4694u, "Z24: T-0149 — яркая половина 50% = 4694 мс");
        b->lit = 1u;
        b->lit_age_ms = 4693u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, b) == 2u,
                "Z24: T-0133 — до 50% цель яркая (100% попадание)");
        b->lit_age_ms = 4694u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, b) == 1u,
                "Z24: T-0133 — вторая половина — тусклая (50%)");
        b->lit_age_ms = 9388u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, b) == 0u &&
                        wah_combat_aim_target(&e.g) == -1,
                "Z24: T-0133 — после lit_ms — «еле видно», не цель");
        /* T-0149: при обороте 6500 на 4.0 с цель ещё яркая (раньше при 5000 — тусклая),
         * тускнеет на 5.0 с (больше половины 4694). */
        b->lit_age_ms = 4000u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, b) == 2u,
                "Z24: T-0149 — на 4.0 с цель ещё яркая (оборот 6500)");
        b->lit_age_ms = 5000u;
        t_check(&t, wah_radar_blip_state(&e.g.radar, b) == 1u,
                "Z24: T-0149 — на 5.0 с цель уже тусклая");
        e.flash_until_ms = 0u;
        e.flash_text[0] = '\0';
        emu_render(&e);
        t_shot(&t, "t0133_dim_4000");

        /* 2) выстрел по цели → трассер: угол/позиция, 200 мс, потом гаснет.
         * T-0134 доп.: цель — на внешнем кольце (ring 0): ring 1 — мили-цель,
         * крестика на ней нет. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 100u, 95u, 1u, 400u);
        e.g.radar.blip_count = 1u;
        e.g.radar.auspex_ms = 0u;
        e.g.radar.beam_angle = 80u; /* цель 95° в секторе ±22°, луч отдельно от трассы */
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.shot_flash_ms = 0u;
        b = &e.g.radar.blips[0];
        t_check(&t, wah_combat_aim_target(&e.g) == 0,
                "Z24: T-0133 — цель в луче под крестиком");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, b->hp < 100u && e.g.radar.shot_flash_ms == WAH_RADAR_TRACER_MS &&
                        e.g.radar.shot_angle == 95u && e.g.radar.shot_pos_milli == 0u,
                "Z24: T-0133 — выстрел: трассер 200 мс, угол 95°, позиция ring 0 (0)");
        t_check(&t, WAH_RADAR_TRACER_MS == 200u,
                "Z24: T-0133 — трассер 200 мс (окно 150–250)");

        /* трассер виден на радаре: золотая трасса летит от центра к цели. */
        e.g.radar.shot_flash_ms = 120u;
        e.g.radar.shot_angle = 95u;
        e.g.radar.shot_pos_milli = 1000u;
        e.flash_until_ms = 0u;
        e.flash_text[0] = '\0';
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 126, 118, 146, 128, EMU_COL_GOLD_BRIGHT) > 4,
                "Z24: T-0133 — трассер нарисован на радаре (золотые пиксели по лучу)");
        t_shot(&t, "t0133_tracer_flight");

        /* гаснет: отсчёт остатка идёт по времени (шаг 33 мс/кадр). */
        e.g.radar.shot_flash_ms = 200u;
        t_frames(&t, 3, 0);
        t_check(&t, e.g.radar.shot_flash_ms > 0u && e.g.radar.shot_flash_ms <= 120u,
                "Z24: T-0133 — трассер жив через 100 мс (гаснет, не мигает вечно)");
        t_frames(&t, 5, 0);
        t_check(&t, e.g.radar.shot_flash_ms == 0u,
                "Z24: T-0133 — через ~200 мс трассер погас");
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 126, 118, 146, 128, EMU_COL_GOLD_BRIGHT) == 0,
                "Z24: T-0133 — после 200 мс трассы нет");
        t_shot(&t, "t0133_tracer_gone");

        /* 3) холостой (нет цели) — трассера нет, патрон не тратится. */
        clear_radar_blips(&e.g);
        set_blip(&e.g, 0, WAH_BLIP_SINGLE, 0u, 30u, 90u, 0u, 99999u);
        e.g.radar.blip_count = 1u;
        e.g.radar.beam_angle = 200u;
        e.g.radar.heat = 0u;
        e.g.radar.ammo = e.g.radar.ammo_max;
        e.g.radar.reload_until_ms = 0u;
        e.g.radar.shot_flash_ms = 0u;
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.radar.shot_flash_ms == WAH_RADAR_TRACER_MS &&
                        e.g.radar.ammo == (uint16_t)(e.g.radar.ammo_max - 1u) &&
                        e.g.radar.heat == 8u,
                "Z24: T-0149 — выстрел в пустоту: трассер по лучу, −1 патрон, +жар");
        WAH_PRINTF("selftest: Z24 T-0133/T-0149 tracer + fade 1300 (lit 9388, 50%%=4694)=ok\n");
    }

    /* ==== Z25. T-0130: навигация «раздел / внутри» — 6 разделов (без ДОСЬЕ),
     * заголовок «РАЗДЕЛ N/6 · ИМЯ» наверху (T-0135: вместо подсказки
     * «A/C — РАЗДЕЛЫ» — счётчик «[A] N/6 [C]»);
     * подэкраны с крошками («ВЫСАДКА › МИССИИ») и подсказкой «A/C — ВЫБОР ·
     * B — ОК · ДОЛГОЕ B — НАЗАД», индикатор N/6 скрыт, A/C внутри не листает
     * разделы; Досье — подэкран Мостика ([B]), назад из Досье — на Мостик;
     * шторка перехода при входе/выходе ==== */
    {
        char crumb[64];
        int i;

        emu_init(&e, seed + 230u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE); /* TITLE -> MAIN, Мостик */
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                        emu_nav_depth(&e) == 0 &&
                        emu_nav_crumb(&e, crumb, sizeof(crumb)) == 0,
                "Z25: верхний уровень — Мостик, крошек нет");
        t_check(&t, strcmp(wah_nav_hint(emu_nav_depth(&e), NULL), "") == 0,
                "Z25: T-0135 подсказка верхнего уровня пуста (текста «A/C — РАЗДЕЛЫ» нет)");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 40, 2, 200, 15, EMU_COL_FG) > 20,
                "Z25: заголовок «РАЗДЕЛ 1/6 · МОСТИК» в шапке верхнего уровня");
        t_check(&t, zone_color_pixels(&e, 78, 220, 162, 233, EMU_COL_GOLD_BRIGHT) > 20,
                "Z25: T-0135 счётчик «[A] 1/6 [C]» внизу на верхнем уровне (жёлтый)");
        t_shot(&t, "t0130_menu_bridge");

        /* 6 разделов по кругу; пункта ДОСЬЕ в меню нет. */
        t_check(&t, EMU_PAGE_COUNT == 6 && wah_nav_page_count() == 6,
                "Z25: T-0130 в меню 6 разделов");
        for (i = 0; i < EMU_PAGE_COUNT; i++) {
            t_check(&t, strstr(wah_nav_page_title(i), "ДОСЬЕ") == NULL,
                    "Z25: пункта ДОСЬЕ в верхнем меню нет");
        }
        t_tap(&t, SDLK_RIGHT); /* ВЫСАДКА 2/6 */
        t_check(&t, e.page == EMU_PAGE_SORTIE && e.g.state == ST_MAIN &&
                        emu_nav_depth(&e) == 0,
                "Z25: ВЫСАДКА — верхний уровень (раздел 2/6)");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_shot(&t, "t0130_menu_sortie");
        for (i = 2; i < 6; i++) {
            t_tap(&t, SDLK_RIGHT);
        }
        t_check(&t, e.page == EMU_PAGE_COGITATOR &&
                        strcmp(wah_nav_page_title(e.page), "КОГИТАТОР") == 0,
                "Z25: [C] x4 — 6/6 КОГИТАТОР");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_BRIDGE, "Z25: 6/6 -> 1/6 по кругу");
        t_tap(&t, SDLK_RIGHT); /* снова ВЫСАДКА */
        t_check(&t, e.page == EMU_PAGE_SORTIE, "Z25: 1/6 -> 2/6 ВЫСАДКА");

        /* ВЫСАДКА [B] -> подэкран «ВЫСАДКА › ВЫБОР»: крошки, подсказка, N/6 скрыт. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_SORTIE &&
                        emu_nav_depth(&e) == 1 && emu_nav_sub(&e) == WAH_NAV_SUB_SORTIE_LIST &&
                        emu_nav_crumb(&e, crumb, sizeof(crumb)) == 1 &&
                        strcmp(crumb, "ВЫСАДКА › ВЫБОР") == 0,
                "Z25: подэкран ВЫСАДКИ — крошки «ВЫСАДКА › ВЫБОР»");
        t_check(&t, strcmp(wah_nav_hint(emu_nav_depth(&e), NULL),
                           "A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД") == 0,
                "Z25: подсказка подэкрана «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД»");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 2, 2, 238, 16, EMU_COL_GOLD) > 20,
                "Z25: крошки в золотой рамке (вложенный экран)");
        t_check(&t, zone_color_pixels(&e, 78, 220, 162, 233, EMU_COL_GOLD_BRIGHT) == 0 &&
                        zone_color_pixels(&e, 78, 220, 162, 233, EMU_COL_GOLD) == 0,
                "Z25: T-0135 в подэкране плашки-счётчика нет");
        t_shot(&t, "t0130_sortie_list_crumbs");
        /* A/C внутри — только пункты экрана, раздел ВЫСАДКА не меняется. */
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_LEFT);
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_SORTIE && e.g.state == ST_LIST &&
                        e.sortie_list_cursor == 2,
                "Z25: A/C внутри листают только пункты (курсор 0->1->0->2), раздел не сменён");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.sortie_list_cursor == 1 && e.page == EMU_PAGE_SORTIE,
                "Z25: курсор 2->1, раздел ВЫСАДКА");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.sortie_list_cursor == 0 && e.page == EMU_PAGE_SORTIE,
                "Z25: курсор снова 0 МИССИИ, раздел ВЫСАДКА");

        /* МИССИИ -> список миссий: крошки «ВЫСАДКА › МИССИИ». */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                        emu_nav_sub(&e) == WAH_NAV_SUB_SORTIE_MISSIONS &&
                        emu_nav_crumb(&e, crumb, sizeof(crumb)) == 1 &&
                        strcmp(crumb, "ВЫСАДКА › МИССИИ") == 0,
                "Z25: список миссий — крошки «ВЫСАДКА › МИССИИ»");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_shot(&t, "t0130_mission_list_crumbs");
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_SORTIE && e.sortie_screen == 2 &&
                        e.mission_cursor == 1,
                "Z25: A/C в списке миссий — только курсор, раздел не меняется");
        t_tap(&t, SDLK_LEFT);

        /* Бриф миссии 1: крошки «ВЫСАДКА › БРИФИНГ», долгое B — назад в список. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 && emu_nav_depth(&e) == 1 &&
                        emu_nav_crumb(&e, crumb, sizeof(crumb)) == 1 &&
                        strcmp(crumb, "ВЫСАДКА › БРИФИНГ") == 0,
                "Z25: бриф — крошки «ВЫСАДКА › БРИФИНГ»");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_shot(&t, "t0130_brief_crumbs");
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое B — назад */
        t_check(&t, e.mission_brief_active == 0 && e.g.state == ST_LIST &&
                        e.sortie_screen == 2,
                "Z25: долгое B в брифе — назад в список миссий");

        /* Назад наверх: список миссий -> список ВЫСАДКИ -> карусель -> Мостик. */
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.sortie_screen == 0 && e.g.state == ST_LIST,
                "Z25: долгое B из списка миссий — список ВЫСАДКИ");
        t_hold(&t, SDLK_SPACE, 1100.0);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE &&
                        emu_nav_depth(&e) == 0,
                "Z25: долгое B со списка ВЫСАДКИ — верхний уровень (2/6)");
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_BRIDGE && e.g.state == ST_MAIN,
                "Z25: [A] — Мостик (1/6)");

        /* Досье: Мостик [B] -> подэкран «МОСТИК › ДОСЬЕ». */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 1 && emu_nav_depth(&e) == 1 &&
                        emu_nav_crumb(&e, crumb, sizeof(crumb)) == 1 &&
                        strcmp(crumb, "МОСТИК › ДОСЬЕ") == 0,
                "Z25: Досье открывается с Мостика [B] — крошки «МОСТИК › ДОСЬЕ»");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_shot(&t, "t0130_dossier_sub");
        t_tap(&t, SDLK_RIGHT);
        t_tap(&t, SDLK_LEFT);
        t_check(&t, e.page == EMU_PAGE_BRIDGE && e.dossier_open == 1 &&
                        e.g.state == ST_LIST && e.dossier_scroll == 0,
                "Z25: A/C в Досье — только сводка, раздел МОСТИК не меняется");
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое B — назад на Мостик */
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                        e.dossier_open == 0 && emu_nav_depth(&e) == 0,
                "Z25: из Досье назад — на Мостик (раздел 1/6)");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_shot(&t, "t0130_dossier_back_bridge");

        /* Шторка перехода: вход в подэкран и выход назад. */
        {
            unsigned a0 = e.nav_anims;
            char path[700];
            e.g.progress.dailyQuestClaimed = 1u;
            t_tap(&t, SDLK_SPACE); /* Досье */
            t_frames(&t, 1, 0);
            t_check(&t, e.nav_anims > a0 && emu_nav_anim_active(&e) == 1 &&
                            e.nav_anim_dir > 0,
                    "Z25: вход в подэкран — шторка перехода (dir +1)");
            emu_render(&e);
            t_check(&t, e.fb[24 * EMU_W + 120] == EMU_COL_BG,
                    "Z25: шторка входа закрывает верх экрана");
            t_frames(&t, 3, 0); /* середина шторки: верх ещё закрыт, низ открыт */
            emu_render(&e);
            t_check(&t, e.fb[40 * EMU_W + 120] == EMU_COL_BG &&
                            candles_zone_pixels(&e, 0, 150, 239, 205) > 100,
                    "Z25: шторка на середине — верх закрыт, низ подэкрана уже виден");
            if (t.shots != NULL && t.shots[0] != '\0') {
                snprintf(path, sizeof(path), "%s/%02d_t0130_curtain.bmp", t.shots,
                         t.shot_no++);
                emu_save_bmp(&e, path);
            }
            t_frames(&t, 8, 0);
            t_check(&t, emu_nav_anim_active(&e) == 0,
                    "Z25: шторка гаснет через ~180 мс");
            t_hold(&t, SDLK_SPACE, 1100.0); /* долгое B — назад на Мостик */
            t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                            e.dossier_open == 0 && e.nav_anim_dir < 0,
                    "Z25: выход из Досье — назад на Мостик, шторка dir -1");
        }
        WAH_PRINTF("selftest: Z25 T-0130 nav (6 sections/crumbs/hints/inner A-C/dossier->bridge/curtain)=ok\n");
    }

    /* ==== Z26. T-0135: нижняя строка верхнего уровня — счётчик «[A] N/6 [C]»
     * жёлтым в рамке вместо текста «A/C — РАЗДЕЛЫ»; внутри подэкранов строки
     * нет (как и индикатора N/6 в T-0130) ==== */
    {
        char cnt[24];
        uint16_t hint_c = emu_color_shade(EMU_COL_FG, 70);
        int w;
        int x0;
        int y0 = EMU_COUNTER_Y;
        int y1 = EMU_COUNTER_Y + EMU_COUNTER_H - 1;

        emu_init(&e, seed + 235u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_BRIDGE &&
                        emu_nav_depth(&e) == 0,
                "Z26: верхний уровень — Мостик");

        /* 1) Текста «A/C — РАЗДЕЛЫ» больше нет: подсказка верха пуста. */
        t_check(&t, strcmp(wah_nav_hint(0, NULL), "") == 0 && strcmp(EMU_HINT_TOP, "") == 0,
                "Z26: T-0135 текста «A/C — РАЗДЕЛЫ» нет (подсказка верха пуста)");

        /* 2) T-0138: счётчик — только «N/6»; [A] и [C] — рядом со стрелками ◄ ►
         * (не вместо них), как было до T-0135. */
        wah_nav_top_counter(0, cnt, sizeof(cnt));
        t_check(&t, strcmp(cnt, "1/6") == 0,
                "Z26: T-0138 счётчик раздела 1 — «1/6»");
        wah_nav_top_counter(2, cnt, sizeof(cnt));
        t_check(&t, strcmp(cnt, "3/6") == 0,
                "Z26: T-0138 счётчик раздела 3 — «3/6»");
        wah_nav_top_counter(5, cnt, sizeof(cnt));
        t_check(&t, strcmp(cnt, "6/6") == 0,
                "Z26: T-0138 счётчик раздела 6 — «6/6»");
        t_check(&t, 18 + 2 + 4 + 2 + 18 + 2 + 4 + 2 + 18 + EMU_COUNTER_PAD * 2 <= EMU_W,
                "Z26: T-0138 строка [A] ◄ N/6 ► [C] с рамкой влезает (82 px <= 240)");
        t_check(&t, wah_nav_top_active(0) == 1 && wah_nav_top_active(1) == 0,
                "Z26: T-0135 строка активна только на верхнем уровне");

        /* 3) Верхний уровень: строка жёлтая (GOLD_BRIGHT) в рамке (GOLD). */
        t_frames(&t, 8, 0);
        emu_render(&e);
        wah_nav_top_counter(e.page, cnt, sizeof(cnt));
        w = emu_utf8_chars(cnt) * 6;
        x0 = (EMU_W - (18 + 2 + 4 + 2 + w + 2 + 4 + 2 + 18)) / 2 - EMU_COUNTER_PAD;
        t_check(&t, e.fb[y0 * EMU_W + x0] == EMU_COL_GOLD &&
                        e.fb[y1 * EMU_W + x0] == EMU_COL_GOLD &&
                        e.fb[y0 * EMU_W + EMU_W - 1 - x0] == EMU_COL_GOLD,
                "Z26: T-0135 на верхнем уровне строка в рамке (углы плашки GOLD)");
        t_check(&t, zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD_BRIGHT) > 30,
                "Z26: T-0138 на верхнем уровне строка жёлтая (GOLD_BRIGHT)");
        t_check(&t, zone_color_pixels(&e, 79, y0 + 1, 79 + 23, y1 - 1, EMU_COL_GOLD_BRIGHT) > 8,
                "Z26: T-0138 [A] + стрелка ◄ слева от счётчика");
        t_check(&t, zone_color_pixels(&e, 131, y0 + 1, 160, y1 - 1, EMU_COL_GOLD_BRIGHT) > 8,
                "Z26: T-0138 стрелка ► + [C] справа от счётчика");
        t_check(&t, zone_color_pixels(&e, 0, 209, EMU_W - 1, 218, hint_c) == 0,
                "Z26: T-0135 текста подсказки «A/C — РАЗДЕЛЫ» на экране нет");
        t_shot(&t, "t0135_menu_bridge");

        /* [C] — раздел 2/6: счётчик «[A] 2/6 [C]», та же жёлтая плашка. */
        t_tap(&t, SDLK_RIGHT);
        t_check(&t, e.page == EMU_PAGE_SORTIE && emu_nav_depth(&e) == 0,
                "Z26: [C] — раздел 2/6 ВЫСАДКА");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_check(&t, e.fb[y0 * EMU_W + x0] == EMU_COL_GOLD &&
                        zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD_BRIGHT) > 30,
                "Z26: T-0135 на 2/6 плашка жёлтая в рамке");
        t_shot(&t, "t0135_menu_sortie");

        /* 4) Подэкран «ВЫСАДКА › ВЫБОР»: плашки-счётчика нет, подсказка своя. */
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_LIST && emu_nav_depth(&e) == 1,
                "Z26: подэкран ВЫСАДКИ (глубина 1)");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD_BRIGHT) == 0 &&
                        zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD) == 0,
                "Z26: T-0135 в подэкране строки-счётчика нет (не жёлтая, без рамки)");
        t_check(&t, zone_color_pixels(&e, 0, 209, EMU_W - 1, 218, hint_c) > 30,
                "Z26: T-0135 в подэкране нарисована своя подсказка");
        t_shot(&t, "t0135_sortie_list");

        /* 5) Досье (подэкран Мостика): счётчика тоже нет. */
        t_hold(&t, SDLK_SPACE, 1100.0); /* долгое B — назад на верхний уровень */
        t_check(&t, e.g.state == ST_MAIN && e.page == EMU_PAGE_SORTIE &&
                        emu_nav_depth(&e) == 0,
                "Z26: долгое B — назад на верхний уровень (2/6)");
        t_tap(&t, SDLK_LEFT); /* Мостик 1/6 */
        t_tap(&t, SDLK_SPACE); /* Досье */
        t_check(&t, e.g.state == ST_LIST && e.dossier_open == 1 && emu_nav_depth(&e) == 1,
                "Z26: Досье — подэкран Мостика");
        t_frames(&t, 8, 0);
        emu_render(&e);
        t_check(&t, zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD_BRIGHT) == 0 &&
                        zone_color_pixels(&e, 78, y0, 162, y1, EMU_COL_GOLD) == 0,
                "Z26: T-0135 в Досье строки-счётчика нет");
        t_shot(&t, "t0135_dossier");
        WAH_PRINTF("selftest: Z26 T-0135/T-0138 counter [A] < N/6 > [C] gold+frame on top, none inside=ok\n");
    }

    /* ==== Z27. T-0139: seed миссии от часов + миграция ловушек ==== */
    {
        uint32_t s1;
        uint32_t s2;
        uint8_t ax[WAH_MISSION_MAX_TRAPS];
        uint8_t ay[WAH_MISSION_MAX_TRAPS];
        int na;
        int i;
        int same;

        s1 = wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u);
        s2 = wah_mission_seed_mix(1001u, 1u, 5u, 3u, 77u);
        t_check(&t, s1 != s2, "Z27: T-0139 seed от часов — разные часы → разные seed");
        t_check(&t, wah_mission_seed_mix(1000u, 1u, 5u, 3u, 77u) == s1,
                "Z27: T-0139 один seed → одинаковый");

        /* Два разных seed → разные наборы ловушек; один seed → те же. */
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.mission_seed = 111u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z27: T-0139 вход в tut3 (seed A)");
        na = (int)e.mission.trap_count;
        for (i = 0; i < na; i++) {
            ax[i] = e.mission.trap_x[i];
            ay[i] = e.mission.trap_y[i];
        }
        t_check(&t, na >= 4, "Z27: T-0139 ловушки расставлены");

        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.mission_seed = 111u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z27: T-0139 перезаход тот же seed");
        same = 1;
        for (i = 0; i < na && i < (int)e.mission.trap_count; i++) {
            if ((int)e.mission.trap_x[i] != (int)ax[i] ||
                (int)e.mission.trap_y[i] != (int)ay[i]) {
                same = 0;
            }
        }
        t_check(&t, same && (int)e.mission.trap_count == na,
                "Z27: T-0139 один seed → те же точки ловушек");

        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        e.mission_seed = 222u;
        t_check(&t, emu_map_start(&e, emu_mission_map(1)) == 1,
                "Z27: T-0139 вход в tut3 (seed B)");
        same = 1;
        for (i = 0; i < na && i < (int)e.mission.trap_count; i++) {
            if ((int)e.mission.trap_x[i] != (int)ax[i] ||
                (int)e.mission.trap_y[i] != (int)ay[i]) {
                same = 0;
            }
        }
        t_check(&t, !same, "Z27: T-0139 другой seed → другие точки ловушек");

        /* Ловушки не на старте / целях / выходе / '!'. */
        {
            int bad = 0;
            int W = (int)e.mission.def->width;
            int H = (int)e.mission.def->height;

            for (i = 0; i < (int)e.mission.trap_count; i++) {
                int x = (int)e.mission.trap_x[i];
                int y = (int)e.mission.trap_y[i];

                if (x == (int)e.mission.trap_start_x &&
                    y == (int)e.mission.trap_start_y) {
                    bad++;
                }
                if (wah_mission_goal_point_at(&e.mission, x, y) >= 0) {
                    bad++;
                }
                if (x < 0 || y < 0 || x >= W || y >= H) {
                    bad++;
                } else {
                    char ch = e.mission.def->rows[y * W + x];
                    if (ch == '!' || ch == '#' || ch == '^') {
                        bad++;
                    }
                }
            }
            t_check(&t, bad == 0, "Z27: T-0139 ловушки не на старте/целях/выходе/'!'");
        }

        /* Зачистка волны → миграция: 1–2 ловушки сменили координаты, >= 6 от игрока. */
        {
            uint8_t bx[WAH_MISSION_MAX_TRAPS];
            uint8_t by[WAH_MISSION_MAX_TRAPS];
            int bc = (int)e.mission.trap_count;
            int changed = 0;

            for (i = 0; i < bc; i++) {
                bx[i] = e.mission.trap_x[i];
                by[i] = e.mission.trap_y[i];
            }
            e.mission.phase = WAH_WAVE_CLEAR;
            e.mission.wave_alive = 0u;
            e.mission.wave_spawned = e.mission.wave_total;
            wah_mission_update(&e.mission, 16.0, (int)e.walk.x, (int)e.walk.y);
            wah_mission_update(&e.mission, WAH_WAVE_BREATHE_MS + 100.0, (int)e.walk.x,
                               (int)e.walk.y);
            t_check(&t, e.mission.phase == WAH_WAVE_IDLE,
                    "Z27: T-0139 волна зачищена → IDLE");
            for (i = 0; i < bc; i++) {
                if (e.mission.trap_x[i] != bx[i] || e.mission.trap_y[i] != by[i]) {
                    changed++;
                }
            }
            t_check(&t, changed >= 1 && changed <= 2,
                    "Z27: T-0139 после волны 1–2 ловушки сменили координаты");
            {
                int near = 0;

                for (i = 0; i < bc; i++) {
                    int dx = (int)e.mission.trap_x[i] - (int)e.walk.x;
                    int dy = (int)e.mission.trap_y[i] - (int)e.walk.y;

                    if (dx < 0) {
                        dx = -dx;
                    }
                    if (dy < 0) {
                        dy = -dy;
                    }
                    if (e.mission.trap_armed[i] &&
                        dx + dy < WAH_MISSION_TRAP_MIGRATE_DIST) {
                        near++;
                    }
                }
                t_check(&t, near == 0,
                        "Z27: T-0139 после миграции ловушки не ближе 6 от игрока");
            }
        }
        emu_map_stop(&e);
        e.g.state = ST_MAIN;
        e.page = EMU_PAGE_BRIDGE;
        WAH_PRINTF("selftest: Z27 T-0139 mission seed from clock + trap migration=ok\n");
    }

    /* ==== T-0141: кампания из 20 миссий — меню «ОТКРЫТО k/20» и бриф 7+ ==== */
    {
        int i;
        int un;

        emu_init(&e, seed + 141u, NULL, 1);
        emu_finish_boot(&e);
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.g.state == ST_MAIN, "T-0141: MAIN");
        e.page = EMU_PAGE_SORTIE;
        t_tap(&t, SDLK_SPACE); /* список ВЫСАДКИ */
        t_tap(&t, SDLK_SPACE); /* список миссий */
        t_check(&t, e.g.state == ST_LIST && e.sortie_screen == 2 &&
                        e.mission_cursor == 0,
                "T-0141: список миссий открыт");

        /* ×1, старт (уровень 1, цепочка пуста): открыта только миссия 1. */
        game_set_time_scale(&e.g, 1u, e.epoch);
        un = 0;
        for (i = 1; i <= 20; i++) {
            un += emu_mission_unlocked(&e, i);
        }
        t_check(&t, un == 1 && emu_mission_unlocked(&e, 1) == 1,
                "T-0141: ×1 старт — открыта 1 из 20");
        t_frames(&t, 4, 0);
        emu_render(&e);
        t_shot(&t, "t0141_menu20_x1");

        /* ×5 (УСКОРЕНИЕ, правка владельца 29.12): все 20 открыты сразу. */
        game_set_time_scale(&e.g, 5u, e.epoch);
        un = 0;
        for (i = 1; i <= 20; i++) {
            un += emu_mission_unlocked(&e, i);
        }
        t_check(&t, un == 20, "T-0141: ×5 — открыты все 20 миссий");
        t_frames(&t, 4, 0);
        emu_render(&e);
        t_shot(&t, "t0141_menu20_x5");

        /* Бриф миссии 7 (ХОЛОДНЫЕ ТРЮМЫ) из списка на 20. */
        for (i = 0; i < 6; i++) {
            t_tap(&t, SDLK_RIGHT);
        }
        t_check(&t, e.mission_cursor == 6, "T-0141: курсор на миссии 7");
        t_tap(&t, SDLK_SPACE);
        t_check(&t, e.mission_brief_active == 1 && e.mission_cursor == 6 &&
                        strcmp(emu_mission_name(7), "ХОЛОДНЫЕ ТРЮМЫ") == 0,
                "T-0141: бриф миссии 7 открыт");
        t_frames(&t, 4, 0);
        emu_render(&e);
        t_shot(&t, "t0141_brief7");

        game_set_time_scale(&e.g, 1u, e.epoch);
        WAH_PRINTF("selftest: T-0141 campaign20 menu/brief7/unlock x1-x5=ok\n");
    }

    /* ==== T-0143: финал — 4 улья -> Патриарх, дуэль, победа ==== */
    {
        const wah_map_def *def20 = emu_mission_map(20);
        int i;
        int zi;
        int seals = 0;
        int hp0;
        int guard;
        int ach = 0;

        emu_init(&e, seed + 143u, NULL, 1);
        emu_finish_boot(&e);
        game_set_time_scale(&e.g, 5u, e.epoch);
        e.g.marine.hp = 100u;
        e.g.marine.armor = 100u;
        t_check(&t, def20 != NULL, "T-0143: карта миссии 20 (hist2_4)");
        if (def20 != NULL && st_map_start(&e, def20) == 1) {
            t_check(&t, wah_mission_init(&e.mission, def20, 20, 143u) == 1,
                    "T-0143: миссия 20 инициализирована");
            e.mission.phase = WAH_WAVE_IDLE;
            e.mission.mob_count = 0u;
            e.mission.trap_count = 0u;
            t_check(&t, wah_mission_seal_need(&e.mission) == 4,
                    "T-0143: в финале 4 улья");
            t_check(&t, e.mission.patriarch_spawned == 0,
                    "T-0143: до ульев Патриарха нет");
            /* 4 ROOM-зоны (1x1, тайл cleanse) — запечатать каждую. */
            for (zi = 0; zi < (int)def20->zone_count && seals < 4; zi++) {
                const wah_map_zone *z = &def20->zones[zi];
                int zx = (int)z->x + (int)z->w / 2;
                int zy = (int)z->y + (int)z->h / 2;

                if (z->kind != WAH_MAP_ZONE_ROOM || z->w == 0u || z->h == 0u) {
                    continue;
                }
                if (wah_mission_interact(&e.mission, zx, zy)) {
                    seals++;
                }
            }
            t_check(&t, seals == 4 && wah_mission_seals_done(&e.mission) == 4 &&
                            e.mission.patriarch_spawned == 1,
                    "T-0143: после 4 ульев Патриарх в зале");
            t_check(&t, def20->rows[(int)e.mission.pat_y * (int)def20->width +
                                    (int)e.mission.pat_x] == '.',
                    "T-0143: тайл Патриарха — пол");
            /* Подход на соседний тайл — дуэль стартует. */
            {
                static const int ndx[4] = { 1, -1, 0, 0 };
                static const int ndy[4] = { 0, 0, 1, -1 };
                int placed = 0;

                for (i = 0; i < 4 && !placed; i++) {
                    int nx = (int)e.mission.pat_x + ndx[i];
                    int ny = (int)e.mission.pat_y + ndy[i];

                    if (nx <= 0 || ny <= 0 ||
                        nx >= (int)def20->width - 1 ||
                        ny >= (int)def20->height - 1) {
                        continue;
                    }
                    if (def20->rows[ny * (int)def20->width + nx] == '.') {
                        selftest_place(&e.walk, nx, ny, 0);
                        placed = 1;
                    }
                }
                t_check(&t, placed == 1, "T-0143: рядом с Патриархом есть пол");
            }
            for (i = 0; i < 20 && !wah_mission_patriarch_active(&e.mission); i++) {
                emu_update(&e, t.dt);
                t.frames++;
            }
            t_check(&t, wah_mission_patriarch_active(&e.mission),
                    "T-0143: подход — дуэль началась");
            /* Парировать в окно и ударить в ответ. */
            hp0 = e.mission.patriarch.hp;
            guard = 0;
            while (e.mission.patriarch.state != WAH_PAT_PARRY && guard++ < 400) {
                emu_update(&e, t.dt);
                t.frames++;
            }
            t_check(&t, e.mission.patriarch.state == WAH_PAT_PARRY,
                    "T-0143: окно парирования 0.8 с");
            emu_render(&e);
            t_shot(&t, "t0143_patriarch_parry");
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.mission.patriarch.parries == 1u,
                    "T-0143: [B] в окне — парировано");
            guard = 0;
            while (e.mission.patriarch.state != WAH_PAT_REPLY && guard++ < 200) {
                emu_update(&e, t.dt);
                t.frames++;
            }
            t_check(&t, e.mission.patriarch.state == WAH_PAT_REPLY,
                    "T-0143: окно удара 1.2 с");
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.mission.patriarch.hp == hp0 - WAH_PATRIARCH_HIT_DMG &&
                            e.mission.patriarch.combo == 1u,
                    "T-0143: удар 12, комбо выросло");
            emu_render(&e);
            t_shot(&t, "t0143_patriarch_duel");
            /* Добить: HP 30 — фаза 2 (двойной замах). */
            e.mission.patriarch.hp = 30;
            guard = 0;
            while (!wah_patriarch_victory(&e.mission.patriarch) &&
                   guard++ < 3000) {
                emu_update(&e, t.dt);
                t.frames++;
                if (e.mission.patriarch.state == WAH_PAT_PARRY ||
                    e.mission.patriarch.state == WAH_PAT_REPLY) {
                    t_tap(&t, SDLK_SPACE);
                }
            }
            t_check(&t, wah_patriarch_victory(&e.mission.patriarch),
                    "T-0143: Патриарх побеждён");
            for (i = 0; i < 20 && !e.mission.mission_done; i++) {
                emu_update(&e, t.dt);
                t.frames++;
            }
            t_check(&t, e.mission.mission_done == 1,
                    "T-0143: победа — миссия 20 выполнена");
            t_check(&t, e.map_pause_title != NULL &&
                            strcmp(e.map_pause_title, "ПАТРИАРХ ПОВЕРЖЕН") == 0,
                    "T-0143: плашка «ПАТРИАРХ ПОВЕРЖЕН»");
            t_check(&t, e.map_pause_sub != NULL &&
                            strstr(e.map_pause_sub,
                                   "ГРЕХ ПРОКЛЯТИЯ ЗАЧИЩЕН") != NULL,
                    "T-0143: лор «ГРЕХ ПРОКЛЯТИЯ ЗАЧИЩЕН»");
            for (i = 0; i < (int)WCH_ACHIEVEMENTS_COUNT; i++) {
                if (wch_achievements[i].trigger == WCH_ACH_PATRIARCH_KILLED &&
                    wah_achievement_has(&e.g.progress, (uint8_t)i)) {
                    ach = 1;
                }
            }
            t_check(&t, ach == 1, "T-0143: ачивка PATRIARCH_KILLED");
            emu_render(&e);
            t_shot(&t, "t0143_patriarch_victory");
            emu_map_stop(&e);
            e.g.state = ST_MAIN;
            e.page = EMU_PAGE_BRIDGE;
        }
        WAH_PRINTF("selftest: T-0143 final duel (4 hives/patriarch/combo/victory)=ok\n");
    }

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
    printf("Вахагочи — SDL2-эмулятор v3 (240x240 x3, 6 разделов, радар v3)\n");
    printf("Запуск: %s [опции]\n", argv0);
    printf("Опции:\n");
    printf("  --seed N          зерно генератора (по умолчанию 20261217)\n");
    printf("  --save PATH       файл сейва (по умолчанию wahagotchi_emu.sav)\n");
    printf("  --reset           начать без сейва (старый сейв удаляется)\n");
    printf("  --speed X         множитель игрового времени (по умолчанию 1.0)\n");
    printf("  --selftest        автотест v3 через SDL-события клавиатуры\n");
    printf("  --shots DIR       папка для снимков BMP в самотесте\n");
    printf("  --benchmark SEC   замер FPS (скрытое окно 720x720)\n");
    printf("  --map ID          экран СБОР перед миссией: tut3, cm1, orig4, cmp01, cmp03, cm5 (T-0088)\n");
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
    const char *map_id = NULL;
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
        } else if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) {
            map_id = argv[++i];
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
        if (map_id != NULL) {
            const wah_map_def *md = emu_map_find(map_id);
            if (md == NULL) {
                fprintf(stderr, "Карта не найдена: %s (есть: tut3, cm1, orig4, cmp01, cmp03, cm5)\n", map_id);
                SDL_DestroyTexture(tex);
                SDL_DestroyRenderer(ren);
                SDL_DestroyWindow(win);
                SDL_Quit();
                return 2;
            }
            if (e.g.state == ST_BOOT) {
                emu_finish_boot(&e);
            }
            /* T-0085: перед миссией — экран СБОР (оружие, реликвия, баффы). */
            (void)emu_loadout_open(&e, md);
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
