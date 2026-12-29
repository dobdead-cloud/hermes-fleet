#include "emu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets_v3_data.h"
#include "assets_v3_gen_data.h"
#include "assets_v3_candles_data.h"
#include "assets_v3_drop_pod_data.h"
#include "assets_v3_extra_data.h"
#include "assets_v3_frame_data.h"
#include "balance.h"
#include "combat.h"
#include "content.h"
#include "events.h"
#include "font6x8.h"

#define PI_D 3.14159265358979323846

enum {
    IC_SKULL = 0,
    IC_HEART,
    IC_SHIELD,
    IC_DROP,
    IC_FLAME,
    IC_STAR,
    IC_COIN,
    IC_RELIC,
    IC_CLOCK,
    IC_MARK,
    IC_MISSED,
    IC_DAMAGE,
    IC_ORDER,
    IC_SLEEP,
    IC_LOCK,
    IC_TROPHY,
    IC_MEMORIAL,
    IC_PAGE_BRIDGE,
    IC_PAGE_SORTIE,
    IC_PAGE_RITUAL,
    IC_PAGE_DOSSIER,
    IC_PAGE_RELIQUARY,
    IC_PAGE_CHRONICLE,
    IC_PAGE_COGITATOR
};

static const int PAGE_ICONS[EMU_PAGE_COUNT] = {
    IC_PAGE_BRIDGE, IC_PAGE_SORTIE, IC_PAGE_RITUAL,
    IC_PAGE_RELIQUARY, IC_PAGE_CHRONICLE, IC_PAGE_COGITATOR
};

/* ==== Кадр и примитивы ==== */

static void fb_clear(Emu *e, uint16_t color)
{
    size_t i;
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        e->fb[i] = color;
    }
}

static void fb_px(Emu *e, int x, int y, uint16_t color)
{
    if (x < 0 || y < 0 || x >= EMU_W || y >= EMU_H) {
        return;
    }
    e->fb[y * EMU_W + x] = color;
}

static void fb_rect(Emu *e, int x, int y, int w, int h, uint16_t color)
{
    int i;
    int j;
    if (w <= 0 || h <= 0) {
        return;
    }
    for (j = y; j < y + h; j++) {
        if (j < 0 || j >= EMU_H) {
            continue;
        }
        for (i = x; i < x + w; i++) {
            if (i < 0 || i >= EMU_W) {
                continue;
            }
            e->fb[j * EMU_W + i] = color;
        }
    }
}

static void fb_frame(Emu *e, int x, int y, int w, int h, uint16_t color)
{
    fb_rect(e, x, y, w, 1, color);
    fb_rect(e, x, y + h - 1, w, 1, color);
    fb_rect(e, x, y, 1, h, color);
    fb_rect(e, x + w - 1, y, 1, h, color);
}

static void fb_line(Emu *e, int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    for (;;) {
        fb_px(e, x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        {
            int e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }
            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }
    }
}

static void fb_circle(Emu *e, int cx, int cy, int r, uint16_t color)
{
    int x = r;
    int y = 0;
    int err = 1 - r;
    if (r <= 0) {
        fb_px(e, cx, cy, color);
        return;
    }
    while (x >= y) {
        fb_px(e, cx + x, cy + y, color);
        fb_px(e, cx + y, cy + x, color);
        fb_px(e, cx - y, cy + x, color);
        fb_px(e, cx - x, cy + y, color);
        fb_px(e, cx - x, cy - y, color);
        fb_px(e, cx - y, cy - x, color);
        fb_px(e, cx + y, cy - x, color);
        fb_px(e, cx + x, cy - y, color);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

static void fb_fill_circle(Emu *e, int cx, int cy, int r, uint16_t color)
{
    int dy;
    if (r <= 0) {
        fb_px(e, cx, cy, color);
        return;
    }
    for (dy = -r; dy <= r; dy++) {
        int dx = (int)(sqrt((double)(r * r - dy * dy)) + 0.5);
        int x0 = cx - dx;
        int x1 = cx + dx;
        int x;
        int y = cy + dy;
        if (y < 0 || y >= EMU_H) {
            continue;
        }
        if (x0 < 0) {
            x0 = 0;
        }
        if (x1 >= EMU_W) {
            x1 = EMU_W - 1;
        }
        for (x = x0; x <= x1; x++) {
            e->fb[y * EMU_W + x] = color;
        }
    }
}

static uint16_t color_shade(uint16_t c, int pct)
{
    int r = (int)((c >> 11) & 31u);
    int g = (int)((c >> 5) & 63u);
    int b = (int)(c & 31u);
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    r = (r * pct + 50) / 100;
    g = (g * pct + 50) / 100;
    b = (b * pct + 50) / 100;
    return (uint16_t)(((unsigned)r << 11) | ((unsigned)g << 5) | (unsigned)b);
}

/* T-0135: обёртка над color_shade для самотеста (проверка «текста подсказки
 * на верхнем уровне нет» по цвету). */
uint16_t emu_color_shade(uint16_t c, int pct)
{
    return color_shade(c, pct);
}

/* Линейная интерполяция RGB565: num/den от a к b (v3.3, фиолетовое затухание). */
static uint16_t color_lerp(uint16_t a, uint16_t b, int num, int den)
{
    int ar;
    int ag;
    int ab;
    int br;
    int bg;
    int bb;
    int r;
    int g;
    int bl;

    if (den <= 0) {
        return b;
    }
    if (num < 0) {
        num = 0;
    }
    if (num > den) {
        num = den;
    }
    ar = (int)((a >> 11) & 31u);
    ag = (int)((a >> 5) & 63u);
    ab = (int)(a & 31u);
    br = (int)((b >> 11) & 31u);
    bg = (int)((b >> 5) & 63u);
    bb = (int)(b & 31u);
    r = (ar * (den - num) + br * num + den / 2) / den;
    g = (ag * (den - num) + bg * num + den / 2) / den;
    bl = (ab * (den - num) + bb * num + den / 2) / den;
    return (uint16_t)(((unsigned)r << 11) | ((unsigned)g << 5) | (unsigned)bl);
}

/* #9B30FF -> #1A052E (0..75%) -> #000000 (75..100%). */
static void format_remaining(char *out, size_t cap, double ms)
{
    int sec;
    if (ms < 0.0) {
        ms = 0.0;
    }
    sec = (int)((ms + 999.0) / 1000.0);
    if (sec >= 3600) {
        /* T-0119: Молитва 6/12 ч — часы:минуты:секунды, а не 360:00. */
        snprintf(out, cap, "ОСТАЛОСЬ: %d:%02d:%02d", sec / 3600,
                 (sec % 3600) / 60, sec % 60);
    } else {
        snprintf(out, cap, "ОСТАЛОСЬ: %02d:%02d", sec / 60, sec % 60);
    }
}

/* ==== Ассеты v3 (4bpp, 16 цветов) ==== */

static void draw_v3_scaled(Emu *e, const WahV3Image *img, int dx, int dy, int scale,
                           int bright)
{
    int x;
    int y;
    int stride;
    if (img == NULL || img->pixels == NULL || img->palette == NULL || scale <= 0) {
        return;
    }
    stride = ((int)img->w + 1) / 2;
    for (y = 0; y < (int)img->h; y++) {
        const uint8_t *src = img->pixels + (size_t)y * (size_t)stride;
        for (x = 0; x < (int)img->w; x++) {
            uint8_t idx = (x & 1) ? (uint8_t)(src[x >> 1] & 0x0Fu)
                                  : (uint8_t)(src[x >> 1] >> 4);
            uint16_t c;
            if (idx == img->transparent) {
                continue;
            }
            c = img->palette[idx];
            if (bright < 100) {
                c = color_shade(c, bright);
            }
            if (scale == 1) {
                fb_px(e, dx + x, dy + y, c);
            } else {
                fb_rect(e, dx + x * scale, dy + y * scale, scale, scale, c);
            }
        }
    }
}

/* ==== T-0070: gen-пакет — 8bpp с палитрой (спрайты/кадры) и 16bpp RGB565 (фоны) ==== */

static void draw_gen_scaled(Emu *e, const WahV3GenImage *img, int dx, int dy, int scale,
                            int bright)
{
    int x;
    int y;
    if (img == NULL || img->pixels == NULL || scale <= 0) {
        return;
    }
    if (img->bpp == 8) {
        if (img->palette == NULL) {
            return;
        }
        for (y = 0; y < (int)img->h; y++) {
            const uint8_t *src = img->pixels + (size_t)y * (size_t)img->w;
            for (x = 0; x < (int)img->w; x++) {
                uint8_t idx = src[x];
                uint16_t c;
                if (idx == img->transparent || idx >= img->palette_len) {
                    continue;
                }
                c = img->palette[idx];
                if (bright < 100) {
                    c = color_shade(c, bright);
                }
                if (scale == 1) {
                    fb_px(e, dx + x, dy + y, c);
                } else {
                    fb_rect(e, dx + x * scale, dy + y * scale, scale, scale, c);
                }
            }
        }
    } else if (img->bpp == 16) {
        for (y = 0; y < (int)img->h; y++) {
            const uint8_t *src = img->pixels + (size_t)y * (size_t)img->w * 2u;
            for (x = 0; x < (int)img->w; x++) {
                uint16_t c = (uint16_t)((uint16_t)src[x * 2] |
                                        ((uint16_t)src[x * 2 + 1] << 8));
                if (bright < 100) {
                    c = color_shade(c, bright);
                }
                if (scale == 1) {
                    fb_px(e, dx + x, dy + y, c);
                } else {
                    fb_rect(e, dx + x * scale, dy + y * scale, scale, scale, c);
                }
            }
        }
    }
}

static void draw_v3(Emu *e, const WahV3Image *img, int x, int y, int bright)
{
    draw_v3_scaled(e, img, x, y, 1, bright);
}

/* T-0110: рамка-когитатор 240x240 (RLE, палитра 16 цветов, прозрачный индекс
 * пропускается — окно остаётся картой). Рисуется поверх поля миссии и под HUD. */
static void draw_frame_gothic_a(Emu *e)
{
    const WahFrameImage *img = &wah_frame_gothic_a;
    int pos = 0;
    int i;

    if (e == NULL || img->rle == NULL || img->palette == NULL || img->w == 0) {
        return;
    }
    for (i = 0; i + 1 < (int)img->rle_len; i += 2) {
        int n = (int)img->rle[i];
        uint8_t idx = img->rle[i + 1];
        int k;

        if (idx != img->transparent) {
            uint16_t c = img->palette[idx];
            for (k = 0; k < n; k++) {
                int p = pos + k;
                fb_px(e, p % (int)img->w, p / (int)img->w, c);
            }
        }
        pos += n;
    }
}

/* T-0066: фон 240x240 (новый графический пак). */
static void draw_bg(Emu *e, int id)
{
    if (id < 0 || id >= WAH_V3_GEN_BG_COUNT) {
        return;
    }
    draw_gen_scaled(e, &wah_v3_gen_bg[id], 0, 0, 1, 100);
}

static void draw_icon(Emu *e, int icon, int x, int y, int bright)
{
    if (icon < 0 || icon >= WAH_V3_ICONS_COUNT) {
        return;
    }
    draw_v3(e, &wah_v3_icons[icon], x, y, bright);
}

/* T-0096: иконка 16x16 половинного размера (8x8) для компактных HUD-блоков
 * вокруг круга радара. Берём каждый второй пиксель (4bpp, старший ниббл — левый). */
static void draw_icon_half(Emu *e, int icon, int x, int y, int bright)
{
    const WahV3Image *img;
    int ix;
    int iy;
    int stride;

    if (icon < 0 || icon >= WAH_V3_ICONS_COUNT) {
        return;
    }
    img = &wah_v3_icons[icon];
    if (img->pixels == NULL || img->palette == NULL || img->w == 0 || img->h == 0) {
        return;
    }
    stride = ((int)img->w + 1) / 2;
    for (iy = 0; iy < (int)img->h; iy += 2) {
        const uint8_t *src = img->pixels + (size_t)iy * (size_t)stride;
        for (ix = 0; ix < (int)img->w; ix += 2) {
            uint8_t idx = (ix & 1) ? (uint8_t)(src[ix >> 1] & 0x0Fu)
                                   : (uint8_t)(src[ix >> 1] >> 4);
            uint16_t c;
            if (idx == img->transparent) {
                continue;
            }
            c = img->palette[idx];
            if (bright < 100) {
                c = color_shade(c, bright);
            }
            fb_px(e, x + ix / 2, y + iy / 2, c);
        }
    }
}

/* T-0066/T-0079b: старые спрайты-помощники (draw_extra, сервиторы, летуны)
 * убраны — их заменяют обои; общий список ВЫСАДКИ разобран на два экрана. */

static int asset_rank_index(const wah_game *g)
{
    uint8_t r = g->marine.rank;
    if (r <= WAH_RANK_SANGUINARY_GUARD) {
        return (int)r;
    }
    if (r == WAH_RANK_DEATH_COMPANY) {
        uint8_t br = wah_marine_base_rank(&g->marine);
        return (br <= WAH_RANK_SANGUINARY_GUARD) ? (int)br : 6;
    }
    if (r == WAH_RANK_DREADNOUGHT_FURIOSO) {
        return 7;
    }
    if (r == WAH_RANK_DREADNOUGHT_LIB) {
        return 8;
    }
    return 6;
}

static int asset_state_index(const wah_game *g, const Emu *e)
{
    uint16_t maxhp = wah_max_hp(&g->progress, &g->marine);
    uint8_t r = g->marine.rank;
    int rk = (e != NULL) ? emu_ritual_active_kind(e) : 0;

    /* T-0079d: во время испытания Чаши/Молитвы спрайт уже ритуальный. */
    if (rk == 0 && e != NULL && emu_ritual_trial_active(e)) {
        rk = emu_ritual_trial_kind(e);
    }

    /* T-0066: активный ритуал важнее состояния спрайта: идёт ремонт — спрайт
     * ремонта, после него — состояние бойца (Рота/ярость/ранение/жажда). */
    if (rk == 1) {
        return 1; /* ремонт */
    }
    if (rk == 2) {
        return 6; /* апотекарион (новое состояние) */
    }
    if (rk == 3) {
        return 7; /* красная чаша (новое состояние) */
    }
    if (rk == 4) {
        return 2; /* молитва */
    }
    if (r == WAH_RANK_DEATH_COMPANY) {
        return 4; /* Рота Смерти */
    }
    if (g->marine.rage >= 100u) {
        return 4; /* чёрная ярость */
    }
    if ((unsigned)g->marine.hp * 10u < (unsigned)maxhp * 3u || g->marine.armor == 0u) {
        return 5; /* критическое ранение: ЗДОР < 30% или БРОНЯ == 0 */
    }
    if (g->marine.thirst > 65u) {
        return 3; /* приступ красной жажды */
    }
    return 0; /* покой */
}

/* v3.3: состояние/индекс спрайта T-0053 для анимаций Мостика и 2/7 (для самотеста). */
int emu_bridge_sprite_state(const Emu *e)
{
    if (e == NULL) {
        return 0;
    }
    return asset_state_index(&e->g, e);
}

int emu_bridge_sprite_index(const Emu *e)
{
    int rank;
    int state;
    if (e == NULL) {
        return 0;
    }
    rank = asset_rank_index(&e->g);
    state = asset_state_index(&e->g, e);
    return rank * WAH_V3_GEN_SPRITE_STATES + state;
}

static void fb_clear_black(Emu *e, int x, int y, int w, int h)
{
    fb_rect(e, x, y, w, h, EMU_COL_BG);
}

/* ==== T-0064: живые пиксель-анимации 6 состояний космодесантника ==== */
/* Базовый слой — статичные спрайты T-0055 96x112 (42 спрайта не меняются):
 * попиксельный сдвиг верха (Y < 62, ноги неподвижны), подмена цветов палитры
 * на лету и процедурные эффекты цветами фреймбуфера. */

#define ANIM_WAIST_Y 62
#define ANIM_W 96
#define ANIM_H 112

/* Зелёные линзы визора (#00FF41 / #007929) — «глаза» шлема. */
static int anim_is_green(uint16_t c)
{
    int r = (int)((c >> 11) & 31u);
    int g = (int)((c >> 5) & 63u);
    int b = (int)(c & 31u);
    return (r <= 6 && g >= 14 && g >= b + 8);
}

/* Жёлтые/золотые блики (#FFE27B / #CD9931). */
static int anim_is_yellow(uint16_t c)
{
    int r = (int)((c >> 11) & 31u);
    int g = (int)((c >> 5) & 63u);
    int b = (int)(c & 31u);
    return (r >= 22 && g >= 34 && b <= 24);
}

/* Красные оттенки брони: #4A0C10 / #8B1418 / #D52429 / #FF595A. */
static int anim_is_red_armor(uint16_t c)
{
    int r = (int)((c >> 11) & 31u);
    int g = (int)((c >> 5) & 63u);
    int b = (int)(c & 31u);
    return (r >= 8 && g <= 26 && r > g + 4 && r > b + 3);
}

/* Красный -> угольно-чёрный: три ступени по яркости исходного оттенка. */
static uint16_t anim_charcoal(uint16_t c)
{
    int r = (int)((c >> 11) & 31u);
    if (r <= 10) {
        return EMU_COL_IRON_DARK; /* #141414 */
    }
    if (r <= 19) {
        return EMU_COL_IRON_MID; /* #262626 */
    }
    return EMU_COL_IRON_LIGHT; /* #3D3D3D — блики граней */
}

/* Подмена цвета на лету: палитра и PNG спрайтов не перезаписываются.
 * Визор/глаза — только в области шлема (sx < 60, sy < 34). */
static uint16_t anim_color(uint16_t c, int state, int frame, int sx, int sy)
{
    if (state == 4) {
        return anim_is_red_armor(c) ? anim_charcoal(c) : c;
    }
    if (sx >= 60 || sy >= 34) {
        return c;
    }
    if (state == 3) {
        return (anim_is_green(c) || anim_is_yellow(c)) ? EMU_COL_EYE_RED : c;
    }
    if (state == 0 && frame == 1) {
        if (anim_is_green(c)) {
            return EMU_COL_VISOR_GREEN; /* #55FF55 */
        }
        if (anim_is_yellow(c)) {
            return EMU_COL_VISOR_YELLOW; /* #FFFF55 */
        }
    }
    return c;
}

int emu_marine_anim_frame(int state, double now_ms)
{
    int t;

    if (!(now_ms > 0.0)) {
        now_ms = 0.0;
    }
    t = (int)fmod(now_ms, 3600000.0);
    switch (state) {
    case 0:
        return (t / EMU_ANIM_IDLE_MS) % 2;
    case 1:
        return (t / EMU_ANIM_REPAIR_MS) % 3;
    case 2:
        return (t / EMU_ANIM_PRAY_MS) % 2;
    case 3:
        return (t / EMU_ANIM_THIRST_MS) % 3;
    case 4:
        return (t / EMU_ANIM_RAGE_MS) % 3;
    case 6:
        return (t / EMU_ANIM_REPAIR_MS) % 2; /* апотекарион */
    case 7:
        return (t / EMU_ANIM_PRAY_MS) % 2;   /* красная чаша */
    default:
        return (t / EMU_ANIM_WOUND_MS) % 2;
    }
}

static void anim_px(Emu *e, int x, int y, int scale, int px, int py, uint16_t c)
{
    if (px < 0 || py < 0 || px >= ANIM_W || py >= ANIM_H) {
        return;
    }
    if (scale == 1) {
        fb_px(e, x + px, y + py, c);
    } else {
        fb_rect(e, x + px * scale, y + py * scale, scale, scale, c);
    }
}

static void anim_fill(Emu *e, int x, int y, int scale, int px, int py, int w, int h,
                      uint16_t c)
{
    int i;
    int j;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            anim_px(e, x, y, scale, px + i, py + j, c);
        }
    }
}

static void anim_line(Emu *e, int x, int y, int scale, int x0, int y0, int x1, int y1,
                      uint16_t c)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    for (;;) {
        anim_px(e, x, y, scale, x0, y0, c);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        {
            int e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }
            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }
    }
}

/* Точка привязки эффектов: центр шлема/визора (одинаков для всех рангов). */
static void anim_anchor_state(int state, int *cx, int *cy)
{
    *cx = 40;
    switch (state) {
    case 2:
        *cy = 38; /* молитва: фигура опущена */
        break;
    case 3:
        *cy = 27; /* жажда: стойка чуть ниже */
        break;
    case 5:
        *cy = 40; /* ранение: сгорблен */
        break;
    default:
        *cy = 22; /* покой/ремонт/ярость: шлем на месте */
        break;
    }
}

/* Правая кромка наплечника на высоте плеч (сварка, короткое замыкание). */
static int anim_shoulder_x(const WahV3Image *img, int cy)
{
    int stride = ((int)img->w + 1) / 2;
    int y;
    int x;
    int best = -1;

    for (y = cy - 4; y <= cy + 4; y++) {
        const uint8_t *src;
        if (y < 0 || y >= (int)img->h) {
            continue;
        }
        src = img->pixels + (size_t)y * (size_t)stride;
        for (x = 0; x < (int)img->w; x++) {
            uint8_t pix = (x & 1) ? (uint8_t)(src[x >> 1] & 0x0Fu)
                                  : (uint8_t)(src[x >> 1] >> 4);
            if (pix != img->transparent && x > best) {
                best = x;
            }
        }
    }
    if (best < 20) {
        return 64;
    }
    return best - 5;
}

/* Базовый слой: спрайт T-0055 со сдвигом верха (Y < 62) и подменой цветов;
 * ноги (Y >= 62) не двигаются. */
static void anim_blit_marine(Emu *e, const WahV3Image *img, int x, int y, int scale,
                             int bright, int state, int frame)
{
    int stride = ((int)img->w + 1) / 2;
    int w = (int)img->w;
    int h = (int)img->h;
    int dx_up = 0;
    int dy_up = 0;
    int pass;
    int sx;
    int sy;

    if (state == 0 && frame == 1) {
        dy_up = -1; /* вдох: верх вверх на 1 px */
    } else if (state == 3) {
        dx_up = (frame == 0) ? -1 : ((frame == 2) ? 1 : 0); /* дрожь -1/0/+1 */
    } else if (state == 4) {
        if (frame == 0) {
            dx_up = -1;
            dy_up = -1; /* замах */
        } else if (frame == 1) {
            dx_up = 2;
            dy_up = 1; /* удар */
        }
    } else if (state == 5) {
        dy_up = (frame == 0) ? 2 : 3; /* тяжёлое дыхание: верх опущен */
    }

    /* Два прохода: сначала ноги, затем верх — сдвинутый вниз верх
     * перекрывает пояс, а не наоборот. */
    for (pass = 0; pass < 2; pass++) {
        int y0 = (pass == 0) ? ANIM_WAIST_Y : 0;
        int y1 = (pass == 0) ? h : ANIM_WAIST_Y;
        int odx = (pass == 1) ? dx_up : 0;
        int ody = (pass == 1) ? dy_up : 0;
        for (sy = y0; sy < y1; sy++) {
            const uint8_t *src = img->pixels + (size_t)sy * (size_t)stride;
            int dy = sy + ody;
            if (dy < 0 || dy >= h) {
                continue;
            }
            for (sx = 0; sx < w; sx++) {
                uint8_t pix = (sx & 1) ? (uint8_t)(src[sx >> 1] & 0x0Fu)
                                       : (uint8_t)(src[sx >> 1] >> 4);
                int dx;
                uint16_t c;
                if (pix == img->transparent) {
                    continue;
                }
                dx = sx + odx;
                if (dx < 0 || dx >= w) {
                    continue;
                }
                c = anim_color(img->palette[pix], state, frame, sx, sy);
                if (bright < 100) {
                    c = color_shade(c, bright);
                }
                anim_px(e, x, y, scale, dx, dy, c);
            }
        }
    }

    if (state == 0 && frame == 1) {
        /* разрыв на поясе заполняется пикселями пояса/брони */
        const uint8_t *src = img->pixels + (size_t)ANIM_WAIST_Y * (size_t)stride;
        for (sx = 0; sx < w; sx++) {
            uint8_t pix = (sx & 1) ? (uint8_t)(src[sx >> 1] & 0x0Fu)
                                   : (uint8_t)(src[sx >> 1] >> 4);
            uint16_t c;
            if (pix == img->transparent) {
                continue;
            }
            c = img->palette[pix];
            if (bright < 100) {
                c = color_shade(c, bright);
            }
            anim_px(e, x, y, scale, sx, ANIM_WAIST_Y - 1, c);
        }
    }
}

/* Дредноут — как раньше (T-0054/T-0055): тряска, красная пульсация, рамка. */
static void anim_blit_dread_legacy(Emu *e, const WahV3Image *img, int x, int y, int scale,
                                   int bright, int t)
{
    int stride = ((int)img->w + 1) / 2;
    int sx;
    int sy;
    int ox_shift = ((t / 35) % 5) - 2;
    int oy_shift = ((t / 55) % 3) - 1;
    int pulse = 35 + (((t / 140) % 4) * 10);

    for (sy = 0; sy < (int)img->h; sy++) {
        const uint8_t *src = img->pixels + (size_t)sy * (size_t)stride;
        for (sx = 0; sx < (int)img->w; sx++) {
            uint8_t pix = (sx & 1) ? (uint8_t)(src[sx >> 1] & 0x0Fu)
                                   : (uint8_t)(src[sx >> 1] >> 4);
            uint16_t c;
            int dx;
            int dy;
            if (pix == img->transparent) {
                continue;
            }
            c = color_lerp(img->palette[pix], EMU_COL_RED_BRIGHT, pulse, 100);
            if (bright < 100) {
                c = color_shade(c, bright);
            }
            dx = sx + ox_shift;
            dy = sy + oy_shift;
            if (scale == 1) {
                fb_px(e, x + dx, y + dy, c);
            } else {
                fb_rect(e, x + dx * scale, y + dy * scale, scale, scale, c);
            }
        }
    }
    fb_frame(e, x - 3, y - 3, 96 * scale + 6, 112 * scale + 6,
             ((t / 120) & 1) ? EMU_COL_RED_BRIGHT : EMU_COL_RED);
}

/* Техно-сервитор справа от десантника (процедурно, без новых ассетов):
 * корпус, голова с красным сенсором, манипулятор к точке сварки. */
static void anim_draw_servitor(Emu *e, int x, int y, int scale, int frame, int weld_x,
                               int weld_y)
{
    int bx = 74;
    int by = 56;
    int hand_y = weld_y + ((frame == 0) ? -2 : 0);
    int i;

    /* ноги-опоры */
    anim_fill(e, x, y, scale, bx + 2, by + 26, 4, 10, EMU_COL_STEEL);
    anim_fill(e, x, y, scale, bx + 12, by + 26, 4, 10, EMU_COL_STEEL);
    /* корпус и ранец */
    anim_fill(e, x, y, scale, bx, by, 16, 26, EMU_COL_STEEL);
    anim_fill(e, x, y, scale, bx + 2, by + 3, 12, 10, EMU_COL_BLUE);
    anim_fill(e, x, y, scale, bx + 1, by + 16, 14, 2, EMU_COL_DARK);
    /* голова: маска-череп и красный сенсор */
    anim_fill(e, x, y, scale, bx + 3, by - 10, 10, 10, EMU_COL_WHITE);
    anim_fill(e, x, y, scale, bx + 5, by - 6, 2, 2, EMU_COL_RED_BRIGHT);
    anim_fill(e, x, y, scale, bx + 9, by - 6, 2, 2, EMU_COL_RED_BRIGHT);
    /* антенна */
    anim_fill(e, x, y, scale, bx + 12, by - 15, 1, 5, EMU_COL_STEEL);
    anim_px(e, x, y, scale, bx + 12, by - 16, EMU_COL_RED_BRIGHT);
    /* манипулятор: плечо -> точка сварки на наплечнике */
    for (i = 0; i < 2; i++) {
        anim_line(e, x, y, scale, bx + 1, by + 6 + i, weld_x + 2, hand_y + i, EMU_COL_STEEL);
    }
    /* клешня-горелка */
    anim_fill(e, x, y, scale, weld_x - 1, hand_y - 2, 4, 3, EMU_COL_STEEL);
    if (frame == 0) {
        /* вспышка сварки 2x2 #FFFFFF на наплечнике */
        anim_fill(e, x, y, scale, weld_x - 1, weld_y - 1, 2, 2, EMU_COL_WELD_WHITE);
    }
}

/* Сервочереп-кадило (11x9) и дым над ним. */
static const char *const ANIM_CENSER_SKULL[9] = {
    "...WWWWW...",
    "..WWWWWWW..",
    ".WWWWWWWWW.",
    "WWWWWWWWWWW",
    "WW.KKWKK.WW",
    "WW.KKWKK.WW",
    ".WWWWWWWWW.",
    "..W.W.W.W..",
    "...WWWWW..."
};

static void anim_draw_censer(Emu *e, int x, int y, int scale, int frame, int cx, int cy)
{
    static const int SMOKE_X[4] = { 3, 7, 4, 8 };
    static const int SMOKE_Y[4] = { -3, -4, -7, -8 };
    int ox = cx + 32;
    int oy = cy - 12;
    int row;
    int col;
    int i;

    for (row = 0; row < 9; row++) {
        const char *s = ANIM_CENSER_SKULL[row];
        for (col = 0; s[col] != '\0'; col++) {
            if (s[col] == 'W') {
                anim_px(e, x, y, scale, ox + col, oy + row, EMU_COL_WHITE);
            } else if (s[col] == 'K') {
                anim_px(e, x, y, scale, ox + col, oy + row, EMU_COL_RED_BRIGHT);
            }
        }
    }
    /* дым: 4 светло-серых пикселя; в кадре 2 поднимаются на 2 px вверх и 1 вбок */
    for (i = 0; i < 4; i++) {
        int sx = SMOKE_X[i] + (frame ? 1 : 0);
        int sy = SMOKE_Y[i] + (frame ? -2 : 0);
        anim_px(e, x, y, scale, ox + sx, oy + sy, EMU_COL_SMOKE_GREY);
    }
}

/* Золотая пиксельная чаша 10x12 («Красная чаша»). */
static const char *const ANIM_CHALICE[12] = {
    "..GGGGGG..",
    ".GGGGGGGG.",
    "GGGGGGGGGG",
    "GGGGGGGGGG",
    ".GGGGGGGG.",
    "..GGGGGG..",
    "...GGGG...",
    "....GG....",
    "....GG....",
    "...GGGG...",
    "..GGGGGG..",
    ".GGGGGGGG."
};

static void anim_draw_chalice(Emu *e, int x, int y, int scale, int cx, int cy)
{
    int ox = cx - 5;
    int oy = cy + 16;
    int row;
    int col;

    for (row = 0; row < 12; row++) {
        const char *s = ANIM_CHALICE[row];
        for (col = 0; s[col] != '\0'; col++) {
            if (s[col] == 'G') {
                anim_px(e, x, y, scale, ox + col, oy + row, EMU_COL_GOLD_BRIGHT);
            }
        }
    }
    /* вверх 3 ярко-алых пикселя #FF1A1A */
    anim_px(e, x, y, scale, cx - 2, oy - 2, EMU_COL_CHALICE_RED);
    anim_px(e, x, y, scale, cx, oy - 3, EMU_COL_CHALICE_RED);
    anim_px(e, x, y, scale, cx + 2, oy - 2, EMU_COL_CHALICE_RED);
}

/* Алый косой крест X (1-2 px). */
static void anim_draw_cross(Emu *e, int x, int y, int scale, int cx, int cy, int size,
                            int thick)
{
    int i;
    int t;
    for (i = 0; i < size; i++) {
        for (t = 0; t < thick; t++) {
            anim_px(e, x, y, scale, cx - size / 2 + i, cy - size / 2 + i + t,
                    EMU_COL_CROSS_RED);
            anim_px(e, x, y, scale, cx + size / 2 - i, cy - size / 2 + i + t,
                    EMU_COL_CROSS_RED);
        }
    }
}

static void draw_fighter_anim(Emu *e, int x, int y, int scale, int bright, int ritual_kind)
{
    const wah_game *g = &e->g;
    int rank = asset_rank_index(g);
    int state;
    int eff;
    int idx;
    int frame;
    int t;
    int is_dread;
    int cx = 40;
    int cy = 22;
    const WahV3Image *img;

    is_dread = (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                g->marine.rank == WAH_RANK_DREADNOUGHT_LIB);

    if (ritual_kind >= 1 && ritual_kind <= 4) {
        state = (ritual_kind == 1) ? 1 : (ritual_kind == 2) ? 6 :
                (ritual_kind == 3) ? 7 : 2;
        eff = ritual_kind;
    } else {
        state = asset_state_index(g, e);
        eff = emu_ritual_active_kind(e);
    }
    /* T-0066: новый пак — 8 состояний, 2-кадровая ИИ-анимация. */
    {
        int gidx = rank * WAH_V3_GEN_SPRITE_STATES + state;
        int gf;
        const WahV3GenImage *gimg;
        if (gidx < 0 || gidx >= WAH_V3_GEN_SPRITES_COUNT) {
            gidx = 0;
        }
        gf = emu_marine_anim_frame(state, e->now_ms) & 1;
        gimg = gf ? &wah_v3_gen_anim[gidx] : &wah_v3_gen_sprites[gidx];
        draw_gen_scaled(e, gimg, x, y, scale, bright);
        return;
    }
    idx = rank * WAH_V3_SPRITE_STATES + state;
    if (idx < 0 || idx >= WAH_V3_SPRITES_COUNT) {
        idx = 0;
    }
    img = &wah_v3_sprites[idx];
    if (img == NULL || img->pixels == NULL || img->palette == NULL) {
        return;
    }
    /* T-0066: новое поколение — 2-кадровая ИИ-анимация из wah_v3_gen_sprites/anim. */
    {
        int gidx = idx;
        int gf;
        const WahV3GenImage *gimg;
        if (gidx < 0 || gidx >= WAH_V3_GEN_SPRITES_COUNT) {
            gidx = 0;
        }
        gf = emu_marine_anim_frame(state, e->now_ms) & 1;
        gimg = gf ? &wah_v3_gen_anim[gidx] : &wah_v3_gen_sprites[gidx];
        draw_gen_scaled(e, gimg, x, y, scale, bright);
        return;
    }
    t = (int)fmod(e->now_ms, 3600000.0);
    if (t < 0) {
        t = 0;
    }
    fb_clear_black(e, x - 5, y - 5, 96 * scale + 10, 112 * scale + 10);

    if (is_dread) {
        anim_blit_dread_legacy(e, img, x, y, scale, bright, t);
        return;
    }

    frame = emu_marine_anim_frame(state, e->now_ms);
    anim_blit_marine(e, img, x, y, scale, bright, state, frame);

    switch (state) {
    case 1: { /* РЕМОНТ В КУЗНЕ: техно-сервитор и сварка на наплечнике */
        int weld_y;
        int weld_x;
        anim_anchor_state(state, &cx, &cy);
        weld_y = cy;
        weld_x = anim_shoulder_x(img, cy);
        anim_draw_servitor(e, x, y, scale, frame, weld_x, weld_y);
        if (frame == 1) {
            /* 5 одиночных искр по дуге вниз-вправо (#FFD700 / #FF6600) */
            static const int SP_DX[5] = { 2, 4, 6, 8, 10 };
            static const int SP_DY[5] = { 1, 4, 7, 11, 15 };
            int k;
            for (k = 0; k < 5; k++) {
                anim_px(e, x, y, scale, weld_x + SP_DX[k], weld_y + SP_DY[k],
                        (k & 1) ? EMU_COL_SPARK_GOLD : EMU_COL_SPARK_ORANGE);
            }
        } else if (frame == 2) {
            /* искры ниже на 5 px и темнеют до #CC3300 + тлеющее пятно 1x1 */
            static const int SP_DX[5] = { 2, 4, 6, 8, 10 };
            static const int SP_DY[5] = { 6, 9, 12, 16, 20 };
            int k;
            for (k = 0; k < 5; k++) {
                anim_px(e, x, y, scale, weld_x + SP_DX[k], weld_y + SP_DY[k],
                        EMU_COL_EMBER_RED);
            }
            anim_px(e, x, y, scale, weld_x, weld_y + 2, EMU_COL_EMBER_RED);
        }
        if (eff == 2) {
            /* Апотекарион: пульсирующий медицинский крест в углу окна */
            int ph = (t / 220) & 1;
            uint16_t mc = ph ? EMU_COL_FG : EMU_COL_WHITE;
            int mx = x + 8 * scale;
            int my = y + 5 * scale;
            fb_rect(e, mx - 5 * scale, my - scale, 10 * scale, 2 * scale, mc);
            fb_rect(e, mx - scale, my - 5 * scale, 2 * scale, 10 * scale, mc);
        }
        break;
    }
    case 2: { /* МОЛИТВА / ИСКУССТВО: луч Примарха, сервочереп-кадило, дым */
        int beam_w = (frame == 0) ? 24 : 28;
        int bx0;
        int bx1;
        int xx;
        int yy;
        int btm;
        anim_anchor_state(state, &cx, &cy);
        btm = cy + 4;
        bx0 = cx - beam_w / 2;
        bx1 = bx0 + beam_w;
        /* золотистый луч #FFD700 через шахматную сетку 1x1 от Y=0 до плеч */
        for (yy = 0; yy <= btm; yy++) {
            for (xx = bx0; xx < bx1; xx++) {
                if (((xx + yy) & 1) == 0) {
                    anim_px(e, x, y, scale, xx, yy, EMU_COL_BEAM_GOLD);
                }
            }
        }
        anim_draw_censer(e, x, y, scale, frame, cx, cy);
        if (eff == 3) {
            /* подвариант «Красная чаша»: золотая чаша 10x12 поверх груди */
            anim_draw_chalice(e, x, y, scale, cx, cy);
        }
        break;
    }
    case 3: { /* ПРИСТУП КРАСНОЙ ЖАЖДЫ: дрожь, красные визоры, аура */
        static const int AURA_DX[5] = { -15, -7, 1, 9, 16 };
        static const int AURA_DY[5] = { 0, 2, -1, 1, 3 };
        int k;
        anim_anchor_state(state, &cx, &cy);
        if (frame == 1) {
            /* кадр 2: 2 горизонтальных красных пикселя-блика от визоров */
            anim_px(e, x, y, scale, cx - 3, cy - 1, EMU_COL_BLIK_RED);
            anim_px(e, x, y, scale, cx - 2, cy - 1, EMU_COL_BLIK_RED);
        }
        /* аура: 5 кроваво-красных пикселей вокруг головы/плеч, вверх по кадрам */
        for (k = 0; k < 5; k++) {
            int ax = cx + AURA_DX[k];
            int ay = cy + AURA_DY[k] - ((k * 2 + frame * 3) % 9);
            anim_px(e, x, y, scale, ax, ay,
                    (k & 1) ? EMU_COL_AURA_BRIGHT : EMU_COL_AURA_RED);
        }
        break;
    }
    case 4: { /* ЧЁРНАЯ ЯРОСТЬ / РОТА СМЕРТИ */
        int dx = 0;
        int dy = 0;
        int k;
        anim_anchor_state(state, &cx, &cy);
        if (frame == 0) {
            dx = -1;
            dy = -1; /* замах */
        } else if (frame == 1) {
            dx = 2;
            dy = 1; /* удар */
        }
        /* алые косые кресты X на наплечниках и нагруднике */
        anim_draw_cross(e, x, y, scale, 15 + dx, cy - 1 + dy, 7, 1);
        anim_draw_cross(e, x, y, scale, 64 + dx, cy - 1 + dy, 7, 1);
        anim_draw_cross(e, x, y, scale, cx + 2 + dx, cy + 20 + dy, 9, 2);
        if (frame == 1) {
            /* красный дуговой след замаха 4 px перед оружием */
            anim_px(e, x, y, scale, 84 + dx, 35 + dy, EMU_COL_CROSS_RED);
            anim_px(e, x, y, scale, 87 + dx, 38 + dy, EMU_COL_AURA_BRIGHT);
            anim_px(e, x, y, scale, 89 + dx, 42 + dy, EMU_COL_CROSS_RED);
            anim_px(e, x, y, scale, 90 + dx, 46 + dy, EMU_COL_AURA_BRIGHT);
        } else if (frame == 2) {
            /* 6 хаотичных пикселей вокс-помех вокруг шлема */
            static const int VOX_X[6] = { -14, 11, -9, 15, -16, 6 };
            static const int VOX_Y[6] = { -6, -9, -13, -3, 3, -12 };
            for (k = 0; k < 6; k++) {
                anim_px(e, x, y, scale, cx + VOX_X[k], cy + VOX_Y[k],
                        (k & 1) ? EMU_COL_RED_BRIGHT : EMU_COL_WHITE);
            }
        }
        break;
    }
    case 5: { /* КРИТИЧЕСКОЕ РАНЕНИЕ: тяжёлое дыхание, КЗ, кровь */
        anim_anchor_state(state, &cx, &cy);
        if (frame == 0) {
            /* короткое замыкание у наплечника/ранца: 3 сине-голубых пикселя */
            anim_px(e, x, y, scale, 72, cy - 4, EMU_COL_ARC_BLUE);
            anim_px(e, x, y, scale, 75, cy - 2, EMU_COL_WHITE);
            anim_px(e, x, y, scale, 73, cy, EMU_COL_ARC_BLUE);
            /* кровь: 1 px #CC0000 из точки пробоя на груди */
            anim_px(e, x, y, scale, cx + 10, cy + 16, EMU_COL_BLOOD_RED);
        } else {
            /* кадр 2: КЗ гаснет, кровь смещается вниз на 4 px */
            anim_px(e, x, y, scale, cx + 10, cy + 20, EMU_COL_BLOOD_RED);
        }
        break;
    }
    default:
        break;
    }
}

static void draw_fighter_sprite(Emu *e, int x, int y, int scale, int bright)
{
    int rank = asset_rank_index(&e->g);
    int state = asset_state_index(&e->g, e);
    int idx = rank * WAH_V3_GEN_SPRITE_STATES + state;
    if (idx < 0 || idx >= WAH_V3_GEN_SPRITES_COUNT) {
        idx = 0;
    }
    draw_gen_scaled(e, &wah_v3_gen_sprites[idx], x, y, scale, bright);
}

/* ==== Текст (UTF-8, шрифт 6x8) ==== */

static uint32_t utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)(*ps);
    uint32_t cp;
    if (s == NULL || s[0] == '\0') {
        return 0u;
    }
    if (s[0] < 0x80u) {
        cp = s[0];
        *ps += 1;
    } else if ((s[0] & 0xE0u) == 0xC0u && s[1] != 0u) {
        cp = ((uint32_t)(s[0] & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
        *ps += 2;
    } else if ((s[0] & 0xF0u) == 0xE0u && s[1] != 0u && s[2] != 0u) {
        cp = ((uint32_t)(s[0] & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) |
             (uint32_t)(s[2] & 0x3Fu);
        *ps += 3;
    } else if ((s[0] & 0xF8u) == 0xF0u && s[1] != 0u && s[2] != 0u && s[3] != 0u) {
        cp = ((uint32_t)(s[0] & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12) |
             ((uint32_t)(s[2] & 0x3Fu) << 6) | (uint32_t)(s[3] & 0x3Fu);
        *ps += 4;
    } else {
        cp = '?';
        *ps += 1;
    }
    return cp;
}

int emu_utf8_chars(const char *s)
{
    int n = 0;
    if (s == NULL) {
        return 0;
    }
    while (*s != '\0') {
        (void)utf8_next(&s);
        n++;
    }
    return n;
}

static uint32_t norm_cp(uint32_t cp)
{
    if (cp >= 'a' && cp <= 'z') {
        return cp - 32u;
    }
    if (cp >= 0x0430u && cp <= 0x044Fu) {
        return cp - 0x20u;
    }
    if (cp == 0x0451u) {
        return 0x0401u;
    }
    switch (cp) {
    case 0x00ABu:
        return '<';
    case 0x00BBu:
        return '>';
    case 0x203Au: /* › — разделитель хлебных крошек (T-0130) */
        return '>';
    case 0x2039u:
        return '<';
    case 0x2014u:
    case 0x2013u:
    case 0x2212u:
        return '-';
    case 0x2026u:
        return '.';
    case 0x00D7u:
        return 'X';
    case 0x00B7u:
        return '.';
    case 0x2190u:
        return '<';
    case 0x2192u:
        return '>';
    case 0x25C2u:
    case 0x25C0u:
        return '<';
    case 0x25B8u:
    case 0x25B6u:
        return '>';
    default:
        return cp;
    }
}

static void fb_char(Emu *e, int x, int y, uint32_t cp, uint16_t color, int scale)
{
    uint8_t rows[7];
    int r;
    int c;
    font_glyph(norm_cp(cp), rows);
    for (r = 0; r < 7; r++) {
        for (c = 0; c < 5; c++) {
            if ((rows[r] & (uint8_t)(1u << (4 - c))) != 0u) {
                fb_rect(e, x + c * scale, y + r * scale, scale, scale, color);
            }
        }
    }
}

static int fb_text(Emu *e, int x, int y, const char *s, uint16_t color, int scale)
{
    int cx = x;
    const char *p = s;
    if (s == NULL) {
        return x;
    }
    while (*p != '\0') {
        uint32_t cp = utf8_next(&p);
        if (cp == '\n') {
            cx = x;
            y += 8 * scale;
            continue;
        }
        fb_char(e, cx, y, cp, color, scale);
        cx += 6 * scale;
    }
    return cx;
}

static int fb_text_max(Emu *e, int x, int y, const char *s, uint16_t color, int scale,
                       int max_chars)
{
    int cx = x;
    const char *p = s;
    int n = 0;
    if (s == NULL) {
        return x;
    }
    while (*p != '\0' && n < max_chars) {
        uint32_t cp = utf8_next(&p);
        fb_char(e, cx, y, cp, color, scale);
        cx += 6 * scale;
        n++;
    }
    return cx;
}

static int fb_text_center(Emu *e, int y, const char *s, uint16_t color, int scale)
{
    int w = emu_utf8_chars(s) * 6 * scale;
    return fb_text(e, (EMU_W - w) / 2, y, s, color, scale);
}

static int fb_text_right(Emu *e, int right, int y, const char *s, uint16_t color, int scale)
{
    int w = emu_utf8_chars(s) * 6 * scale;
    return fb_text(e, right - w, y, s, color, scale);
}

static int fb_text_center_x(Emu *e, int cx, int y, const char *s, uint16_t color)
{
    int w = emu_utf8_chars(s) * 6;
    return fb_text(e, cx - w / 2, y, s, color, 1);
}

void emu_wrap_text(const char *src, int width_chars, char out[][EMU_TEXT_MAX],
                   int max_lines, int *out_lines)
{
    char cur[EMU_TEXT_MAX];
    int cur_bytes = 0;
    int cur_chars = 0;
    int line = 0;
    const char *p = src;

    if (out_lines != NULL) {
        *out_lines = 0;
    }
    if (src == NULL || out == NULL || max_lines <= 0 || width_chars <= 0) {
        return;
    }
    cur[0] = '\0';
    while (*p != '\0' && line < max_lines) {
        char word[EMU_TEXT_MAX];
        int wb = 0;
        int wc = 0;

        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && *p != ' ' && wb < (int)sizeof(word) - 5) {
            const char *before = p;
            (void)utf8_next(&p);
            {
                size_t len = (size_t)(p - before);
                memcpy(word + wb, before, len);
                wb += (int)len;
            }
            wc++;
        }
        word[wb] = '\0';
        if (wc > width_chars) {
            wc = width_chars;
        }
        if (cur_chars == 0) {
            if (wb > (int)sizeof(cur) - 1) {
                wb = (int)sizeof(cur) - 1;
            }
            memcpy(cur, word, (size_t)wb);
            cur[wb] = '\0';
            cur_bytes = wb;
            cur_chars = wc;
        } else if (cur_chars + 1 + wc <= width_chars &&
                   cur_bytes + 1 + wb <= (int)sizeof(cur) - 1) {
            cur[cur_bytes++] = ' ';
            memcpy(cur + cur_bytes, word, (size_t)wb);
            cur_bytes += wb;
            cur[cur_bytes] = '\0';
            cur_chars += 1 + wc;
        } else {
            memcpy(out[line], cur, (size_t)cur_bytes + 1u);
            line++;
            if (line >= max_lines) {
                break;
            }
            if (wb > (int)sizeof(cur) - 1) {
                wb = (int)sizeof(cur) - 1;
            }
            memcpy(cur, word, (size_t)wb);
            cur[wb] = '\0';
            cur_bytes = wb;
            cur_chars = wc;
        }
        if (*p == ' ') {
            p++;
        }
    }
    if (line < max_lines && cur_chars > 0) {
        memcpy(out[line], cur, (size_t)cur_bytes + 1u);
        line++;
    }
    if (out_lines != NULL) {
        *out_lines = line;
    }
}

/* ==== Общие элементы страниц ==== */

static void draw_tri(Emu *e, int x, int y, int dir, uint16_t color)
{
    int i;
    for (i = 0; i < 4; i++) {
        int h = 7 - i * 2;
        if (h <= 0) {
            break;
        }
        if (dir < 0) {
            fb_rect(e, x + (3 - i), y + (7 - h) / 2, 1, h, color);
        } else {
            fb_rect(e, x + i, y + (7 - h) / 2, 1, h, color);
        }
    }
}

/* T-0130: хлебные крошки подэкрана («ВЫСАДКА › МИССИИ») и своя рамка/панель
 * — визуально «вложенный экран»; индикатор разделов N/6 скрыт. */
static void render_crumb_header(Emu *e, const char *crumb)
{
    fb_rect(e, 0, 0, EMU_W, 18, EMU_COL_PANEL);
    fb_frame(e, 1, 1, EMU_W - 2, 16, EMU_COL_GOLD);
    fb_text_center(e, 5, crumb, EMU_COL_GOLD_BRIGHT, 1);
    fb_rect(e, 0, 17, EMU_W, 1, EMU_COL_GOLD);
}

static void render_page_header(Emu *e, int page)
{
    char buf[64];
    char crumb[64];

    if (emu_nav_crumb(e, crumb, sizeof(crumb))) {
        render_crumb_header(e, crumb);
        return;
    }
    /* T-0130: верхний уровень — «РАЗДЕЛ N/6 · ИМЯ». */
    fb_rect(e, 0, 0, EMU_W, 18, EMU_COL_DARK);
    draw_icon(e, PAGE_ICONS[page], 3, 1, 100);
    wah_nav_top_label(page, buf, sizeof(buf));
    fb_text_center(e, 5, buf, EMU_COL_FG, 1);
    fb_rect(e, 0, 17, EMU_W, 1, EMU_COL_FG_DIM);
}

static void render_footer(Emu *e, const char *hint)
{
    char buf[24];
    int depth = emu_nav_depth(e);
    int w;
    int x;
    int total;
    int lx;

    /* T-0135/T-0138: на верхнем уровне текста «A/C — РАЗДЕЛЫ» нет — внизу плашка
     * «[A] ◄ N/6 ► [C]» жёлтым в рамке (A/C листают разделы, стрелки вернули);
     * подэкран — своя подсказка или стандартная, плашка скрыта. */
    hint = wah_nav_hint(depth, hint);
    if (hint != NULL && hint[0] != '\0') {
        fb_text_center(e, 211, hint, color_shade(EMU_COL_FG, 70), 1);
    }
    if (!wah_nav_top_active(depth)) {
        return; /* T-0130: индикатор разделов N/6 в подэкранах скрыт */
    }
    wah_nav_top_counter(e->page, buf, sizeof(buf));
    w = emu_utf8_chars(buf) * 6;
    /* [A](18) + 2 + ◄(4) + 2 + счётчик + 2 + ►(4) + 2 + [C](18) */
    total = 18 + 2 + 4 + 2 + w + 2 + 4 + 2 + 18;
    x = (EMU_W - total) / 2;
    fb_rect(e, x - EMU_COUNTER_PAD, EMU_COUNTER_Y, total + EMU_COUNTER_PAD * 2, EMU_COUNTER_H,
            EMU_COL_DARK);
    fb_frame(e, x - EMU_COUNTER_PAD, EMU_COUNTER_Y, total + EMU_COUNTER_PAD * 2, EMU_COUNTER_H,
             EMU_COL_GOLD);
    lx = x;
    fb_text(e, lx, EMU_COUNTER_Y + 2, "[A]", EMU_COL_GOLD_BRIGHT, 1);
    lx += 18 + 2;
    draw_tri(e, lx, EMU_COUNTER_Y + 2, -1, EMU_COL_GOLD_BRIGHT);
    lx += 4 + 2;
    fb_text(e, lx, EMU_COUNTER_Y + 2, buf, EMU_COL_GOLD_BRIGHT, 1);
    lx += w + 2;
    draw_tri(e, lx, EMU_COUNTER_Y + 2, 1, EMU_COL_GOLD_BRIGHT);
    lx += 4 + 2;
    fb_text(e, lx, EMU_COUNTER_Y + 2, "[C]", EMU_COL_GOLD_BRIGHT, 1);
}

static void render_toast(Emu *e)
{
    int w;
    if (e->now_ms >= e->toast_until_ms || e->toast[0] == '\0') {
        return;
    }
    w = emu_utf8_chars(e->toast) * 6 + 12;
    if (w > 232) {
        w = 232;
    }
    fb_rect(e, (EMU_W - w) / 2, 198, w, 12, EMU_COL_DARK);
    fb_frame(e, (EMU_W - w) / 2, 198, w, 12, EMU_COL_GOLD);
    fb_text_center(e, 201, e->toast, EMU_COL_GOLD_BRIGHT, 1);
}

/* ==== Реплики ==== */

static const wah_content_line *pick_line(const Emu *e, uint8_t cat, uint32_t salt)
{
    int count = 0;
    int i;
    int want;
    int seen = 0;

    (void)e;
    for (i = 0; i < (int)WCH_LINES_COUNT; i++) {
        if (wch_lines[i].category == cat) {
            count++;
        }
    }
    if (count == 0) {
        return NULL;
    }
    want = (int)(salt % (uint32_t)count);
    for (i = 0; i < (int)WCH_LINES_COUNT; i++) {
        if (wch_lines[i].category == cat) {
            if (seen == want) {
                return &wch_lines[i];
            }
            seen++;
        }
    }
    return NULL;
}

static uint8_t mood_cat(const Emu *e)
{
    const wah_marine *m = &e->g.marine;
    if (m->rank == WAH_RANK_DEATH_COMPANY) {
        return (uint8_t)WCH_LCAT_DEATH_COMPANY;
    }
    if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO || m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        return (uint8_t)WCH_LCAT_DREADNOUGHT;
    }
    if (m->rage >= 50u) {
        return (uint8_t)WCH_LCAT_RAGE;
    }
    if (m->thirst >= 50u) {
        return (uint8_t)WCH_LCAT_THIRST;
    }
    if (m->rank <= WAH_RANK_SANGUINARY_GUARD) {
        uint8_t c = (uint8_t)(WCH_LCAT_RANK_SCOUT + m->rank);
        const wah_content_line *ln = pick_line(e, c, (uint32_t)(e->g.marine.level + e->g.marine.killsTotal));
        if (ln != NULL) {
            return c;
        }
    }
    return (uint8_t)WCH_LCAT_CALM;
}

static void render_quote(Emu *e, int x, int y, int w, int h)
{
    const wah_content_line *ln;
    char text[EMU_TEXT_MAX * 2];
    char wrapped[3][EMU_TEXT_MAX];
    int n = 0;
    int i;

    (void)x;
    (void)w;
    (void)h;

    ln = pick_line(e, mood_cat(e), (uint32_t)(e->g.marine.killsTotal + e->g.marine.level +
                                              (e->epoch / 47u)));
    if (ln == NULL || ln->text_count == 0u || ln->text[0] == NULL) {
        return;
    }
    snprintf(text, sizeof(text), "%s%s%s", ln->text[0],
             (ln->text_count > 1u && ln->text[1] != NULL) ? " " : "",
             (ln->text_count > 1u && ln->text[1] != NULL) ? ln->text[1] : "");
    emu_wrap_text(text, 37, wrapped, 3, &n);
    for (i = 0; i < n && i < 3; i++) {
        fb_text_center(e, y + 4 + i * 8, wrapped[i], EMU_COL_STEEL, 1);
    }
}

/* ==== 1/7 МОСТИК ==== */

static void bar(Emu *e, int x, int y, int w, int h, int cur, int max, uint16_t color)
{
    int fill;
    fb_rect(e, x, y, w, h, EMU_COL_DARK);
    fb_frame(e, x, y, w, h, color_shade(color, 55));
    if (max <= 0) {
        return;
    }
    fill = cur * (w - 2) / max;
    if (fill < 0) {
        fill = 0;
    }
    if (fill > w - 2) {
        fill = w - 2;
    }
    if (fill > 0) {
        fb_rect(e, x + 1, y + 1, fill, h - 2, color);
    }
}

static void render_bridge(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    uint16_t maxhp = wah_max_hp(&e->g.progress, m);
    uint16_t maxar = wah_max_armor(&e->g.progress, m);
    char buf[80];
    uint16_t values[4];
    uint16_t maxv[4];
    const char *lbl[4] = { EMU_SCALE_HP, EMU_SCALE_AR, EMU_SCALE_TH, EMU_SCALE_RG };
    const int icons[4] = { IC_HEART, IC_SHIELD, IC_DROP, IC_FLAME };
    const uint16_t cols[4] = { EMU_COL_FG, EMU_COL_BLUE, EMU_COL_GOLD, EMU_COL_RED_BRIGHT };
    static const char *const RITUAL_NAMES[5] = {
        "", "РЕМОНТ", "АПОТЕКАРИОН", "КРАСНАЯ ЧАША", "МОЛИТВА"
    };
    int i;
    int rk;
    uint32_t lvl_xp;
    uint32_t next_xp;
    int xp_pct;

    draw_bg(e, WAH_V3_GEN_BG_BRIDGE);
    render_page_header(e, EMU_PAGE_BRIDGE);
    if (fsm_indicator_x5(&e->g)) {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        uint16_t c = phase ? EMU_COL_GOLD : EMU_COL_GOLD_BRIGHT;
        fb_text_right(e, 236, 5, "[X5]", c, 1);
    }

    fb_text(e, 4, 19, m->name[0] ? m->name : "БРАТ БЕЗЫМЯННЫЙ", EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "%s  LV %u", wah_rank_name(m->rank), (unsigned)m->level);
    fb_text(e, 4, 35, buf, (m->rank == WAH_RANK_DEATH_COMPANY) ? EMU_COL_RED_BRIGHT
                                                                  : EMU_COL_GOLD, 1);
    lvl_xp = wah_level_xp_for(m->level);
    next_xp = (m->level < WAH_LEVEL_MAX) ? wah_level_xp_for((uint8_t)(m->level + 1u))
                                         : WAH_LEVEL_XP_CAP;
    snprintf(buf, sizeof(buf), "XP %u/%u", (unsigned)m->xp, (unsigned)next_xp);
    fb_text_right(e, 236, 35, buf, EMU_COL_STEEL, 1);
    xp_pct = 0;
    if (next_xp > lvl_xp) {
        xp_pct = (int)((m->xp - lvl_xp) * 100u / (next_xp - lvl_xp));
        if (xp_pct < 0) {
            xp_pct = 0;
        }
        if (xp_pct > 100) {
            xp_pct = 100;
        }
    }
    bar(e, 4, 44, 232, 6, xp_pct, 100, EMU_COL_FG);

    draw_fighter_anim(e, 4, 53, 1, 100, 0);

    values[0] = m->hp;
    maxv[0] = maxhp;
    values[1] = m->armor;
    maxv[1] = maxar;
    values[2] = m->thirst;
    maxv[2] = 100u;
    values[3] = m->rage;
    maxv[3] = 100u;
    for (i = 0; i < 4; i++) {
        int y = 54 + i * 24;
        uint16_t col = cols[i];
        draw_icon(e, icons[i], 104, y, 100);
        /* v3.3: только числовые значения, без % и без тумблера */
        snprintf(buf, sizeof(buf), "%s %u/%u", lbl[i], (unsigned)values[i],
                 (unsigned)maxv[i]);
        fb_text(e, 124, y + 3, buf, col, 1);
        bar(e, 124, y + 13, 108, 5, (int)values[i], (int)maxv[i], col);
    }
    rk = emu_ritual_active_kind(e);
    {
        char tbuf[40];
        const char *act = NULL;
        double rem_ms = 0.0;
        /* T-0066: сначала активное действие с таймером — что боец делает сейчас. */
        if (rk >= 1 && rk <= 4) {
            act = RITUAL_NAMES[rk];
            rem_ms = emu_ritual_remaining_ms(e);
        } else if (m->activeActionType == WAH_ACTION_SORTIE) {
            act = "ВЫСАДКА";
            if (m->actionEndEpoch > e->epoch) {
                rem_ms = (double)(m->actionEndEpoch - e->epoch) * 1000.0;
            }
        } else if (m->activeActionType == WAH_ACTION_PATROL) {
            act = "ПАТРУЛЬ";
            if (m->actionEndEpoch > e->epoch) {
                rem_ms = (double)(m->actionEndEpoch - e->epoch) * 1000.0;
            }
        }
        if (act != NULL && rk >= 1 && rk <= 4) {
            /* T-0103 (доп. 23.12): процедура — одна строка с обратным отсчётом
             * «АПОТЕКАРИОН · 01:25» / «РЕМОНТ · 01:25». */
            int sec = (int)((rem_ms + 999.0) / 1000.0);
            if (sec < 0) {
                sec = 0;
            }
            snprintf(tbuf, sizeof(tbuf), "%s · %02d:%02d", act, sec / 60, sec % 60);
            fb_text(e, 104, 148, tbuf, EMU_COL_GOLD_BRIGHT, 1);
        } else if (act != NULL) {
            fb_text(e, 104, 148, act, EMU_COL_GOLD_BRIGHT, 1);
            if (rem_ms > 0.0) {
                format_remaining(tbuf, sizeof(tbuf), rem_ms);
                fb_text(e, 104, 157, tbuf, EMU_COL_WHITE, 1);
            }
        } else {
            const char *alarm = "ГОТОВ К БОЮ";
            uint16_t acol = color_shade(EMU_COL_FG, 90);
            if (m->rank == WAH_RANK_DEATH_COMPANY) {
                alarm = "РОТА СМЕРТИ";
                acol = EMU_COL_RED_BRIGHT;
            } else if (m->rage >= 100u) {
                alarm = "ЧЁРНАЯ ЯРОСТЬ";
                acol = EMU_COL_RED_BRIGHT;
            } else if ((unsigned)m->hp * 10u < (unsigned)maxhp * 3u || m->armor == 0u) {
                alarm = "РАНЕНИЕ";
                acol = EMU_COL_RED_BRIGHT;
            } else if (m->thirst >= 90u) {
                /* T-0112: «КРАСНАЯ ЖАЖДА» — от 90 (было > 65). */
                alarm = "КРАСНАЯ ЖАЖДА";
                acol = EMU_COL_RED_BRIGHT;
            } else if (e->g.progress.dailyQuestProgress > 0u && !e->g.progress.dailyQuestClaimed) {
                alarm = "ПРИКАЗ ДНЯ ГОТОВ";
                acol = EMU_COL_RED_BRIGHT;
            }
            fb_text(e, 104, 148, alarm, acol, 1);
            if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                m->rank == WAH_RANK_DREADNOUGHT_LIB) {
                fb_text(e, 104, 157, "ДРЕДНОУТ", EMU_COL_GOLD_BRIGHT, 1);
            }
        }
    }

    render_quote(e, 4, 166, 232, 30);

    if (m->activeActionType == WAH_ACTION_PATROL) {
        /* T-0130: [B] на Мостике — Досье; [B] не занят отзывом (отзыв — долгое [C]). */
        fb_text_center(e, 199, EMU_HINT_BRIDGE_PATROL, EMU_COL_RED_BRIGHT, 1);
    } else {
        fb_text_center(e, 199,
                       (!e->g.progress.dailyQuestClaimed && e->g.progress.dailyQuestProgress > 0u)
                           ? EMU_HINT_BRIDGE : EMU_HINT_BRIDGE_DOSSIER,
                       EMU_COL_FG, 1);
    }
    render_footer(e, NULL);
}

/* ==== 2/7 ВЫСАДКА НА СКИТАЛЬЦА ==== */

static void render_sortie_base(Emu *e)
{
    int blink = ((int)(e->now_ms / 450.0)) & 1;
    char buf[64];

    draw_bg(e, WAH_V3_GEN_BG_DROP_BAY);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text_center(e, 23, EMU_SORTIE_TITLE_FULL, EMU_COL_GOLD_BRIGHT, 1);
    fb_frame(e, 14, 35, 212, 128, EMU_COL_FG_DIM);
    /* T-0057: десантник, руки, поверх фона — летающие сервиторы (приглушены),
     * человек-сервитор в углу; текст рисуется последним */
    draw_fighter_anim(e, 72, 42, 1, 100, 0);
    fb_text_center(e, 168, "СЕРВО-СБОРКА ДОСПЕХА", color_shade(EMU_COL_STEEL, 80), 1);
    snprintf(buf, sizeof(buf), "%s  LV %u", wah_rank_name(e->g.marine.rank),
             (unsigned)e->g.marine.level);
    fb_text_center(e, 178, buf, EMU_COL_GOLD, 1);
    {
        char bbuf[48];
        if (emu_busy_line(e, bbuf, sizeof(bbuf)) ||
            e->g.marine.activeActionType != WAH_ACTION_NONE) {
            if (bbuf[0] == '\0') {
                snprintf(bbuf, sizeof(bbuf), "БОЕЦ ЗАНЯТ");
            }
            fb_text_center(e, 189, bbuf, EMU_COL_RED_BRIGHT, 1);
        }
    }
    {
        char hint[48];
        snprintf(hint, sizeof(hint), "[B] %s", EMU_SORTIE_TITLE_SHORT);
        fb_text_center(e, 199, hint, blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 2);
    }
    render_footer(e, NULL);
}

/* T-0079b: два экрана ВЫСАДКИ. Экран 1 — выбор режима (ЗАЧИСТКА СКИТАЛЬЦА /
 * ПОИСКОВАЯ МИССИЯ), экран 2 — три миссии выбранного режима. Персонаж слева,
 * как на Мостике; фон — зал высадки. */

static void panel_text_center(Emu *e, int x0, int w, int y, const char *s,
                              uint16_t color, int scale)
{
    int tw = emu_utf8_chars(s) * 6 * scale;
    fb_text(e, x0 + (w - tw) / 2, y, s, color, scale);
}

/* T-0125: список ВЫСАДКИ — 3 пункта: МИССИИ (вход в список миссий кампании),
 * ЗАЧИСТКА СКИТАЛЬЦА (радар), ПОИСКОВАЯ МИССИЯ (патруль). [A]/[C] — выбор
 * пункта, [B] — войти/старт, долгое [B] — назад (на Мостик/карусель). */
static void render_sortie_list(Emu *e)
{
    static const char *const ITEMS[EMU_SORTIE_LIST_COUNT] = {
        "МИССИИ",
        "ЗАЧИСТКА СКИТАЛЬЦА",
        "ПОИСКОВАЯ МИССИЯ"
    };
    static const char *const IDESC[EMU_SORTIE_LIST_COUNT] = {
        "ВЫБОР МИССИИ КАМПАНИИ",
        "2 МИН: РАДАР, ФРАГИ, XP",
        "1-3 Ч: ФРАГИ, XP, РЕЛИКВИИ"
    };
    const int px = 102;
    const int pw = 136;
    int i;
    int cur = e->sortie_list_cursor;
    int phase = ((int)(e->now_ms / 450.0)) & 1;

    if (cur < 0 || cur >= EMU_SORTIE_LIST_COUNT) {
        cur = 0;
    }
    draw_bg(e, WAH_V3_GEN_BG_DROP_BAY);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text_center(e, 23, EMU_SORTIE_TITLE_FULL, EMU_COL_GOLD_BRIGHT, 1);
    draw_fighter_anim(e, 4, 53, 1, 100, 0);

    for (i = 0; i < EMU_SORTIE_LIST_COUNT; i++) {
        int y = 48 + i * 32;
        int selected = (i == cur);
        uint16_t fg = selected ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG;
        fb_rect(e, px, y, pw, 24, selected ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, px, y, pw, 24,
                 selected ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
        panel_text_center(e, px, pw, y + 8, ITEMS[i], fg, 1);
        if (selected) {
            draw_tri(e, px + 4, y + 8, 1, phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD);
        }
    }
    {
        char bbuf[64];
        if (e->g.marine.activeActionType == WAH_ACTION_PATROL) {
            /* T-0131: активное задание — отзыв патруля из списка ВЫСАДКИ. */
            snprintf(bbuf, sizeof(bbuf), "АКТИВЕН: ПАТРУЛЬ %u Ч · [B] ОТОЗВАТЬ",
                     (unsigned)(e->g.marine.actionParam ? e->g.marine.actionParam : 1u));
            fb_text_center(e, 182, bbuf, EMU_COL_RED_BRIGHT, 1);
        } else if (emu_busy_line(e, bbuf, sizeof(bbuf)) ||
                   e->g.marine.activeActionType != WAH_ACTION_NONE) {
            if (bbuf[0] == '\0') {
                snprintf(bbuf, sizeof(bbuf), "БОЕЦ ЗАНЯТ");
            }
            fb_text_center(e, 182, bbuf, EMU_COL_GOLD_BRIGHT, 1);
        } else {
            fb_text_center(e, 182, IDESC[cur], EMU_COL_FG, 1);
        }
    }
    render_footer(e, NULL);
}

static void render_sortie_missions(Emu *e)
{
    static const char *const MTITLE[2] = { "ЗАЧИСТКА СКИТАЛЬЦА", "ПОИСКОВАЯ МИССИЯ" };
    static const char *const MDESC[3] = {
        "1 Ч: СИГНАЛ SOS, ПОИСК БРАТА",
        "2 Ч: РАЗВЕДКА, СЛЕДЫ КСЕНО",
        "3 Ч: РЕЛИКВИИ, ГЛАВНЫЙ ГРИНД"
    };
    static const char *const ZDESC[9] = {
        "2 МИН · ЛУЧ ИДЁТ САМ",
        "КРЕСТИК — ВЫБОР ЦЕЛИ",
        "[B] — ОГОНЬ",
        "БЛИЖНИЙ — ПЕРВЫМ",
        "ЯРКАЯ 100% ТУСКЛАЯ 50%",
        "ПОГАСЛА — НЕ ДОСТАТЬ",
        "ПАТР. 0 → ПЕРЕЗАРЯДКА",
        "ЖАР → КЛИН · [A] СБРОС",
        "ДОЛГО [C] — ЭВАКУАЦИЯ"
    };
    const int px = 102;
    const int pw = 136;
    int i;
    int cur = e->sortie_cursor;
    EmuSortieOpt opt;

    if (cur < 0 || cur >= 4) {
        cur = (e->sortie_mode == 0) ? 0 : 1;
    }
    draw_bg(e, WAH_V3_GEN_BG_DROP_BAY);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text_center(e, 23, EMU_SORTIE_TITLE_FULL, EMU_COL_GOLD_BRIGHT, 1);
    draw_fighter_anim(e, 4, 53, 1, 100, 0);

    if (e->sortie_mode == 0) {
        /* T-0097: одна зачистка 2 мин — экран-описание и [B] НАЧАТЬ. */
        int blink = ((int)(e->now_ms / 450.0)) & 1;
        panel_text_center(e, px, pw, 40, MTITLE[0], EMU_COL_GOLD_BRIGHT, 1);
        fb_rect(e, px, 52, pw, 112, EMU_COL_DARK);
        fb_frame(e, px, 52, pw, 112, EMU_COL_FG_DIM);
        for (i = 0; i < 9; i++) {
            uint16_t col = (i == 0 || i == 8) ? EMU_COL_GOLD : EMU_COL_FG;
            panel_text_center(e, px, pw, 56 + i * 12, ZDESC[i], col, 1);
        }
        {
            char bbuf[48];
            if (emu_busy_line(e, bbuf, sizeof(bbuf)) ||
                e->g.marine.activeActionType != WAH_ACTION_NONE) {
                if (bbuf[0] == '\0') {
                    snprintf(bbuf, sizeof(bbuf), "БОЕЦ ЗАНЯТ");
                }
                fb_text_center(e, 180, bbuf, EMU_COL_GOLD_BRIGHT, 1);
            } else {
                fb_text_center(e, 176, "[B] НАЧАТЬ",
                               blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 2);
            }
        }
    render_footer(e, NULL);
        return;
    }

    panel_text_center(e, px, pw, 46, MTITLE[e->sortie_mode], EMU_COL_GOLD_BRIGHT, 1);
    for (i = 0; i < 3; i++) {
        int idx = 1 + i;
        int y = 60 + i * 26;
        int selected = (idx == e->sortie_cursor);
        uint16_t fg;
        if (!emu_sortie_choice_get(e, idx, &opt)) {
            continue;
        }
        fg = opt.available ? (selected ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG)
                           : color_shade(EMU_COL_STEEL, 35);
        fb_rect(e, px, y, pw, 22, selected ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, px, y, pw, 22,
                 selected ? EMU_COL_GOLD_BRIGHT
                          : (opt.available ? EMU_COL_FG_DIM
                                           : color_shade(EMU_COL_FG, 25)));
        panel_text_center(e, px, pw, y + 8, opt.label, fg, 1);
    }
    {
        char bbuf[48];
        if (emu_busy_line(e, bbuf, sizeof(bbuf)) ||
            e->g.marine.activeActionType != WAH_ACTION_NONE) {
            if (bbuf[0] == '\0') {
                snprintf(bbuf, sizeof(bbuf), "БОЕЦ ЗАНЯТ");
            }
            fb_text_center(e, 182, bbuf, EMU_COL_GOLD_BRIGHT, 1);
        } else if (emu_sortie_choice_get(e, cur, &opt) && opt.available) {
            fb_text_center(e, 182, MDESC[(cur >= 1) ? (cur - 1) : 0], EMU_COL_STEEL, 1);
        }
    }
    render_footer(e, NULL);
}

static void render_mission_menu(Emu *e);

static void render_sortie(Emu *e)
{
    if (e->g.state == ST_LIST) {
        if (e->sortie_screen == 0) {
            render_sortie_list(e); /* T-0125: МИССИИ / ЗАЧИСТКА / ПОИСК */
        } else if (e->sortie_screen == 2) {
            render_mission_menu(e); /* T-0125: список миссий (бывшая КАМПАНИЯ) */
        } else {
            render_sortie_missions(e);
        }
    } else {
        render_sortie_base(e);
    }
}

/* T-0088/T-0125: список миссий кампании (внутри ВЫСАДКИ первым пунктом МИССИИ).
 * Список 1..6 по именам (id карт не показываются), закрытые — замок
 * (missionsDone) или «УР.N», пройденные — «ВЫП.», [B] на открытой — БРИФИНГ. */
static void render_mission_menu(Emu *e)
{
    int i;
    char buf[64];

    int first;
    int unlocked_total = 0;
    int rows = 6; /* T-0141: в окне 6 строк, остальные — скролл за курсором */

    draw_bg(e, WAH_V3_GEN_BG_DROP_BAY);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text(e, 8, 23, "ВЫБОР МИССИИ", EMU_COL_FG, 1);
    for (i = 0; i < WAH_MISSION_COUNT; i++) {
        unlocked_total += emu_mission_unlocked(e, i + 1) ? 1 : 0;
    }
    snprintf(buf, sizeof(buf), "ОТКРЫТО %d/%d", unlocked_total, WAH_MISSION_COUNT);
    fb_text_right(e, 232, 23, buf, EMU_COL_GOLD, 1);
    first = e->mission_cursor - 2;
    if (first < 0) {
        first = 0;
    }
    if (first > WAH_MISSION_COUNT - rows) {
        first = WAH_MISSION_COUNT - rows;
    }

    for (i = first; i < first + rows && i < WAH_MISSION_COUNT; i++) {
        int y = 38 + (i - first) * 28;
        int selected = (i == e->mission_cursor);
        int unlocked = emu_mission_unlocked(e, i + 1);
        int done = (e->g.progress.missionsDone & (1u << (unsigned)i)) != 0u;
        uint16_t fg = unlocked ? (selected ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG)
                               : color_shade(EMU_COL_STEEL, 55);
        fb_rect(e, 6, y, 228, 24, selected ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, 6, y, 228, 24,
                 selected ? EMU_COL_GOLD_BRIGHT
                          : (unlocked ? EMU_COL_FG_DIM : color_shade(EMU_COL_FG, 25)));
        snprintf(buf, sizeof(buf), "МИССИЯ %d — %s", i + 1, emu_mission_name(i + 1));
        fb_text(e, 12, y + 8, buf, fg, 1);
        if (done) {
            fb_text_right(e, 230, y + 8, "ВЫП.", EMU_COL_GOLD, 1);
        } else if (!unlocked) {
            int prev_done = (i == 0) ? 1 : ((e->g.progress.missionsDone &
                             (1u << (unsigned)(i - 1))) != 0u);
            uint8_t gate = wah_mission_level_gate(i + 1);
            if (i > 0 && prev_done && e->g.marine.level < gate) {
                /* T-0097: миссия закрыта уровнем — сказать, каким. */
                snprintf(buf, sizeof(buf), "УР.%u", (unsigned)gate);
                fb_text_right(e, 208, y + 8, buf, color_shade(EMU_COL_GOLD, 80), 1);
            } else {
                draw_icon(e, IC_LOCK, 212, y + 2, 80);
            }
        }
        if (selected) {
            int phase = ((int)(e->now_ms / 450.0)) & 1;
            draw_tri(e, 8, y + 8, 1, phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD);
        }
    }
    render_footer(e, NULL);
}

/* T-0105: брифинг миссии — после выбора (до СБОРа/старта): карта/миссия,
 * список целей, лимит T=120+2*(W+H), [B] НАЧАТЬ, [C] НАЗАД. */
static void render_mission_brief(Emu *e)
{
    const wah_map_def *md;
    int no;
    int ex = 0;
    int on = 0;
    int off = 0;
    int gk;
    int y = 48;
    char buf[64];

    draw_bg(e, WAH_V3_GEN_BG_BRIDGE);
    render_page_header(e, EMU_PAGE_SORTIE); /* T-0130: крошки «ВЫСАДКА › БРИФИНГ» */
    no = e->mission_cursor + 1;
    if (no < 1 || no > WAH_MISSION_COUNT) {
        no = 1;
    }
    md = emu_mission_map(no);
    /* T-0125: имя миссии вместо id карты. */
    snprintf(buf, sizeof(buf), "МИССИЯ %d — %s", no, emu_mission_name(no));
    fb_text(e, 8, 24, buf, EMU_COL_GOLD_BRIGHT, 1);
    fb_text(e, 8, 35, "ЦЕЛИ:", EMU_COL_FG_DIM, 1);
    wah_mission_goal_plan(no, &ex, &on, &off);
    gk = wah_mission_goal_kind(no);
    y = 48;
    /* T-0113: в брифе — лорные имена точек (что именно проверить/включить). */
    if (ex > 0) {
        const wah_goal_lore *l =
            wah_mission_goal_lore(no, WAH_GOAL_POINT_EXAMINE);
        snprintf(buf, sizeof(buf), " - ПРОВЕРИТЬ: %s",
                 (l != NULL) ? l->hud : "ТОЧКА");
        fb_text(e, 12, y, buf, EMU_COL_WHITE, 1);
        y += 12;
    }
    if (on > 0) {
        const wah_goal_lore *l =
            wah_mission_goal_lore(no, WAH_GOAL_POINT_SWITCH_ON);
        snprintf(buf, sizeof(buf), " - ВКЛЮЧИТЬ: %s",
                 (l != NULL) ? l->hud : "ТЕРМИНАЛ");
        fb_text(e, 12, y, buf, EMU_COL_WHITE, 1);
        y += 12;
    }
    if (off > 0) {
        const wah_goal_lore *l =
            wah_mission_goal_lore(no, WAH_GOAL_POINT_SWITCH_OFF);
        snprintf(buf, sizeof(buf), " - ОТКЛЮЧИТЬ: %s",
                 (l != NULL) ? l->hud : "ТЕРМИНАЛ");
        fb_text(e, 12, y, buf, EMU_COL_WHITE, 1);
        y += 12;
    }
    if (gk == WAH_GOAL_SEAL_EXIT) {
        fb_text(e, 12, y, " - ЗАПЕЧАТАТЬ УЛЕЙ", EMU_COL_WHITE, 1);
        y += 12;
    } else if (gk == WAH_GOAL_MARKERS_EXIT) {
        int need = (md != NULL && md->object_count < WAH_MISSION_MARKERS)
                       ? (int)md->object_count
                       : WAH_MISSION_MARKERS;
        snprintf(buf, sizeof(buf), " - МАРКЕРЫ: %d", need);
        fb_text(e, 12, y, buf, EMU_COL_WHITE, 1);
        y += 12;
    } else if (gk == WAH_GOAL_OBJECT_EXIT) {
        fb_text(e, 12, y, " - ВЗЯТЬ РЕЛИКВИЮ", EMU_COL_WHITE, 1);
        y += 12;
    }
    fb_text(e, 12, y, " - ВЫХОД", EMU_COL_GOLD_BRIGHT, 1);
    /* T-0106: боец — текущее/макс HP и AR (рост с уровнем виден сразу). */
    {
        uint16_t mhp = wah_max_hp(&e->g.progress, &e->g.marine);
        uint16_t mar = wah_max_armor(&e->g.progress, &e->g.marine);
        snprintf(buf, sizeof(buf), "БОЕЦ: HP %u/%u  AR %u/%u",
                 (unsigned)e->g.marine.hp, (unsigned)mhp,
                 (unsigned)e->g.marine.armor, (unsigned)mar);
        fb_text(e, 8, 140, buf, EMU_COL_FG, 1);
    }
    if (md != NULL) {
        int tsec = (int)(WAH_MISSION_TIME_BASE_S +
                         WAH_MISSION_TIME_PER_TILE_S *
                             (double)((int)md->width + (int)md->height));
        snprintf(buf, sizeof(buf), "ЛИМИТ: %d С (120+2*(%d+%d))", tsec,
                 (int)md->width, (int)md->height);
        fb_text(e, 8, 168, buf, EMU_COL_STEEL, 1);
    }
    /* T-0142 (TZ_V10 §1C): бюджет угрозы числом — «УГРОЗА: волна N · засад M». */
    {
        char tbuf[48];
        wah_bal_threat_line(no, tbuf, (int)sizeof(tbuf));
        fb_text(e, 8, 152, tbuf, EMU_COL_STEEL, 1);
    }
    {
        int blink = ((int)(e->now_ms / 450.0)) & 1;
        fb_text_center(e, 190, "[B] НАЧАТЬ",
                       blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
    }
    /* T-0130: подсказка подэкрана «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД»
     * (назад — долгое [B] или [C]). */
    render_footer(e, NULL);
}

/* ==== 3/7 РИТУАЛ ==== */

/* T-0059: свечи-алтарь у «МОЛИТВА». 3 кадра, 6 fps (167 мс): только верхние
 * ряды пламени/фитиля сдвигаются на ±1 px; воск/тела не двигаются, палитра
 * не перекрашивается. */
static const int RITUAL_CANDLE_SWAY[3] = { 0, 1, -1 };

static void draw_ritual_candle(Emu *e, const WahV3Image *img, int dx, int dy,
                               int sway_rows)
{
    int frame = ((int)(e->now_ms / 167.0)) % 3;
    int sway = (frame >= 0) ? RITUAL_CANDLE_SWAY[frame] : 0;
    int stride;
    int x;
    int y;

    if (img == NULL || img->pixels == NULL || img->palette == NULL) {
        return;
    }
    stride = ((int)img->w + 1) / 2;
    for (y = 0; y < (int)img->h; y++) {
        const uint8_t *src = img->pixels + (size_t)y * (size_t)stride;
        int ox = (y < sway_rows) ? sway : 0;
        for (x = 0; x < (int)img->w; x++) {
            uint8_t idx = (x & 1) ? (uint8_t)(src[x >> 1] & 0x0Fu)
                                  : (uint8_t)(src[x >> 1] >> 4);
            uint16_t c;
            if (idx == img->transparent) {
                continue;
            }
            c = img->palette[idx];
            fb_px(e, dx + x + ox, dy + y, c);
        }
    }
}

static void draw_ritual_candles(Emu *e)
{
    /* группа 3 свечей — справа внизу внутри рамки (низ y=147) */
    draw_ritual_candle(e, &wah_v3_candles_cluster, EMU_CANDLE_CLUSTER_X,
                       EMU_CANDLE_CLUSTER_Y, 8);
    /* одиночная высокая — слева внизу внутри рамки (низ y=147) */
    draw_ritual_candle(e, &wah_v3_candle_single, EMU_CANDLE_SINGLE_X,
                       EMU_CANDLE_SINGLE_Y, 10);
}

/* T-0079d: испытание Чаши/Молитвы — та же сцена (чаша/свечи), поверх полоса
 * с зоной и маркером. Маркер идёт 0..1 за 800 мс; зона — золотой блок. */
static void render_ritual_trial(Emu *e)
{
    int kind = emu_ritual_trial_kind(e);
    int imp = emu_ritual_trial_impulse(e);
    int hits = emu_ritual_trial_hits(e);
    double pos = emu_ritual_trial_pos(e);
    double zc = emu_ritual_trial_zone_c(e, imp < 0 ? 0 : imp);
    int bx = EMU_TRIAL_BAR_X;
    int by = EMU_TRIAL_BAR_Y;
    int bw = EMU_TRIAL_BAR_W;
    int bh = EMU_TRIAL_BAR_H;
    int inner = bw - 2;
    int zx;
    int zw;
    int mx;
    char buf[48];

    draw_bg(e, (kind == 3) ? WAH_V3_GEN_BG_CHALICE : WAH_V3_GEN_BG_CHAPEL);
    render_page_header(e, EMU_PAGE_RITUAL);
    snprintf(buf, sizeof(buf), "РЕКВ: %u", (unsigned)e->g.progress.requisitionPoints);
    fb_text_right(e, 236, 6, buf, EMU_COL_GOLD_BRIGHT, 1);

    fb_frame(e, 14, 22, 212, 130, EMU_COL_GOLD);
    draw_fighter_anim(e, 72, 34, 1, 100, kind);
    if (kind == 4) {
        draw_ritual_candles(e);
    }
    fb_rect(e, 16, 23, 208, 12, EMU_COL_DARK);
    fb_text_center(e, 26, (kind == 3) ? "КРАСНАЯ ЧАША" : "МОЛИТВА",
                   EMU_COL_GOLD_BRIGHT, 1);

    snprintf(buf, sizeof(buf), "ИМПУЛЬС %d/%d", imp + 1, EMU_TRIAL_IMPULSES);
    fb_rect(e, 16, 102, 208, 12, EMU_COL_DARK);
    fb_text_center(e, 104, buf, EMU_COL_WHITE, 1);

    /* Полоса: тёмная подложка (чтобы свечи не лезли в трек), фон, зона, маркер. */
    fb_rect(e, bx - 4, by - 4, bw + 8, bh + 8, EMU_COL_DARK);
    fb_rect(e, bx, by, bw, bh, EMU_COL_DARK);
    fb_frame(e, bx, by, bw, bh, EMU_COL_GOLD);
    zx = bx + 1 + (int)((zc - (double)EMU_TRIAL_ZONE_HALF) * (double)inner);
    zw = (int)(2.0 * (double)EMU_TRIAL_ZONE_HALF * (double)inner);
    if (zw < 4) {
        zw = 4;
    }
    if (zx < bx + 1) {
        zx = bx + 1;
    }
    if (zx + zw > bx + bw - 1) {
        zw = bx + bw - 1 - zx;
    }
    fb_rect(e, zx, by + 1, zw, bh - 2, EMU_COL_FG_DIM);
    fb_frame(e, zx, by, zw, bh, EMU_COL_FG);
    mx = bx + 2 + (int)(pos * (double)(inner - 4));
    if (mx < bx + 2) {
        mx = bx + 2;
    }
    if (mx > bx + bw - 4) {
        mx = bx + bw - 4;
    }
    fb_rect(e, mx - 1, by - 4, 4, bh + 8, EMU_COL_WHITE);

    snprintf(buf, sizeof(buf), "ПОПАДАНИЙ: %d", hits);
    fb_rect(e, 16, 136, 208, 11, EMU_COL_DARK);
    fb_text_center(e, 138, buf, EMU_COL_WHITE, 1);
    render_footer(e, "[B] — УДАР В ЗОНУ");
}

static void render_ritual(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    static const char *const NAMES[4] = {
        "РЕМОНТ", "АПОТЕКАРИОН", "КРАСНАЯ ЧАША", "МОЛИТВА"
    };
    static const char *const TABS[4] = {
        "1 РЕМОНТ", "2 АПОТЕКАРИОН", "3 КРАСНАЯ ЧАША", "4 МОЛИТВА"
    };
    static const char *const CARD_LINES[4][6] = {
        { "БРОНЯ: +10 (ДО МАКС.)", "ЗДОР: БЕЗ ИЗМЕНЕНИЙ", "ЖАЖДА: БЕЗ ИЗМЕНЕНИЙ",
          "ЯРОСТЬ: БЕЗ ИЗМЕНЕНИЙ", "ВРЕМЯ: 3 С (00:03)", "ЦЕНА: 10 РЕКВ. (1/БРОНЯ)" },
        { "ЗДОР: +10 (ДО МАКС.)", "БРОНЯ: БЕЗ ИЗМЕНЕНИЙ", "ЖАЖДА: БЕЗ ИЗМЕНЕНИЙ",
          "ЯРОСТЬ: БЕЗ ИЗМЕНЕНИЙ", "ВРЕМЯ: 3 С (00:03)", "ЦЕНА: 2/ЗДОР (РОТА: ×1.5)" },
        { "ЖАЖДА: -40", "ЯРОСТЬ: БЕЗ ИЗМЕНЕНИЙ", "ЗДОР: БЕЗ ИЗМЕНЕНИЙ",
          "БРОНЯ: БЕЗ ИЗМЕНЕНИЙ", "ВРЕМЯ: 3 С (00:03)", "ЦЕНА: 20 РЕКВ." },
        { "МОЛИТВА: 6 Ч", "ЖАЖДА: В НОЛЬ (СБРОС)", "ЯРОСТЬ: -5 (+1/ПРОМАХ)", "ЗДОР: БЕЗ ИЗМЕНЕНИЙ",
          "ВРЕМЯ: 6 Ч", "ЦЕНА: 0 РЕКВ." }
    };
    static const char *const SHORT_LINES[4] = {
        "РЕМОНТ: ВЫБОР AR ШАГОМ 10, 1 РЕКВ/AR",
        "АПОТЕКАРИОН: ВЫБОР HP ШАГОМ 10, 2 РЕКВ/HP",
        "ЧАША: ЖАЖДА -40, 20 РЕКВ.",
        "МОЛИТВА: 6/12 Ч, ЖАЖДА 0, RG -5/-12"
    };
    int act = emu_ritual_active_kind(e);
    int locked = (act != 0) ? 1 : 0;
    int cursor = e->ritual_cursor;
    int preview_kind = (act != 0) ? act : (cursor + 1);
    int i;
    int blink = ((int)(e->now_ms / 450.0)) & 1;
    char buf[80];

    if (emu_ritual_trial_active(e)) {
        render_ritual_trial(e);
        return;
    }

    if (cursor < 0 || cursor > 3) {
        cursor = 0;
    }
    if (locked && act >= 1 && act <= 4) {
        cursor = act - 1;
    }
    if (in_list && e->ritual_card) {
        fb_clear(e, EMU_COL_BG);
    } else {
        {
            int rid_bg = WAH_V3_GEN_BG_FORGE;
            if (preview_kind == 2) rid_bg = WAH_V3_GEN_BG_APOTHECARY;
            else if (preview_kind == 3) rid_bg = WAH_V3_GEN_BG_CHALICE;
            else if (preview_kind >= 4) rid_bg = WAH_V3_GEN_BG_CHAPEL;
            draw_bg(e, rid_bg);
        }
    }
    render_page_header(e, EMU_PAGE_RITUAL);
    snprintf(buf, sizeof(buf), "РЕКВ: %u", (unsigned)e->g.progress.requisitionPoints);
    fb_text_right(e, 236, 6, buf, EMU_COL_GOLD_BRIGHT, 1);

    if (in_list && e->ritual_card) {
        /* Карточка-подменю: эффекты, длительность, цена; [B] ПРИМЕНИТЬ.
         * T-0102: у Апотекариона — выбор HP шагом 10 и время 300 с × (HP/10). */
        int idx = cursor;
        const char *lines[6];
        char ap[6][64]; /* T-0108: «ПЛОТЬ ДРЕДНОУТА НЕ ЛЕЧИТСЯ» = 50 Б в UTF-8 */

        for (i = 0; i < 6; i++) {
            lines[i] = CARD_LINES[idx][i];
        }
        if (idx == 0) {
            /* T-0103: Ремонт — выбор AR шагом 10, время 60 с × (AR/10). */
            int ar = e->ritual_repair_ar;
            int fixed;
            int cost;
            uint32_t sec;

            if (ar < 10) {
                ar = 10;
            }
            fixed = game_ritual_repair_heal(&e->g, ar);
            cost = game_ritual_repair_cost(&e->g, ar);
            sec = game_ritual_repair_sec(&e->g, ar);
            snprintf(ap[0], sizeof(ap[0]), "РЕМОНТ: %d AR (%u МИН)", ar,
                     (unsigned)(sec / 60u));
            snprintf(ap[1], sizeof(ap[1]), "БРОНЯ: +%d (ДО МАКС.)", fixed);
            snprintf(ap[4], sizeof(ap[4]), "ВРЕМЯ: %u:%02u",
                     (unsigned)(sec / 60u), (unsigned)(sec % 60u));
            snprintf(ap[5], sizeof(ap[5]), "ЦЕНА: %d РЕКВ.", cost);
            lines[0] = ap[0];
            lines[1] = ap[1];
            lines[4] = ap[4];
            lines[5] = ap[5];
        }
        if (idx == 1) {
            int hp = e->ritual_apoth_hp;
            int healed;
            int cost;
            uint32_t sec;

            if (e->g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                e->g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
                /* T-0108: плоть Дредноута не лечится — Апотекарион недоступен. */
                snprintf(ap[0], sizeof(ap[0]), "АПОТЕКАРИОН: НЕДОСТУПЕН");
                snprintf(ap[1], sizeof(ap[1]), "ПЛОТЬ ДРЕДНОУТА НЕ ЛЕЧИТСЯ");
                snprintf(ap[4], sizeof(ap[4]), "ВРЕМЯ: НЕТ");
                snprintf(ap[5], sizeof(ap[5]), "ЦЕНА: НЕТ");
                lines[0] = ap[0];
                lines[1] = ap[1];
                lines[4] = ap[4];
                lines[5] = ap[5];
            } else {
                if (hp < 10) {
                    hp = 10;
                }
                healed = game_ritual_apothecary_heal(&e->g, hp);
                cost = game_ritual_apothecary_cost(&e->g, hp);
                sec = game_ritual_apothecary_sec(&e->g, hp);
                snprintf(ap[0], sizeof(ap[0]), "ЛЕЧИТЬ: %d HP (%u МИН)", hp,
                         (unsigned)(sec / 60u));
                snprintf(ap[1], sizeof(ap[1]), "ЗДОР: +%d (ДО МАКС.)", healed);
                snprintf(ap[4], sizeof(ap[4]), "ВРЕМЯ: %u:%02u",
                         (unsigned)(sec / 60u), (unsigned)(sec % 60u));
                snprintf(ap[5], sizeof(ap[5]), "ЦЕНА: %d РЕКВ.", cost);
                lines[0] = ap[0];
                lines[1] = ap[1];
                lines[4] = ap[4];
                lines[5] = ap[5];
            }
        }
        if (idx == 3) {
            /* T-0119: Молитва — выбор 6/12 ч; Жажда в ноль, Ярость −5/−12. */
            int hours = (e->ritual_prayer_hours == 12) ? 12 : 6;
            int relief = game_prayer_rg_relief(&e->g, (uint8_t)hours);

            snprintf(ap[0], sizeof(ap[0]), "МОЛИТВА: %d Ч", hours);
            snprintf(ap[1], sizeof(ap[1]), "ЖАЖДА: В НОЛЬ (СБРОС)");
            snprintf(ap[2], sizeof(ap[2]), "ЯРОСТЬ: -%d (+1/ПРОМАХ)", relief);
            snprintf(ap[4], sizeof(ap[4]), "ВРЕМЯ: %d Ч", hours);
            snprintf(ap[5], sizeof(ap[5]), "ЦЕНА: 0 РЕКВ.");
            lines[0] = ap[0];
            lines[1] = ap[1];
            lines[2] = ap[2];
            lines[4] = ap[4];
            lines[5] = ap[5];
        }
        fb_frame(e, 8, 22, 224, 176, EMU_COL_GOLD);
        fb_frame(e, 11, 25, 218, 170, EMU_COL_FG_DIM);
        fb_text_center(e, 30, NAMES[idx], EMU_COL_GOLD_BRIGHT, 2);
        fb_rect(e, 20, 48, 200, 1, EMU_COL_FG_DIM);
        for (i = 0; i < 6; i++) {
            uint16_t col = (idx == 0 || idx == 1) ? ((i < 2) ? EMU_COL_WHITE : EMU_COL_GOLD)
                                      : ((i < 4) ? EMU_COL_WHITE : EMU_COL_GOLD);
            fb_text(e, 22, 56 + i * 15, lines[i], col, 1);
        }
        {
            /* T-0097: откат лечения — на карточке и на кнопке.
             * T-0103: у Ремонта и Апотекариона отката нет — время процедуры. */
            uint32_t cd = game_ritual_cooldown_sec(idx);
            uint32_t left = game_ritual_cooldown_left(&e->g, idx, e->epoch);
            if (cd > 0u) {
                snprintf(buf, sizeof(buf), "ОТКАТ: %u МИН", (unsigned)(cd / 60u));
                fb_text(e, 22, 146, buf, EMU_COL_STEEL, 1);
                if (left > 0u) {
                    snprintf(buf, sizeof(buf), "ОТКАТ: %u:%02u", (unsigned)(left / 60u),
                             (unsigned)(left % 60u));
                    fb_text_right(e, 224, 146, buf, EMU_COL_GOLD_BRIGHT, 1);
                }
            } else {
                fb_text(e, 22, 146, "БЕЗ ОТКАТА: ТОЛЬКО ВРЕМЯ", EMU_COL_STEEL, 1);
            }
        }
        if (e->g.marine.rank == WAH_RANK_DEATH_COMPANY && idx >= 2) {
            fb_text_center(e, 164, "ЗАПРЕЩЕНО В РОТЕ СМЕРТИ", EMU_COL_RED_BRIGHT, 1);
        } else if ((e->g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                    e->g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) && idx == 1) {
            fb_text_center(e, 164, "ДРЕДНОУТ: ПЛОТЬ НЕ ЛЕЧИТСЯ", EMU_COL_RED_BRIGHT, 1);
        } else if (e->g.marine.activeActionType == WAH_ACTION_SORTIE ||
                   e->g.marine.activeActionType == WAH_ACTION_PATROL) {
            fb_text_center(e, 164, "БОЕЦ ЗАНЯТ", EMU_COL_RED_BRIGHT, 1);
        } else if (game_ritual_cooldown_left(&e->g, idx, e->epoch) > 0u) {
            fb_text_center(e, 164, "ОТКАТ", EMU_COL_GOLD_BRIGHT, 1);
        }
        fb_text_center(e, 178, (idx == 0 || idx == 1) ? "[A]/[C] +-10  [B] НАЧАТЬ"
                                          : (idx == 3 ? "[A]/[C] 6/12 Ч  [B] НАЧАТЬ"
                                                      : "[B] ПРИМЕНИТЬ"),
                       blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
    render_footer(e, NULL);
        return;
    }

    /* Крупная анимация выбранного/активного ритуала. */
    fb_frame(e, 14, 22, 212, 130, locked ? EMU_COL_FG_DIM : EMU_COL_GOLD);
    draw_fighter_anim(e, 72, 34, 1, 100, preview_kind);
    fb_rect(e, 16, 23, 208, 10, EMU_COL_DARK);
    fb_text_center(e, 24, NAMES[cursor], EMU_COL_GOLD_BRIGHT, 1);
    if (e->g.marine.rank == WAH_RANK_DEATH_COMPANY && preview_kind >= 3) {
        fb_text_center(e, 155, "РОТА СМЕРТИ: РИТУАЛ ЗАПРЕЩЕН", EMU_COL_RED_BRIGHT, 1);
    } else if (e->g.marine.rank == WAH_RANK_DEATH_COMPANY && preview_kind == 2) {
        fb_text_center(e, 155, "РОТА СМЕРТИ: АПОТЕКАРИОН +50%", EMU_COL_GOLD_BRIGHT, 1);
    } else if (locked) {
        char tbuf[32];
        format_remaining(tbuf, sizeof(tbuf), emu_ritual_remaining_ms(e));
        fb_text_center(e, 154, tbuf, EMU_COL_WHITE, 1);
    } else if ((e->g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                e->g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) && preview_kind == 2) {
        fb_text_center(e, 155, "ДРЕДНОУТ: ПЛОТЬ НЕ ЛЕЧИТСЯ", EMU_COL_RED_BRIGHT, 1);
    } else if ((e->g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                e->g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) && preview_kind == 1) {
        fb_text_center(e, 155, "ДРЕДНОУТ: РЕМОНТ БРОНИ ДОСТУПЕН", EMU_COL_GOLD_BRIGHT, 1);
    }

    /* T-0059: свечи-алтарь — только у «МОЛИТВА» (cursor 3 или активный
     * ритуал kind=4); на остальных подразделах скрыты. В карточке рендер
     * выше выходит раньше — свечи её не перекрывают. */
    if (cursor == 3 || act == 4) {
        draw_ritual_candles(e);
    }

    /* 4 подраздела (2×2); при активном ритуале остальные серые/недоступны. */
    for (i = 0; i < 4; i++) {
        int tx = (i % 2 == 0) ? 4 : 122;
        int ty = (i < 2) ? 162 : 181;
        int sel = (i == cursor);
        int dc_banned = (e->g.marine.rank == WAH_RANK_DEATH_COMPANY && i >= 2);
        int disabled = (locked && i != act - 1) || dc_banned;
        uint16_t frame = sel && !dc_banned ? EMU_COL_GOLD_BRIGHT
                             : (disabled ? color_shade(EMU_COL_FG, 25) : EMU_COL_FG_DIM);
        uint16_t col = disabled ? color_shade(EMU_COL_STEEL, 40)
                                : (sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG);
        fb_rect(e, tx, ty, 114, 16, sel ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, tx, ty, 114, 16, frame);
        {
            /* T-0097: остаток отката — прямо на кнопке. */
            uint32_t left = game_ritual_cooldown_left(&e->g, i, e->epoch);
            if (left > 0u) {
                char tb[16];
                snprintf(tb, sizeof(tb), "%u:%02u", (unsigned)(left / 60u),
                         (unsigned)(left % 60u));
                fb_text_center_x(e, tx + 57, ty + 2, TABS[i], color_shade(col, 60));
                fb_text_center_x(e, tx + 57, ty + 9, tb, EMU_COL_GOLD_BRIGHT);
            } else {
                fb_text_center_x(e, tx + 57, ty + 4, TABS[i], col);
            }
        }
    }
    if (in_list) {
        /* T-0079a: краткое описание выбранного ритуала внизу списка. */
        fb_text_center(e, 200, SHORT_LINES[cursor], EMU_COL_STEEL, 1);
        if (locked) {
            render_footer(e, "РИТУАЛ ИДЁТ  ДОЛГО [B] НАЗАД");
        } else {
            render_footer(e, NULL);
        }
    } else {
        render_footer(e, NULL);
    }
}

/* ==== 4/7 ДОСЬЕ ==== */

static void put_line(Emu *e, int *y, const char *text, uint16_t color)
{
    if (*y > 205) {
        return;
    }
    fb_text_max(e, 4, *y, text, color, 1, 38);
    *y += 9;
}

/* T-0118: блок «РЕЛИКВИИ: N» — сводка баффов от носимых реликвий.
 * Возвращает 1, если строки не влезли и листаются [A]/[C]. */
static int render_dossier_relics(Emu *e, int *y)
{
    wah_relic_summary sum;
    int avail;
    int visible;
    int max_start;
    int start;
    int hy;
    int i;
    int used;
    char buf[48];

    wah_relic_summary_build(&e->g.progress, &sum);
    hy = *y;
    snprintf(buf, sizeof(buf), "РЕЛИКВИИ: %u", (unsigned)sum.relic_count);
    put_line(e, y, buf, EMU_COL_GOLD_BRIGHT);
    if (sum.line_count == 0u) {
        put_line(e, y, "РЕЛИКВИЙ НЕТ", EMU_COL_STEEL);
        return 0;
    }
    avail = (205 - *y) / 9;
    visible = avail;
    if (visible > 4) {
        visible = 4;
    }
    if (visible < 1) {
        visible = 1;
    }
    max_start = (int)sum.line_count - visible;
    if (max_start < 0) {
        max_start = 0;
    }
    start = e->dossier_scroll;
    if (start > max_start) {
        start = max_start;
    }
    if (start < 0) {
        start = 0;
    }
    e->dossier_scroll = start;
    used = 0;
    for (i = 0; i < visible && start + i < (int)sum.line_count; i++) {
        put_line(e, y, sum.lines[start + i], EMU_COL_FG);
        used++;
    }
    if (max_start > 0) {
        snprintf(buf, sizeof(buf), "%d-%d/%u", start + 1, start + used,
                 (unsigned)sum.line_count);
        fb_text_right(e, 236, hy, buf, EMU_COL_STEEL, 1);
    }
    return max_start > 0 ? 1 : 0;
}

static void dossier_footer(Emu *e, int scrollable)
{
    (void)scrollable;
    if (e->g.state == ST_LIST) {
        /* T-0130: подэкран Мостика — стандартная подсказка подэкрана
         * («A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД»); [A]/[C] листают сводку. */
        render_footer(e, NULL);
    } else {
        render_footer(e, NULL);
    }
}

static void render_dossier(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    uint8_t br = wah_marine_base_rank(m);
    const wah_weapon *w;
    char buf[128];
    char wrapped[3][EMU_TEXT_MAX];
    int n = 0;
    int i;
    int y = 25;
    int scrollable = 0;
    uint16_t maxhp = wah_max_hp(&e->g.progress, m);
    uint16_t maxar = wah_max_armor(&e->g.progress, m);
    uint32_t cur_xp;
    uint32_t next_xp;

    if (br > WAH_RANK_SANGUINARY_GUARD) {
        br = WAH_RANK_SANGUINARY_GUARD;
    }
    w = wah_combat_weapon(br);
    draw_bg(e, WAH_V3_GEN_BG_COGITATOR);
    render_page_header(e, EMU_PAGE_BRIDGE);
    if (m->rank == WAH_RANK_DEATH_COMPANY) {
        /* T-0079 аудит: Рота Смерти — своё досье, без «золотого доспеха/перьев»
         * Сангвинарной гвардии (base_rank по уровню их подставлял). */
        snprintf(buf, sizeof(buf), "РАНГ: %s   УР. %u/%u", wah_rank_name(m->rank),
                 (unsigned)m->level, (unsigned)WAH_LEVEL_MAX);
        put_line(e, &y, buf, EMU_COL_RED_BRIGHT);
        snprintf(buf, sizeof(buf), "МАКС HP: %u   МАКС AR: %u", (unsigned)maxhp,
                 (unsigned)maxar);
        put_line(e, &y, buf, EMU_COL_FG);
        snprintf(buf, sizeof(buf), "УРОН: %u X%u   НАГРЕВ: %u", (unsigned)w->damage,
                 (unsigned)w->shots, (unsigned)w->heat);
        put_line(e, &y, buf, EMU_COL_FG);
        put_line(e, &y, "ЭКИПИРОВКА:", EMU_COL_STEEL);
        put_line(e, &y, "ЧЁРНЫЙ ДОСПЕХ, АЛЫЙ КРЕСТ", EMU_COL_WHITE);
        put_line(e, &y, "СПОСОБНОСТЬ:", EMU_COL_STEEL);
        put_line(e, &y, "ЧЁРНАЯ ЯРОСТЬ: ВИДИТ ТОЛЬКО ГОРА", EMU_COL_RED_BRIGHT);
        put_line(e, &y, "ПУТЬ В ГВАРДИЮ ЗАКРЫТ", EMU_COL_GOLD);
        scrollable = render_dossier_relics(e, &y);
        dossier_footer(e, scrollable);
        return;
    }
    if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        uint16_t mxhp = wah_max_hp(&e->g.progress, m);
        uint16_t mxar = wah_max_armor(&e->g.progress, m);
        snprintf(buf, sizeof(buf), "РАНГ: %s", wah_rank_name(m->rank));
        put_line(e, &y, buf, EMU_COL_GOLD_BRIGHT);
        snprintf(buf, sizeof(buf), "САРКОФАГ: HP %u / %u  AR %u / %u",
                 (unsigned)m->hp, (unsigned)mxhp,
                 (unsigned)m->armor, (unsigned)mxar);
        put_line(e, &y, buf, EMU_COL_WHITE);
        put_line(e, &y, "HP НЕ ЛЕЧИТСЯ; БРОНЯ ЧИНИТСЯ", EMU_COL_GOLD);
        put_line(e, &y, "ЭКИПИРОВКА:", EMU_COL_STEEL);
        put_line(e, &y, (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO)
                            ? "САРКОФАГ ФУРИОЗО" : "САРКОФАГ БИБЛИАРИЯ", EMU_COL_WHITE);
        put_line(e, &y, "СПОСОБНОСТЬ:", EMU_COL_STEEL);
        if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO) {
            snprintf(buf, sizeof(buf), "ЭВОЛЮЦИЯ: XP %u / %u",
                     (unsigned)m->xp, (unsigned)WAH_DREAD_LIB_XP);
            put_line(e, &y, buf, EMU_COL_GOLD_BRIGHT);
            if (y <= 204) {
                int pct = (int)(m->xp * 100u / WAH_DREAD_LIB_XP);
                if (pct > 100) pct = 100;
                bar(e, 4, y, 232, 5, pct, 100, EMU_COL_FG);
                y += 9;
            }
            put_line(e, &y, "ПРИ XP 1500 — БИБЛИАРИЙ, ПОЛНЫЕ БАРЫ", EMU_COL_FG);
        } else {
            put_line(e, &y, "ВТОРОЙ ШАНС: ПОЛНЫЕ БАРЫ", EMU_COL_FG);
        }
        scrollable = render_dossier_relics(e, &y);
        dossier_footer(e, scrollable);
        return;
    }

    snprintf(buf, sizeof(buf), "РАНГ: %s   УР. %u/%u", wah_rank_name(m->rank),
             (unsigned)m->level, (unsigned)WAH_LEVEL_MAX);
    put_line(e, &y, buf, EMU_COL_GOLD_BRIGHT);
    snprintf(buf, sizeof(buf), "УРОН: %u X%u   НАГРЕВ: %u", (unsigned)w->damage,
             (unsigned)w->shots, (unsigned)w->heat);
    put_line(e, &y, buf, EMU_COL_FG);
    snprintf(buf, sizeof(buf), "ОКНО КРИТА: %u МС", (unsigned)wah_combat_crit_window_ms(&e->g));
    put_line(e, &y, buf, EMU_COL_FG);
    snprintf(buf, sizeof(buf), "ОХЛАЖДЕНИЕ: %u%%/ОБОРОТ",
             (unsigned)wah_combat_cooling_pct(&e->g));
    put_line(e, &y, buf, EMU_COL_FG);
    snprintf(buf, sizeof(buf), "МАКС HP: %u   МАКС AR: %u", (unsigned)maxhp,
             (unsigned)maxar);
    put_line(e, &y, buf, EMU_COL_FG);
    put_line(e, &y, "ЭКИПИРОВКА:", EMU_COL_STEEL);
    emu_wrap_text(wch_ranks[br].equipment, 37, wrapped, 2, &n);
    for (i = 0; i < n; i++) {
        put_line(e, &y, wrapped[i], EMU_COL_WHITE);
    }
    put_line(e, &y, "СПОСОБНОСТЬ:", EMU_COL_STEEL);
    emu_wrap_text(wch_ranks[br].ability, 37, wrapped, 2, &n);
    for (i = 0; i < n; i++) {
        put_line(e, &y, wrapped[i], EMU_COL_WHITE);
    }
    cur_xp = wah_level_xp_for(m->level);
    next_xp = (m->level < WAH_LEVEL_MAX) ? wah_level_xp_for((uint8_t)(m->level + 1u))
                                         : WAH_LEVEL_XP_CAP;
    snprintf(buf, sizeof(buf), "ОПЫТ: %u / %u", (unsigned)m->xp, (unsigned)next_xp);
    put_line(e, &y, buf, EMU_COL_GOLD);
    if (y <= 204) {
        int pct = 0;
        if (next_xp > cur_xp) {
            pct = (int)((m->xp - cur_xp) * 100u / (next_xp - cur_xp));
            if (pct < 0) {
                pct = 0;
            }
            if (pct > 100) {
                pct = 100;
            }
        }
        bar(e, 4, y, 232, 5, pct, 100, EMU_COL_FG);
        y += 9;
    }
    if (br < WAH_RANK_SANGUINARY_GUARD) {
        const wah_content_rank *nr = &wch_ranks[br + 1u];
        snprintf(buf, sizeof(buf), "СЛЕД. РАНГ: %s (УР. %u)", nr->name,
                 (unsigned)nr->level_min);
        put_line(e, &y, buf, EMU_COL_GOLD_BRIGHT);
        snprintf(buf, sizeof(buf), "НУЖНО: %u XP", (unsigned)nr->xp_min);
        put_line(e, &y, buf, EMU_COL_STEEL);
        if (br == (uint8_t)(WAH_RANK_SANGUINARY_GUARD - 1u)) {
            int ok = wah_progression_guard_eligible(&e->g);
            int open = wah_progression_guard_path_open(&e->g);
            put_line(e, &y, "САНГВ. ГВАРДИЯ: БЕЗ СРЫВА,", EMU_COL_GOLD);
            put_line(e, &y, "2 РЕЛИКВИИ IV + ПЕРО ПРИМАРХА", EMU_COL_GOLD);
            if (ok) {
                put_line(e, &y, "УСЛОВИЯ ВЫПОЛНЕНЫ", EMU_COL_FG);
            } else if (!open) {
                put_line(e, &y, "ПУТЬ ЗАКРЫТ (БЫЛ СРЫВ)", EMU_COL_RED_BRIGHT);
            } else {
                snprintf(buf, sizeof(buf), "НЕ ВЫПОЛНЕНО: ТИР IV %u/2",
                         (unsigned)wah_relic_count_tier(&e->g.progress, 4u));
                put_line(e, &y, buf, EMU_COL_GOLD_BRIGHT);
            }
        } else {
            emu_wrap_text(nr->summary, 37, wrapped, 2, &n);
            for (i = 0; i < n; i++) {
                put_line(e, &y, wrapped[i], EMU_COL_STEEL);
            }
        }
    } else {
        put_line(e, &y, "ВЫСШАЯ СТУПЕНЬ ДОСТИГНУТА", EMU_COL_FG);
    }

    scrollable = render_dossier_relics(e, &y);
    dossier_footer(e, scrollable);
}

/* ==== 5/7 РЕЛИКВАРИЙ ==== */

static void render_reliquary(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    int i;
    int total = (int)wah_relic_count(&e->g.progress);
    int open_tiers = (int)wah_progression_relic_tier_open_level(e->g.marine.level);
    char buf[64];
    static const char *const ROMAN[4] = { "I", "II", "III", "IV" };
    int idx = e->relic_tab * 10 + e->relic_cursor;
    const wah_content_relic *rec = &wch_relics[idx];

    draw_bg(e, WAH_V3_GEN_BG_COGITATOR);
    render_page_header(e, EMU_PAGE_RELIQUARY);
    snprintf(buf, sizeof(buf), "РЕЛИКВАРИЙ %d/40", total);
    fb_text(e, 4, 22, buf, EMU_COL_GOLD_BRIGHT, 1);
    snprintf(buf, sizeof(buf), "ТИР %s: %u/10", ROMAN[e->relic_tab],
             (unsigned)wah_relic_count_tier(&e->g.progress, (uint8_t)(e->relic_tab + 1)));
    fb_text_right(e, 236, 22, buf, EMU_COL_STEEL, 1);

    for (i = 0; i < 4; i++) {
        int x = 4 + i * 58;
        int avail = (i + 1 <= open_tiers);
        uint16_t col = (i == e->relic_tab) ? EMU_COL_GOLD_BRIGHT
                                           : (avail ? EMU_COL_FG : color_shade(EMU_COL_FG, 40));
        fb_rect(e, x, 32, 54, 13, (i == e->relic_tab) ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, x, 32, 54, 13, (i == e->relic_tab) ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
        snprintf(buf, sizeof(buf), "ТИР %s", ROMAN[i]);
        fb_text(e, x + 12, 35, buf, col, 1);
    }

    for (i = 0; i < 10; i++) {
        int col = i % 5;
        int row = i / 5;
        int x = 15 + col * 42;
        int y = 52 + row * 46;
        int unlocked = wah_relic_has(&e->g.progress, (uint8_t)(e->relic_tab * 10 + i));
        int selected = (i == e->relic_cursor);
        uint16_t frame_c = selected ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM;
        fb_rect(e, x, y, 40, 42, EMU_COL_DARK);
        fb_frame(e, x, y, 40, 42, frame_c);
        if (selected) {
            fb_frame(e, x + 1, y + 1, 38, 40, EMU_COL_GOLD);
        }
        if (unlocked) {
            draw_icon(e, IC_RELIC, x + 12, y + 6, 100);
        } else {
            draw_icon(e, IC_LOCK, x + 12, y + 6, 45);
        }
        snprintf(buf, sizeof(buf), "%d", e->relic_tab * 10 + i + 1);
        fb_text_center_x(e, x + 20, y + 28, buf, unlocked ? EMU_COL_FG : color_shade(EMU_COL_FG, 45));
    }

    fb_rect(e, 4, 148, 232, 58, EMU_COL_DARK);
    fb_frame(e, 4, 148, 232, 58, EMU_COL_FG_DIM);
    if (wah_relic_has(&e->g.progress, (uint8_t)idx)) {
        char wrapped[4][EMU_TEXT_MAX];
        int n = 0;
        fb_text(e, 8, 152, rec->name, EMU_COL_GOLD_BRIGHT, 1);
        emu_wrap_text(rec->effect, 37, wrapped, 4, &n);
        for (i = 0; i < n && i < 4; i++) {
            fb_text(e, 8, 163 + i * 9, wrapped[i], EMU_COL_WHITE, 1);
        }
    } else {
        fb_text(e, 8, 152, "НЕ ОТКРЫТО", EMU_COL_GOLD, 1);
        snprintf(buf, sizeof(buf), "РЕЛИКВИЯ #%d, ТИР %s", idx + 1, ROMAN[e->relic_tab]);
        fb_text(e, 8, 164, buf, EMU_COL_STEEL, 1);
        fb_text(e, 8, 176, "ИЩИТЕ В ВЫЛАЗКАХ И ПАТРУЛЯХ", EMU_COL_STEEL, 1);
    }
    (void)in_list;
    render_footer(e, NULL);
}

/* ==== 6/7 ХРОНИКА ==== */

static const char *death_cause_text(uint8_t cause)
{
    switch (cause) {
    case WAH_DEATH_BLACK_RAGE:
        return "ЧЁРНАЯ ЯРОСТЬ";
    case WAH_DEATH_DEATH_COMPANY:
        return "РОТА СМЕРТИ";
    case WAH_DEATH_SORTIE:
        return "ВЫЛАЗКА";
    case WAH_DEATH_PATROL:
        return "ПАТРУЛЬ";
    case WAH_DEATH_DREAD:
        return "ДРЕДНОУТ";
    default:
        return "?";
    }
}

static void format_chronicle(const wah_chronicle_entry *en, char *out, size_t cap)
{
    switch (en->kind) {
    case WAH_CHRON_MISSION:
        snprintf(out, cap, "ВЫЛАЗКА: +%d ФРАГОВ", (int)en->a);
        break;
    case WAH_CHRON_PATROL:
        snprintf(out, cap, "ПАТРУЛЬ: %d ФРАГОВ", (int)en->a);
        break;
    case WAH_CHRON_PROMOTION:
        snprintf(out, cap, "ПОВЫШЕНИЕ: %s (УР. %d)", wah_rank_name((uint8_t)en->a),
                 (int)en->b);
        break;
    case WAH_CHRON_DEATH_COMPANY:
        snprintf(out, cap, "РОТА СМЕРТИ");
        break;
    case WAH_CHRON_DEATH:
        snprintf(out, cap, "ГИБЕЛЬ: %s (%s)", wah_rank_name((uint8_t)en->a),
                 death_cause_text((uint8_t)en->b));
        break;
    case WAH_CHRON_DREAD:
        snprintf(out, cap, "ДРЕДНОУТ: %s", wah_rank_name((uint8_t)en->a));
        break;
    case WAH_CHRON_RELIC:
        if (en->a >= 0 && en->a < (int)WCH_RELICS_COUNT) {
            snprintf(out, cap, "РЕЛИКВИЯ: %s", wch_relics[(int)en->a].name);
        } else {
            snprintf(out, cap, "РЕЛИКВИЯ #%d", (int)en->a + 1);
        }
        break;
    case WAH_CHRON_RITUAL:
        snprintf(out, cap, "РИТУАЛ #%d (+%d)", (int)en->a, (int)en->b);
        break;
    case WAH_CHRON_EVAC:
        snprintf(out, cap, "ЭВАКУАЦИЯ: %d ФРАГОВ, %d XP", (int)en->a, (int)en->b);
        break;
    case WAH_CHRON_ORDER:
        snprintf(out, cap, "ПРИКАЗ ДНЯ ВЫПОЛНЕН");
        break;
    case WAH_CHRON_NEW_RECRUIT:
        snprintf(out, cap, "НОВЫЙ РЕКРУТ");
        break;
    default:
        snprintf(out, cap, "СОБЫТИЕ %u", (unsigned)en->kind);
        break;
    }
}

static void render_chronicle(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    static const char *const TABS[3] = { "ЛОГ", "МЕМОРИАЛ", "ДОСТИЖЕНИЯ" };
    int i;

    draw_bg(e, WAH_V3_GEN_BG_COGITATOR);
    render_page_header(e, EMU_PAGE_CHRONICLE);
    for (i = 0; i < 3; i++) {
        int x = 4 + i * 78;
        uint16_t col = (i == e->chron_tab) ? EMU_COL_GOLD_BRIGHT : color_shade(EMU_COL_FG, 65);
        fb_rect(e, x, 22, 74, 13, (i == e->chron_tab) ? EMU_COL_PANEL : EMU_COL_DARK);
        fb_frame(e, x, 22, 74, 13, (i == e->chron_tab) ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
        fb_text(e, x + 4, 25, TABS[i], col, 1);
    }

    if (e->chron_tab == 0) {
        char lines[24][64];
        int count = (int)e->g.chronicleCount;
        int line_n = 0;
        int visible = 14;
        int start;
        int guard = 0;
        for (i = count - 1; i >= 0 && line_n < 24; i--) {
            uint16_t idx = (uint16_t)((e->g.chronicleHead + (uint16_t)i) %
                                      (uint16_t)WAH_CHRONICLE_MAX);
            format_chronicle(&e->g.chronicle[idx], lines[line_n], sizeof(lines[line_n]));
            line_n++;
        }
        if (line_n == 0) {
            fb_text_center(e, 90, "ХРОНИКА ПУСТА", EMU_COL_STEEL, 1);
        } else {
            int max_start = line_n > visible ? line_n - visible : 0;
            start = e->chron_scroll;
            if (start > max_start) {
                start = max_start;
            }
            if (start < 0) {
                start = 0;
            }
            for (i = start; i < line_n && guard < visible; i++, guard++) {
                int y = 42 + guard * 11;
                uint8_t kind = 0;
                int k = count - 1 - i;
                if (k >= 0) {
                    uint16_t idx = (uint16_t)((e->g.chronicleHead + (uint16_t)k) %
                                              (uint16_t)WAH_CHRONICLE_MAX);
                    kind = e->g.chronicle[idx].kind;
                }
                fb_text_max(e, 4, y, lines[i],
                            (kind == WAH_CHRON_DEATH) ? EMU_COL_RED_BRIGHT
                            : (kind == WAH_CHRON_PROMOTION || kind == WAH_CHRON_RELIC)
                                ? EMU_COL_GOLD_BRIGHT
                                : EMU_COL_FG, 1, 38);
            }
        }
        fb_text_center(e, 195, "ЛОГ СОБЫТИЙ", color_shade(EMU_COL_FG, 65), 1);
    } else if (e->chron_tab == 1) {
        int count = (int)e->g.memorialCount;
        int visible = 6;
        int start;
        int cursor = e->memorial_cursor;
        if (count <= 0) {
            fb_text_center(e, 90, "ПОТЕРЬ НЕТ", EMU_COL_STEEL, 1);
        } else {
            if (cursor < 0 || cursor >= count) {
                cursor = count - 1;
            }
            start = cursor - 2;
            if (start < 0) {
                start = 0;
            }
            if (start > count - visible) {
                start = count - visible;
            }
            if (start < 0) {
                start = 0;
            }
            for (i = start; i < count && i < start + visible; i++) {
                const wah_memorial_entry *me = &e->g.memorial[i];
                int y = 42 + (i - start) * 26;
                int sel = (i == cursor);
                char buf[80];
                fb_rect(e, 4, y, 232, 23, sel ? EMU_COL_PANEL : EMU_COL_DARK);
                fb_frame(e, 4, y, 232, 23, sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
                fb_text_max(e, 8, y + 4, me->name, EMU_COL_WHITE, 1, 20);
                fb_text_right(e, 232, y + 4, wah_rank_name(me->rank), EMU_COL_GOLD, 1);
                snprintf(buf, sizeof(buf), "ФРАГИ: %u  ПРИЧИНА: %s", (unsigned)me->kills,
                         death_cause_text(me->cause));
                fb_text_max(e, 8, y + 13, buf, EMU_COL_STEEL, 1, 36);
            }
        }
        {
            char buf[32];
            snprintf(buf, sizeof(buf), "ПАВШИХ: %d", count);
            fb_text_center(e, 195, buf, color_shade(EMU_COL_FG, 70), 1);
        }
    } else {
        int unlocked_n = 0;
        for (i = 0; i < (int)WCH_ACHIEVEMENTS_COUNT && i < 12; i++) {
            int y = 42 + i * 12;
            int un = wah_achievement_has(&e->g.progress, (uint8_t)i);
            if (un) {
                unlocked_n++;
            }
            fb_rect(e, 5, y + 2, 7, 7, un ? EMU_COL_FG : EMU_COL_DARK);
            fb_frame(e, 5, y + 2, 7, 7, un ? EMU_COL_FG : EMU_COL_FG_DIM);
            fb_text_max(e, 17, y + 1, wch_achievements[i].name,
                        un ? EMU_COL_WHITE : color_shade(EMU_COL_STEEL, 70), 1, 30);
            fb_text_right(e, 236, y + 1, un ? "[+]" : "[ ]",
                          un ? EMU_COL_FG : color_shade(EMU_COL_FG, 45), 1);
        }
        {
            char buf[32];
            snprintf(buf, sizeof(buf), "ОТКРЫТО: %d/12", unlocked_n);
            fb_text_center(e, 195, buf, color_shade(EMU_COL_FG, 70), 1);
        }
    }
    (void)in_list;
    render_footer(e, NULL);
}

/* ==== 7/7 КОГИТАТОР ==== */

static void render_cogitator(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    static const int ICONS[4] = { IC_STAR, IC_FLAME, IC_CLOCK, IC_LOCK };
    static const int BRIGHT[4] = { 100, 75, 50, 25 };
    char value[4][40];
    char sub[4][64];
    int i;

    draw_bg(e, WAH_V3_GEN_BG_COGITATOR);
    render_page_header(e, EMU_PAGE_COGITATOR);
    snprintf(value[0], sizeof(value[0]), "ЯРКОСТЬ: %d%%", BRIGHT[e->brightness_idx % 4]);
    snprintf(sub[0], sizeof(sub[0]), "ПОДСВЕТКА ЭКРАНА");
    snprintf(value[1], sizeof(value[1]), "ЗВУК: %s", e->sound_on ? "ВКЛ" : "ВЫКЛ");
    snprintf(sub[1], sizeof(sub[1]), "СИНТЕЗ КВАДРАТНЫХ ВОЛН");
    snprintf(value[2], sizeof(value[2]), "УСКОРЕНИЕ: %s",
             (game_time_scale(&e->g) == 5u) ? "X5" : "X1");
    snprintf(sub[2], sizeof(sub[2]), "XP X5 · ЛЕЧЕНИЯ И ПАТРУЛИ /5");
    if (e->cog_confirm) {
        snprintf(value[3], sizeof(value[3]), "СБРОС: [B] ПОДТВЕРДИТЬ");
    } else {
        snprintf(value[3], sizeof(value[3]), "СБРОС");
    }
    snprintf(sub[3], sizeof(sub[3]), "НОВЫЙ СКАУТ, ПРОГРЕСС ОБНУЛЯЕТСЯ");

    for (i = 0; i < 4; i++) {
        int y = 30 + i * 42;
        uint16_t col = EMU_COL_FG;
        if (in_list && i == e->cog_cursor) {
            fb_rect(e, 4, y, 232, 36, EMU_COL_PANEL);
            fb_frame(e, 4, y, 232, 36, EMU_COL_GOLD_BRIGHT);
            col = EMU_COL_GOLD_BRIGHT;
        } else {
            fb_rect(e, 4, y, 232, 36, EMU_COL_DARK);
            fb_frame(e, 4, y, 232, 36, EMU_COL_FG_DIM);
        }
        draw_icon(e, ICONS[i], 10, y + 10, 100);
        fb_text(e, 32, y + 5, value[i], col, 1);
        fb_text(e, 32, y + 19, sub[i], EMU_COL_STEEL, 1);
    }
    if (game_time_scale(&e->g) == 5u) {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_right(e, 236, 6, "[X5]", phase ? EMU_COL_GOLD : EMU_COL_GOLD_BRIGHT, 1);
    }
    render_footer(e, NULL);
}

/* ==== Приказ дня ==== */

static void render_order(Emu *e)
{
    const wah_content_day_order *ord;
    char text[EMU_TEXT_MAX * 2];
    char wrapped[6][EMU_TEXT_MAX];
    int n = 0;
    int i;
    int prog;
    char buf[80];

    if (e->g.progress.dailyQuestType >= WCH_DAY_ORDERS_COUNT) {
        e->g.progress.dailyQuestType = 0;
    }
    ord = &wch_day_orders[e->g.progress.dailyQuestType];
    fb_clear(e, EMU_COL_BG);
    fb_frame(e, 4, 4, 232, 230, EMU_COL_GOLD);
    fb_frame(e, 7, 7, 226, 224, EMU_COL_FG_DIM);
    draw_icon(e, IC_ORDER, 10, 10, 100);
    fb_text_center(e, 12, "ПРИКАЗ ДНЯ", EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 20, 30, 200, 1, EMU_COL_FG_DIM);
    fb_text_center(e, 38, ord->title, EMU_COL_WHITE, 1);
    if (ord->text_count > 0u) {
        snprintf(text, sizeof(text), "%s%s%s", ord->text[0],
                 (ord->text_count > 1u && ord->text[1] != NULL) ? " " : "",
                 (ord->text_count > 1u && ord->text[1] != NULL) ? ord->text[1] : "");
        emu_wrap_text(text, 34, wrapped, 6, &n);
        for (i = 0; i < n; i++) {
            fb_text_center(e, 54 + i * 11, wrapped[i], EMU_COL_STEEL, 1);
        }
    }
    prog = (int)e->g.progress.dailyQuestProgress;
    snprintf(buf, sizeof(buf), "ПРОГРЕСС: %d%%", prog);
    fb_text_center(e, 126, buf, EMU_COL_FG, 1);
    bar(e, 50, 138, 140, 8, prog, 100, EMU_COL_FG);
    fb_text_center(e, 154, "НАГРАДА: +40 XP  +15 РЕКВИЗИЦИЯ", EMU_COL_GOLD_BRIGHT, 1);
    if (e->g.progress.dailyQuestClaimed) {
        fb_text_center(e, 174, "УЖЕ СДАН", EMU_COL_STEEL, 1);
    } else if (prog > 0) {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 174, "ГОТОВ К СДАЧЕ - [B]", phase ? EMU_COL_FG : EMU_COL_FG_DIM,
                       1);
    } else {
        fb_text_center(e, 174, "ЕЩЁ НЕ ВЫПОЛНЕН", EMU_COL_STEEL, 1);
    }
    fb_text_center(e, 214, "[B] СДАТЬ / ЗАКРЫТЬ  ДОЛГО [B] НАЗАД",
                   color_shade(EMU_COL_FG, 70), 1);
}

/* ==== Радар ==== */

static int blip_radius(const wah_radar *r, uint8_t ring)
{
    int rings = (int)r->rings;
    double outer = 78.0;
    double inner = 14.0;
    double pos = (double)ring;

    if (rings < 2) {
        return 24;
    }
    if (pos <= (double)(rings - 1)) {
        return (int)(outer + (inner - outer) * pos / (double)(rings - 1) + 0.5);
    }
    return 14;
}

/* v3.3: дробная позиция ring + micro/4 (микро-шаг 1/4 кольца к центру). */

/* T-0079c: плавная позиция блипа — интерполяция между микро-шагами (1/4 кольца).
 * T-0133: формула переехала в ядро (wah_radar_blip_pos), чтобы трассер выстрела
 * и рендер брали одну и ту же точку. */
static double blip_smooth_pos(const wah_game *g, const wah_blip *b)
{
    return wah_radar_blip_pos(g, b);
}

static double blip_radius_pos(const wah_radar *r, double pos)
{
    int rings = (int)r->rings;
    double outer = 78.0;
    double inner = 14.0;
    double last;

    if (rings < 2) {
        return 24.0 - pos * 8.0;
    }
    last = (double)(rings - 1);
    if (pos <= last) {
        return outer + (inner - outer) * (pos / last);
    }
    return inner * (1.0 - (pos - last));
}

static int blip_base_radius(uint8_t kind)
{
    switch (kind) {
    case WAH_BLIP_SWARM:
        return 4;
    case WAH_BLIP_JUMPER:
        return 2;
    case WAH_BLIP_PATRIARCH:
        return 7;
    case WAH_BLIP_SINGLE:
    case WAH_BLIP_SHOOTER:
    default:
        return 3;
    }
}

static void render_radar(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    const wah_radar *r = &e->g.radar;
    int cx = EMU_RADAR_CX;
    int cy = EMU_RADAR_CY;
    int i;
    int crit_ready = 0;
    int visible = 0;
    uint16_t maxhp = wah_max_hp(&e->g.progress, m);
    uint16_t maxar = wah_max_armor(&e->g.progress, m);
    char buf[80];
    uint32_t remain;
    uint32_t crit_window = wah_combat_crit_window_ms(&e->g);
    int boss_idx = -1;

    draw_bg(e, WAH_V3_GEN_BG_RADAR);
    /* Круг 176x176 (R=88) полностью открыт; HUD — только вне окружности. */
    fb_circle(e, cx, cy, EMU_RADAR_R, EMU_COL_FG_DIM);
    fb_circle(e, cx, cy, EMU_RADAR_R - 2, color_shade(EMU_COL_FG, 45));
    for (i = 0; i < (int)r->rings; i++) {
        fb_circle(e, cx, cy, blip_radius(r, (uint8_t)i),
                  (i == 0) ? color_shade(EMU_COL_FG, 60) : color_shade(EMU_COL_FG, 32));
    }
    /* засечки на внешнем кольце */
    for (i = 0; i < 12; i++) {
        double a = (double)i * 30.0 * PI_D / 180.0;
        int x0 = cx + (int)(sin(a) * 84.0);
        int y0 = cy - (int)(cos(a) * 84.0);
        int x1 = cx + (int)(sin(a) * 87.0);
        int y1 = cy - (int)(cos(a) * 87.0);
        fb_line(e, x0, y0, x1, y1, color_shade(EMU_COL_FG, 50));
    }

    /* луч (v3.3: оборот x2 = 5.0 с базово; T-0104: сектор ±15° → T-0111: ±22°) */
    {
        double a = (double)(r->beam_angle % 360u) * PI_D / 180.0;
        int ex = cx + (int)(sin(a) * 83.0);
        int ey = cy - (int)(cos(a) * 83.0);
        int bdeg = (int)(r->beam_angle % 360u);
        double alo = (double)((bdeg + 360 - (int)WAH_BEAM_SECTOR_HALF_DEG) % 360) * PI_D / 180.0;
        double ahi = (double)((bdeg + (int)WAH_BEAM_SECTOR_HALF_DEG) % 360) * PI_D / 180.0;
        fb_line(e, cx, cy, cx + (int)(sin(alo) * 83.0), cy - (int)(cos(alo) * 83.0),
                color_shade(EMU_COL_FG, 45));
        fb_line(e, cx, cy, cx + (int)(sin(ahi) * 83.0), cy - (int)(cos(ahi) * 83.0),
                color_shade(EMU_COL_FG, 45));
        fb_line(e, cx, cy, ex, ey, EMU_COL_FG);
    }

    if (r->auspex_ms > 0u) {
        fb_circle(e, cx, cy, 85, EMU_COL_BLUE);
        fb_circle(e, cx, cy, 82, color_shade(EMU_COL_BLUE, 70));
    }

    /* T-0124: круги-индикаторы состояния вокруг целей отменены; остаётся только
     * затухание (цвет блипа: яркая/тусклая/еле видно). T-0134: крестик — только
     * на цели в секторе луча (исключение T-0129 для ring 1 отменено). */
    {
        int aim = wah_combat_aim_target(&e->g);
        for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
            const wah_blip *b = &r->blips[i];
            int state;
            double radius;
            double pos;
            double ang;
            int bx;
            int by;
            int pulse;
            int br;
            uint16_t col;
            int crit_now;

            if (!b->active || b->venting) {
                continue;
            }
            if (b->kind == WAH_BLIP_PATRIARCH) {
                boss_idx = i;
            }
            /* T-0111: состояние — яркое (2, 100%), тусклое (1, 50%),
             * «еле видно» (0, попасть нельзя: рисуется еле-еле). */
            state = (int)wah_radar_blip_state(r, b);
            if (state >= 2) {
                col = EMU_COL_PURPLE; /* T-0098: вплотную — яркий, без затухания */
                visible = 1;
            } else if (state == 1) {
                col = color_shade(EMU_COL_PURPLE, 60);
                visible = 1;
            } else {
                col = color_shade(EMU_COL_PURPLE, 22);
            }
            if (b->lit && b->lit_age_ms < crit_window) {
                crit_ready = 1;
            }
            pos = blip_smooth_pos(&e->g, b);
            radius = blip_radius_pos(r, pos);
            if (radius < 0.0) {
                radius = 0.0;
            }
            ang = (double)(b->angle % 360u) * PI_D / 180.0;
            bx = cx + (int)(sin(ang) * radius + 0.5);
            by = cy - (int)(cos(ang) * radius + 0.5);
            pulse = ((int)(e->now_ms / 180.0)) & 1;
            br = blip_base_radius(b->kind);
            if (b->kind == WAH_BLIP_SWARM && pulse) {
                br++;
            }
            /* v3.3: только фиолетовые круги (#9B30FF -> #1A052E -> #000000) */
            fb_fill_circle(e, bx, by, br, col);
            if (b->kind == WAH_BLIP_SHOOTER) {
                fb_circle(e, bx, by, br + 1, color_shade(col, 80));
            } else if (b->kind == WAH_BLIP_PATRIARCH) {
                fb_circle(e, bx, by, br + 2, color_shade(col, 75));
                fb_circle(e, bx, by, br + 3, color_shade(EMU_COL_PURPLE, 55));
            }
            /* T-0124/T-0134: круги-индикаторы состояния вокруг целей отменены;
             * остаётся только затухание (цвет блипа: яркая/тусклая/еле видно).
             * T-0134 (доп. владельца 24.12): мили-цели (ring 1 и ближе,
             * point_blank — малое кольцо rings-1) — КРАСНЫЙ КРУГ вокруг блипа («подошли вплотную»),
             * не крестик; урон им наносится авто-мили без патронов и нагрева.
             * Крестик — только на цели в луче ВНЕ мили-зоны. */
            if (wah_radar_blip_point_blank(r, b)) {
                fb_circle(e, bx, by, br + 4, EMU_COL_RED_BRIGHT);
            }
            /* T-0124/T-0134: крестик-прицел на выбранной цели (перекрестие, без
             * кругов): белый; в окне крита (T-0098) — золотой. */
            if (i == aim) {
                uint16_t ccol;
                int t0;
                int t1;

                crit_now = (b->lit && b->lit_age_ms < crit_window) ? 1 : 0;
                ccol = crit_now ? EMU_COL_GOLD_BRIGHT : EMU_COL_WHITE;
                /* T-0124: штрихи 3 px на br+2..br+5 — крестик цели на внешнем
                 * кольце (R=78) не залезает на обод радара (R=88). */
                t0 = br + 2;
                t1 = br + 5;
                fb_line(e, bx - t1, by, bx - t0, by, ccol);
                fb_line(e, bx + t0, by, bx + t1, by, ccol);
                fb_line(e, bx, by - t1, bx, by - t0, ccol);
                fb_line(e, bx, by + t0, bx, by + t1, ccol);
            }
        }
    }

    /* T-0133: трассер выстрела — как выстрел в миссиях: короткая светящаяся
     * трасса летит от центра к цели за WAH_RADAR_TRACER_MS (белая → золотая →
     * гаснет), заканчивается чуть не доходя до цели, чтобы не перекрывать
     * крестик-прицел; рисуется до центрального маркера и HUD. */
    if (r->shot_flash_ms > 0u) {
        double a = (double)(r->shot_angle % 360u) * PI_D / 180.0;
        double rad = blip_radius_pos(r, (double)r->shot_pos_milli / 1000.0);
        int left = (int)r->shot_flash_ms;
        int total = (int)WAH_RADAR_TRACER_MS;
        double progress;
        double head;
        double tail;
        int hx;
        int hy;
        int sx;
        int sy;
        uint16_t tc;
        int br_px;

        if (total < 1) {
            total = 1;
        }
        if (rad < 12.0) {
            rad = 12.0;
        }
        progress = (double)(total - left) / (double)total;
        if (progress < 0.0) {
            progress = 0.0;
        }
        if (progress > 1.0) {
            progress = 1.0;
        }
        head = 8.0 + (rad * 0.85 - 8.0) * progress;
        tail = head - 26.0;
        if (tail < 8.0) {
            tail = 8.0;
        }
        hx = cx + (int)(sin(a) * head + 0.5);
        hy = cy - (int)(cos(a) * head + 0.5);
        sx = cx + (int)(sin(a) * tail + 0.5);
        sy = cy - (int)(cos(a) * tail + 0.5);
        if (left * 4 > total * 3) {
            tc = EMU_COL_WHITE;
            br_px = 3;
        } else if (left * 4 > total * 2) {
            tc = EMU_COL_GOLD_BRIGHT;
            br_px = 2;
        } else if (left * 4 > total) {
            tc = color_shade(EMU_COL_GOLD_BRIGHT, 70);
            br_px = 2;
        } else {
            tc = color_shade(EMU_COL_GOLD_BRIGHT, 45);
            br_px = 1;
        }
        fb_line(e, sx, sy, hx, hy, tc);
        fb_fill_circle(e, hx, hy, br_px, tc);
    }

    /* T-0079a: крестики убитых — 2.5 с на месте цели, до 8 штук. */
    for (i = 0; i < 8; i++) {
        if (e->mark_until_ms[i] != 0u && (uint32_t)e->now_ms < e->mark_until_ms[i]) {
            int mx = e->mark_x[i];
            int my = e->mark_y[i];
            fb_line(e, mx - 3, my - 3, mx + 3, my + 3, EMU_COL_RED_BRIGHT);
            fb_line(e, mx - 3, my + 3, mx + 3, my - 3, EMU_COL_RED_BRIGHT);
        }
    }

    /* центральный маркер */
    fb_circle(e, cx, cy, 5, EMU_COL_FG_DIM);
    fb_line(e, cx - 7, cy, cx + 7, cy, EMU_COL_FG);
    fb_line(e, cx, cy - 7, cx, cy + 7, EMU_COL_FG);
    fb_fill_circle(e, cx, cy, 2, EMU_COL_WHITE);
    /* T-0098: укусили — вспышка игрока (красный/белый, ~200 мс) по центру. */
    if (r->hit_flash_ms > 0u) {
        uint16_t fc = (r->hit_flash_ms > WAH_HIT_FLASH_MS / 2u) ? EMU_COL_WHITE
                                                                : EMU_COL_RED_BRIGHT;
        fb_fill_circle(e, cx, cy, 9, fc);
        fb_circle(e, cx, cy, 12, EMU_COL_RED_BRIGHT);
        fb_circle(e, cx, cy, 14, color_shade(EMU_COL_RED_BRIGHT, 55));
        fb_line(e, cx - 7, cy, cx + 7, cy, EMU_COL_BG);
        fb_line(e, cx, cy - 7, cx, cy + 7, EMU_COL_BG);
        fb_fill_circle(e, cx, cy, 2, (fc == EMU_COL_WHITE) ? EMU_COL_RED_BRIGHT
                                                            : EMU_COL_WHITE);
    }

    /* T-0096: HUD вокруг круга радара — четыре угловых блока у дуги (вне секторов),
     * без сплошных инфополос: ЗДОР верх-лево, БРОНЯ верх-право, ЖАР низ-лево,
     * умение низ-право; таймер и статус — по центру над кругом. */
    /* Верх-лево: ЗДОР. */
    fb_rect(e, 1, 2, 76, 21, EMU_COL_BG);
    fb_frame(e, 1, 2, 76, 21, color_shade(EMU_COL_FG, 35));
    draw_icon_half(e, IC_HEART, 4, 4, 100);
    snprintf(buf, sizeof(buf), "%s %u", EMU_SCALE_HP, (unsigned)m->hp);
    fb_text(e, 14, 5, buf, EMU_COL_FG, 1);
    bar(e, 3, 14, 72, 6, (int)m->hp, (int)maxhp, EMU_COL_FG);
    /* T-0098: вспышка HUD — рамка и полоса ЗДОР красный/белый ~200 мс. */
    if (r->hit_flash_ms > 0u) {
        uint16_t hc = (r->hit_flash_ms > WAH_HIT_FLASH_MS / 2u) ? EMU_COL_WHITE
                                                                : EMU_COL_RED_BRIGHT;
        fb_frame(e, 1, 2, 76, 21, hc);
        fb_frame(e, 2, 3, 74, 19, color_shade(hc, 70));
        bar(e, 3, 14, 72, 6, (int)m->hp, (int)maxhp, hc);
    }

    /* Верх-право: БРОНЯ. */
    fb_rect(e, 163, 2, 76, 21, EMU_COL_BG);
    fb_frame(e, 163, 2, 76, 21, color_shade(EMU_COL_BLUE, 60));
    bar(e, 165, 14, 72, 6, (int)m->armor, (int)maxar, EMU_COL_BLUE);
    snprintf(buf, sizeof(buf), "%s %u", EMU_SCALE_AR, (unsigned)m->armor);
    fb_text_right(e, 222, 5, buf, EMU_COL_BLUE, 1);
    draw_icon_half(e, IC_SHIELD, 225, 4, 100);

    /* Таймер — по центру над кругом (маленькая плашка, не полоса). */
    remain = (r->duration_ms > r->elapsed_ms) ? (r->duration_ms - r->elapsed_ms) : 0u;
    snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(remain / 60000u),
             (unsigned)((remain / 1000u) % 60u));
    {
        int tw = emu_utf8_chars(buf) * 6 + 6;
        fb_rect(e, (EMU_W - tw) / 2, 2, tw, 11, EMU_COL_BG);
    }
    fb_text_center(e, 4, buf, EMU_COL_WHITE, 1);

    /* Статус выстрела/окна — по центру над кругом; при клине — «КЛИН! [A]». */
    {
        const char *st = "ПОИСК ЦЕЛИ";
        uint16_t sc = color_shade(EMU_COL_FG, 65);
        int blink = ((int)(e->now_ms / 220.0)) & 1;
        if (r->jammed) {
            st = "КЛИН! [A]";
            sc = blink ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT;
        } else if (wah_combat_radar_reloading(&e->g)) {
            st = "ПЕРЕЗАРЯДКА";
            sc = blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_RED_BRIGHT;
        } else if (r->parry_active) {
            st = "ПАРИРОВАТЬ! [B]";
            sc = blink ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT;
        } else if (crit_ready) {
            st = "КРИТ! [B]";
            sc = blink ? EMU_COL_WHITE : EMU_COL_GOLD_BRIGHT;
        } else if (visible) {
            st = "ЦЕЛЬ ВИДНА";
            sc = EMU_COL_FG;
        }
        {
            int sw = emu_utf8_chars(st) * 6 + 6;
            fb_rect(e, (EMU_W - sw) / 2, 24, sw, 10, EMU_COL_BG);
        }
        fb_text_center(e, 25, st, sc, 1);
    }

    /* ===== Нижняя инфополоса управления (y 211..239), строго вне круга ===== */
    if (r->c_down) {
        int phase = ((int)(e->now_ms / 200.0)) & 1;
        fb_text_center(e, 212, "ЭВАКУАЦИЯ...", phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_RED_BRIGHT, 1);
        bar(e, 50, 227, 140, 7, (int)r->c_hold_ms, (int)WAH_EVAC_HOLD_MS, EMU_COL_GOLD_BRIGHT);
    } else if (e->flash_until_ms > e->now_ms && e->flash_text[0] != '\0' &&
               !(e->radar_msg_until_ms > e->now_ms && e->radar_msg_kind != 0)) {
        int w = emu_utf8_chars(e->flash_text) * 6 + 12;
        if (w > 200) {
            w = 200;
        }
        fb_rect(e, (EMU_W - w) / 2, 211, w, 13, EMU_COL_DARK);
        fb_frame(e, (EMU_W - w) / 2, 211, w, 13, e->flash_color);
        fb_text_center(e, 214, e->flash_text, e->flash_color, 1);
        fb_text_center(e, 229, "B ОГОНЬ  A СБРОС  C АУСПЕКС",
                       color_shade(EMU_COL_FG, 70), 1);
    } else if (boss_idx >= 0) {
        const wah_blip *b = &r->blips[boss_idx];
        snprintf(buf, sizeof(buf), "ПАТРИАРХ %u/%u Ф%u", (unsigned)b->hp,
                 (unsigned)b->max_hp, (unsigned)b->phase);
        fb_text_center(e, 211, buf, EMU_COL_RED_BRIGHT, 1);
        bar(e, 60, 221, 120, 4, (int)b->hp, (int)b->max_hp, EMU_COL_RED_BRIGHT);
        fb_text_center(e, 230, "УДЕРЖ. C 3С - ЭВАКУАЦИЯ",
                       color_shade(EMU_COL_STEEL, 75), 1);
    } else {
        fb_text_center(e, 212, "B ОГОНЬ  A СБРОС  C АУСПЕКС",
                       color_shade(EMU_COL_FG, 75), 1);
        fb_text_center(e, 228, "УДЕРЖАНИЕ C 3С - ЭВАКУАЦИЯ",
                       color_shade(EMU_COL_STEEL, 75), 1);
    }

    /* T-0096: низ-лево у круга — ЖАР (вне сектора, прижат к нижней-левой дуге).
     * T-0111: заполняющийся бар перегрева 0..100 (подпись «ЖАР») во всю ширину,
     * под ним — «ПАТР. 8/8» (было непонятное «0/8»), в СБОРе без ствола — «МЕЧ». */
    {
        uint16_t hc = (r->heat >= 85u) ? EMU_COL_RED_BRIGHT
                      : (r->heat >= 60u) ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG;
        int blink = ((int)(e->now_ms / 220.0)) & 1;
        fb_rect(e, 1, 188, 62, 20, EMU_COL_BG);
        fb_frame(e, 1, 188, 62, 20, color_shade(hc, 45));
        if (r->jammed) {
            fb_text(e, 4, 189, "ЖАР", blink ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT, 1);
        } else {
            fb_text(e, 4, 189, "ЖАР", hc, 1);
        }
        bar(e, 24, 189, 36, 8, (int)(r->heat > 100u ? 100u : r->heat), 100, hc);
        if (r->melee_only) {
            fb_text(e, 3, 198, "МЕЧ", color_shade(EMU_COL_FG, 70), 1);
        } else {
            uint16_t acol;
            if (r->ammo == 0u || wah_combat_radar_reloading(&e->g)) {
                acol = blink ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT;
            } else if (r->ammo * 4u <= r->ammo_max) {
                acol = EMU_COL_GOLD_BRIGHT;
            } else {
                acol = EMU_COL_FG;
            }
            fb_text(e, 3, 198, "ПАТР", acol, 1);
            snprintf(buf, sizeof(buf), "%u/%u", (unsigned)r->ammo, (unsigned)r->ammo_max);
            fb_text_right(e, 60, 198, buf, acol, 1);
        }
    }
    /* T-0096: низ-право у круга — умение. */
    {
        const char *ab = "НЕТ";
        uint16_t acol = color_shade(EMU_COL_STEEL, 70);
        if (m->rank == WAH_RANK_DREADNOUGHT_LIB) {
            if (r->elapsed_ms >= r->auspex_ready_ms) {
                ab = "КОПЬЁ";
                acol = EMU_COL_BLUE;
            } else {
                snprintf(buf, sizeof(buf), "CD%u",
                         (unsigned)((r->auspex_ready_ms - r->elapsed_ms + 999u) / 1000u));
                ab = buf;
            }
        } else if (wah_marine_base_rank(m) >= WAH_RANK_SERGEANT) {
            if (r->elapsed_ms >= r->auspex_ready_ms) {
                ab = "АУСП";
                acol = EMU_COL_FG;
            } else {
                snprintf(buf, sizeof(buf), "CD%u",
                         (unsigned)((r->auspex_ready_ms - r->elapsed_ms + 999u) / 1000u));
                ab = buf;
                acol = EMU_COL_FG_DIM;
            }
        }
        fb_rect(e, 187, 186, 52, 14, EMU_COL_BG);
        fb_frame(e, 187, 186, 52, 14, color_shade(acol, 45));
        fb_text_right(e, 236, 189, ab, acol, 1);
    }

    /* T-0096: сообщение о перегреве/клине — крупно по центру поверх радара (1–2 с). */
    if (e->radar_msg_until_ms > e->now_ms && e->radar_msg_kind != 0) {
        int phase = ((int)(e->now_ms / 160.0)) & 1;
        if (e->radar_msg_kind == 1) {
            int w = 128;
            int h = 38;
            uint16_t c = phase ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT;
            fb_rect(e, (EMU_W - w) / 2, 92, w, h, EMU_COL_BG);
            fb_frame(e, (EMU_W - w) / 2, 92, w, h, c);
            fb_frame(e, (EMU_W - w) / 2 + 2, 94, w - 4, h - 4, EMU_COL_DARK);
            fb_text_center(e, 99, "ПЕРЕГРЕВ", c, 2);
            fb_text_center(e, 118, "КЛИН! ЖМИ [A]", EMU_COL_WHITE, 1);
        } else {
            int w = 168;
            int h = 24;
            fb_rect(e, (EMU_W - w) / 2, 100, w, h, EMU_COL_BG);
            fb_frame(e, (EMU_W - w) / 2, 100, w, h, EMU_COL_FG);
            fb_text_center(e, 104, "КЛИН ПРОЧИЩЕН", EMU_COL_FG, 2);
        }
    }
}

/* ==== Итоги ==== */

/* T-0079b: финальные фразы «НОВОГО РАНГА» — по две на ранг/ветку (показывается
 * одна, выбор RNG). Индекс = WAH_RANK_*. */
static const char *const RANKUP_PHRASES[10][2] = {
    { "Плоть неофита слаба, но геносемя Сангвиния уже поёт в венах.",
      "Первый шаг во тьму Скитальца. Держи болтер ровно, брат." },
    { "Тяжёлый доспех принят. Твоя ярость обрела калибр.",
      "Теперь ты сам становишься стеной огня для роты." },
    { "Прыжковый ранец взревел. Смерть сходит с небес на алых крыльях.",
      "В ближнем бою Жажда шепчет громче — не дай ей взять верх." },
    { "Холодный разум и горячая кровь. Ты — основа боевого братства.",
      "Сотни ксеносов пали, но тени на ауспексе не кончаются." },
    { "Опыт выкован в крови. Теперь за твоей спиной стоят братья.",
      "Твоё слово режет тьму вернее любого цепного меча." },
    { "Священный доспех Тактического Дредноута запечатан. Ты — живой таран Первой роты.",
      "Глубины «Греха Проклятия» содрогаются под твоей поступью." },
    { "Золотой доспех и Перо Примарха. Ты обуздал Проклятие и стал живым воплощением Ангела.",
      "Чистый свет Ваала озаряет тьму. Смерть больше не властна над твоей душой." },
    { "Чёрный доспех окрашен алым крестом. Ты видишь лишь Гора — и жаждешь его смерти.",
      "Разум сгорел в Чёрной Ярости. Осталась только последняя битва за Сангвиния." },
    { "Плоть разрушена, но ярость не угасла. Саркофаг Фуриозо принял твоё сердце.",
      "Даже в железной гробнице ты продолжаешь рвать врагов Примарха." },
    { "Разум остался чист на пороге смерти. Теперь твоя воля и сталь саркофага едины.",
      "Из адамантиевой оболочки ты обрушиваешь на ксеносов психический гнев Ваала." }
};


/* T-0079d: карточка дозор-события (перед итогами поисковой миссии). */
static void render_event_card(Emu *e)
{
    const wah_card_event *ev = wah_card_event_get((uint8_t)e->card_event);
    char lines[4][EMU_TEXT_MAX];
    int nl = 0;
    int i;
    int phase = ((int)(e->now_ms / 500.0)) & 1;

    fb_clear(e, EMU_COL_BG);
    fb_frame(e, 4, 4, 232, 232, EMU_COL_GOLD);
    fb_frame(e, 8, 8, 224, 224, EMU_COL_FG_DIM);
    fb_text_center(e, 14, "СОБЫТИЕ ДОЗОРА", EMU_COL_FG, 1);
    if (ev == NULL) {
        return;
    }
    fb_text_center(e, 28, ev->title, EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 30, 48, 180, 1, EMU_COL_FG_DIM);
    emu_wrap_text(ev->text, 36, lines, 4, &nl);
    for (i = 0; i < nl; i++) {
        fb_text_center(e, 56 + i * 10, lines[i], EMU_COL_WHITE, 1);
    }
    if (e->card_done) {
        emu_wrap_text(e->card_res, 36, lines, 3, &nl);
        for (i = 0; i < nl; i++) {
            fb_text_center(e, 112 + i * 10, lines[i], EMU_COL_FG, 1);
        }
        fb_text_center(e, 214, "[B] ДАЛЕЕ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    } else {
        for (i = 0; i < (int)ev->nchoices; i++) {
            int y = 108 + i * 24;
            int sel = (i == e->card_choice);
            fb_rect(e, 20, y, 200, 20, sel ? EMU_COL_PANEL : EMU_COL_DARK);
            fb_frame(e, 20, y, 200, 20, sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
            fb_text_center_x(e, 120, y + 7, ev->ch[i].label,
                             sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG);
        }
        fb_text_center(e, 214, "[A/C] ВЫБОР  [B] ПОДТВЕРДИТЬ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

static void render_rankup(Emu *e)
{
    int r = e->rankup_rank;
    const char *ph;
    char lines[6][EMU_TEXT_MAX];
    int nl = 0;
    int i;
    int phase = ((int)(e->now_ms / 500.0)) & 1;

    if (r < 0 || r >= 10) {
        r = 0;
    }
    ph = RANKUP_PHRASES[r][(e->rankup_phrase & 1)];
    fb_clear(e, EMU_COL_BG);
    fb_frame(e, 4, 4, 232, 232, EMU_COL_GOLD);
    fb_frame(e, 8, 8, 224, 224, EMU_COL_FG_DIM);
    fb_text_center(e, 22, "НОВЫЙ РАНГ", EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 30, 46, 180, 1, EMU_COL_FG_DIM);
    fb_text_center(e, 58, wah_rank_name((uint8_t)r), EMU_COL_WHITE, 2);
    emu_wrap_text(ph, 18, lines, 6, &nl);
    for (i = 0; i < nl; i++) {
        fb_text_center(e, 94 + i * 17, lines[i], EMU_COL_GOLD_BRIGHT, 2);
    }
    fb_text_center(e, 209, "[C] ПРИНЯТЬ СЛУЖБУ",
                   phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
}

/* T-0080: подписи источников прироста TH/RG в сводке (порядок = WAH_CURSE_SRC_*). */
static const char *const CURSE_SRC_LABEL[WAH_CURSE_SRC_COUNT] = {
    "ФРАГ", "ПРОРЫВ", "ПРОМАХ", "ПАРИР", "СОБЫТИЕ", "ПАТРУЛЬ",
    "РИТУАЛ", "ЭВАК", "ПОБЕДА", "ВРЕМЯ", "ПРОЧЕЕ"
};

/* T-0080: строка «ЖАЖДА +7 (ПРОРЫВ 5, ФРАГ 2)». Вклад берётся из копилок ядра
 * (e->g.thSrcCenti / rgSrc), до двух крупнейших источников по модулю.
 * Дробный вклад меньше единицы в скобки не попадает. */
/* T-0080: формат скобок — положительный вклад без знака («ПРОРЫВ 5»),
 * отрицательный со знаком («ПОБЕДА -4»): обычный %d. */
int emu_curse_summary_line(const Emu *e, int is_rage, char *out, size_t cap)
{
    const int16_t *acc = is_rage ? e->g.rgSrc : e->g.thSrcCenti;
    int delta = is_rage ? ((int)e->g.marine.rage - e->mission_rg0)
                        : ((int)e->g.marine.thirst - e->mission_th0);
    int best = -1;
    int second = -1;
    int bv = 0;
    int sv = 0;
    int i;
    size_t len;

    for (i = 0; i < WAH_CURSE_SRC_COUNT; i++) {
        int v = (int)acc[i];

        if (v == 0) {
            continue;
        }
        if (!is_rage) {
            /* T-0080: сотые доли -> целые, усечение к нулю; вклад меньше
             * целой единицы в скобки не попадает. */
            v = (v > 0) ? v / 100 : -((-v) / 100);
        }
        if (v == 0) {
            continue;
        }
        if (abs(v) > abs(bv)) {
            second = best;
            sv = bv;
            best = i;
            bv = v;
        } else if (abs(v) > abs(sv)) {
            second = i;
            sv = v;
        }
    }
    if (is_rage) {
        len = (size_t)snprintf(out, cap, "ЯРОСТЬ %+d", delta);
    } else {
        len = (size_t)snprintf(out, cap, "ЖАЖДА %+d", delta);
    }
    if (best < 0 || len >= cap) {
        return (int)len;
    }
    len += (size_t)snprintf(out + len, cap - len, " (%s %d", CURSE_SRC_LABEL[best], bv);
    if (second >= 0 && len < cap) {
        len += (size_t)snprintf(out + len, cap - len, ", %s %d",
                                CURSE_SRC_LABEL[second], sv);
    }
    if (len < cap) {
        len += (size_t)snprintf(out + len, cap - len, ")");
    }
    return (int)len;
}

static void render_result(Emu *e)
{
    const wah_report *rep = &e->g.report;
    char buf[96];
    int y = 54;
    int is_evac = (rep->kind == WAH_REPORT_EVAC || rep->evac) ? 1 : 0;
    int is_patrol = (rep->kind == WAH_REPORT_PATROL ||
                     rep->kind == WAH_REPORT_PATROL_CANCEL) ? 1 : 0;
    int is_cancel = (rep->kind == WAH_REPORT_PATROL_CANCEL) ? 1 : 0;

    draw_bg(e, WAH_V3_GEN_BG_RESULTS);
    fb_frame(e, 4, 4, 232, 232, EMU_COL_GOLD);
    if (is_evac) {
        fb_frame(e, 44, 8, 152, 16, EMU_COL_RED);
        fb_text_center(e, 11, "ОТСТУПЛЕНИЕ/ЭВАКУАЦИЯ", EMU_COL_RED_BRIGHT, 1);
    } else {
        fb_text_center(e, 7, "ИТОГИ ЗАЧИСТКИ", EMU_COL_GOLD_BRIGHT, 2);
    }
    fb_rect(e, 16, 26, 208, 1, EMU_COL_FG_DIM);
    draw_icon(e, IC_MARK, 8, 30, 100);
    snprintf(buf, sizeof(buf), "МЕСТО: %s",
             (rep->sector < WCH_PLACES_COUNT) ? wch_places[rep->sector].name : "?");
    fb_text(e, 27, 35, buf, EMU_COL_WHITE, 1);
    if (is_patrol) {
        draw_icon(e, IC_CLOCK, 8, 44, 100);
        snprintf(buf, sizeof(buf), "ПАТРУЛЬ: %u Ч", (unsigned)rep->duration_h);
        fb_text(e, 27, 49, buf, EMU_COL_GOLD, 1);
        y = 66;
    }

    draw_icon(e, IC_SKULL, 8, y, 100);
    snprintf(buf, sizeof(buf), "ФРАГИ: %u", (unsigned)rep->kills);
    fb_text(e, 28, y + 4, buf, EMU_COL_FG, 1);
    y += 21;
    draw_icon(e, IC_MISSED, 8, y, 100);
    snprintf(buf, sizeof(buf), "ПРОПУЩЕНО: %u", (unsigned)rep->missed);
    fb_text(e, 28, y + 4, buf, EMU_COL_GOLD_BRIGHT, 1);
    y += 21;
    draw_icon(e, IC_DAMAGE, 8, y, 100);
    snprintf(buf, sizeof(buf), "УРОН AR/HP: %u/%u", (unsigned)rep->ar_dmg,
             (unsigned)rep->hp_dmg);
    fb_text(e, 28, y + 4, buf, EMU_COL_RED_BRIGHT, 1);
    y += 21;
    draw_icon(e, IC_STAR, 8, y, 100);
    snprintf(buf, sizeof(buf), "ОПЫТ (XP): %u", (unsigned)rep->xp);
    fb_text(e, 28, y + 4, buf, EMU_COL_GOLD_BRIGHT, 1);
    y += 21;
    draw_icon(e, IC_RELIC, 8, y, 100);
    if (rep->relic >= 0 && rep->relic < (int16_t)WCH_RELICS_COUNT) {
        snprintf(buf, sizeof(buf), "РЕЛИКВИЯ: %s", wch_relics[rep->relic].name);
    } else {
        snprintf(buf, sizeof(buf), "РЕЛИКВИЯ: -");
    }
    fb_text_max(e, 28, y + 4, buf, EMU_COL_GOLD, 1, 34);
    y += 21;
    if (rep->req > 0u) {
        draw_icon(e, IC_COIN, 8, y, 100);
        snprintf(buf, sizeof(buf), "РЕКВИЗИЦИЯ: %u", (unsigned)rep->req);
        fb_text(e, 28, y + 4, buf, EMU_COL_FG, 1);
        y += 21;
    }
    if (is_cancel) {
        /* T-0131: отзыв патруля — тяжёлое ранение как при провале T-0109. */
        fb_text_center(e, 171, EMU_RESULT_WOUND_LINE, EMU_COL_RED_BRIGHT, 1);
    } else if (is_evac) {
        fb_text_center(e, 194, "30% XP, БЕЗ РЕКВИЗИЦИИ, +15% RG", EMU_COL_STEEL, 1);
    } else if (is_patrol) {
        fb_text_center(e, 194, "ВОЗВРАЩЕНИЕ ИЗ ПАТРУЛЯ", EMU_COL_STEEL, 1);
    }
    if (e->mission_tracked &&
        ((int)e->g.marine.thirst != e->mission_th0 || (int)e->g.marine.rage != e->mission_rg0)) {
        /* T-0080: прирост TH/RG честно, по копилкам источников из ядра:
         * своя строка на шкалу, причина — до двух крупнейших вкладов. */
        int dth = (int)e->g.marine.thirst - e->mission_th0;
        int drg = (int)e->g.marine.rage - e->mission_rg0;
        int cy = 185;
        if (dth != 0) {
            emu_curse_summary_line(e, 0, buf, sizeof(buf));
            fb_text_center(e, cy, buf, EMU_COL_STEEL, 1);
            cy += 9;
        }
        if (drg != 0) {
            emu_curse_summary_line(e, 1, buf, sizeof(buf));
            fb_text_center(e, cy, buf, EMU_COL_STEEL, 1);
        }
    }
    if (e->mission_tracked && e->g.marine.level > (uint8_t)e->mission_level0) {
        /* T-0079b: строка повышения уровня — даже если ранг не сменился. */
        snprintf(buf, sizeof(buf), "УРОВЕНЬ +%u: %u -> %u",
                 (unsigned)(e->g.marine.level - (uint8_t)e->mission_level0),
                 (unsigned)e->mission_level0, (unsigned)e->g.marine.level);
        fb_text_center(e, 203, buf, EMU_COL_GOLD_BRIGHT, 1);
    }
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        /* T-0101: финальный экран — [C], [B] не работает (спам [B] в бою). */
        fb_text_center(e, 215, "[C] ПРОДОЛЖИТЬ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* T-0101/T-0125: экран итогов миссии — статус ВЫПОЛНЕНА/ПРОВАЛ, миссия по
 * имени (id карты не показывается), время, волны/фраги, урон/HP/AR, награды,
 * XP, реликвия. Закрывается только [C] ДАЛЬШЕ → ВЫСАДКА → МИССИИ. */
static void render_map_results(Emu *e)
{
    char buf[96];
    int secs = (int)(e->map_res_time_s + 0.5);
    int y = 50;
    int no = e->map_res_mission;
    int phase = ((int)(e->now_ms / 500.0)) & 1;

    draw_bg(e, WAH_V3_GEN_BG_RESULTS);
    fb_frame(e, 4, 4, 232, 232, EMU_COL_GOLD);
    fb_text_center(e, 7, "ИТОГИ МИССИИ", EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 16, 26, 208, 1, EMU_COL_FG_DIM);
    fb_text_center(e, 30, e->map_res_ok ? "ВЫПОЛНЕНА" : "ПРОВАЛ",
                   e->map_res_ok ? EMU_COL_GOLD_BRIGHT : EMU_COL_RED_BRIGHT, 2);

    draw_icon(e, IC_MARK, 8, y, 100);
    if (no >= 1 && no <= WAH_MISSION_COUNT) {
        snprintf(buf, sizeof(buf), "МИССИЯ %d — %s", no, emu_mission_name(no));
    } else {
        snprintf(buf, sizeof(buf), "МИССИЯ ВЫПОЛНЕНА");
    }
    fb_text_max(e, 28, y + 4, buf, EMU_COL_WHITE, 1, 34);
    y += 21;
    draw_icon(e, IC_SKULL, 8, y, 100);
    snprintf(buf, sizeof(buf), "ФРАГИ: %u · ВОЛНЫ: %u/%u",
             (unsigned)e->map_res_kills, (unsigned)e->map_res_cleared,
             (unsigned)e->map_res_waves);
    fb_text(e, 28, y + 4, buf, EMU_COL_FG, 1);
    y += 21;
    draw_icon(e, IC_DAMAGE, 8, y, 100);
    snprintf(buf, sizeof(buf), "УРОН: %u · HP: %u · AR: %u",
             (unsigned)e->map_res_dmg, (unsigned)e->map_res_hp,
             (unsigned)e->map_res_ar);
    fb_text(e, 28, y + 4, buf, EMU_COL_RED_BRIGHT, 1);
    y += 21;
    draw_icon(e, IC_CLOCK, 8, y, 100);
    snprintf(buf, sizeof(buf), "ВРЕМЯ: %d:%02d", secs / 60, secs % 60);
    fb_text(e, 28, y + 4, buf, EMU_COL_GOLD, 1);
    y += 21;
    draw_icon(e, IC_COIN, 8, y, 100);
    snprintf(buf, sizeof(buf), "РЕКВИЗИЦИЯ: %d", e->map_res_req);
    fb_text(e, 28, y + 4, buf, EMU_COL_FG, 1);
    y += 21;
    draw_icon(e, IC_STAR, 8, y, 100);
    snprintf(buf, sizeof(buf), "ОПЫТ (XP): %d", e->map_res_xp);
    fb_text(e, 28, y + 4, buf, EMU_COL_GOLD_BRIGHT, 1);
    y += 21;
    draw_icon(e, IC_RELIC, 8, y, 100);
    if (e->map_res_relic >= 0 && e->map_res_relic < (int16_t)WCH_RELICS_COUNT) {
        snprintf(buf, sizeof(buf), "РЕЛИКВИЯ: %s", wch_relics[e->map_res_relic].name);
    } else {
        /* T-0113: вместо прочерка — явное «РЕЛИКВИИ НЕТ». */
        snprintf(buf, sizeof(buf), "РЕЛИКВИИ НЕТ");
    }
    fb_text_max(e, 28, y + 4, buf, EMU_COL_GOLD, 1, 34);
    if (!e->map_res_ok) {
        fb_text_center(e, 190, EMU_RESULT_WOUND_LINE, EMU_COL_RED_BRIGHT, 1);
        fb_text_center(e, 201, "МИССИЯ НЕ ЗАСЧИТАНА, НАГРАД НЕТ", EMU_COL_STEEL, 1);
    }
    fb_text_center(e, 216, "[C] ДАЛЬШЕ",
                   phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
}

/* ==== Гибель, мемориал, новичок, патруль ==== */

static const char *const DEATH_PHRASES[20] = {
    "Ты пал с ясной головой. Это — лучший конец.",
    "Ты не дрогнул. Не дрогнет и память о тебе.",
    "Кровь пролита. Долг исполнен.",
    "Ты смотрел смерти в лицо и не отвёл взгляда.",
    "Брат, твой путь окончен. Но рота не забудет.",
    "Ты умер, как жил: в строю.",
    "Тело пало. Имя осталось в летописи.",
    "Ярость вела тебя. Ты шёл до конца.",
    "Ты слышал шёпот крови — и не отступил.",
    "Ты держал зверя на цепи до последнего вздоха.",
    "Красный туман сомкнулся. Но ты успел ударить.",
    "Твоя кровь кипела. Теперь она остынет.",
    "Ты был на грани. Грань забрала тебя.",
    "Ещё немного — и ты бы сорвался. Теперь не важно.",
    "Чёрная ярость добрала своё.",
    "Ты ушёл в красной пелене — и не вернулся.",
    "Рота Смерти проводила тебя в последний выход.",
    "Ты не слышал приказов. Ты слышал только кровь.",
    "Ярость стала твоим последним командиром.",
    "Ты пал, не отступив. Ярость не знает слова «назад»."
};

static const char *const DC_PHRASES[10] = {
    "Предел ярости превышен. Ты принят в Роту Смерти.",
    "Ты перешёл черту. Теперь ты — Рота Смерти.",
    "Красная пелена не отступит. Служи в Роте Смерти.",
    "Рота Смерти не прощает слабости. Но ты ещё держишься.",
    "Ты больше не принадлежишь себе. Ты принадлежишь Ярости.",
    "Сангвиний не уберёг тебя. Теперь ты — его гнев.",
    "Ты не умер. Ты стал оружием без права на отступление.",
    "Приговор вынесен: Рота Смерти. Но смерть ещё не забрала тебя.",
    "Твоя кровь говорит громче разума. Рота Смерти слушает.",
    "Лимит перейдён. Обратной дороги нет."
};

static void render_death(Emu *e)
{
    char buf[120];
    char lines[3][EMU_TEXT_MAX];
    int n = 0;
    int i;
    uint8_t cause = e->g.deathCause;
    uint8_t shown_rank = e->g.deathScreenRank;
    const char *shown_name = e->g.marine.name;
    const char *phrase;
    int idx;

    draw_bg(e, WAH_V3_GEN_BG_MEMORIAL);
    fb_frame(e, 6, 6, 228, 228, EMU_COL_RED);
    draw_v3_scaled(e, &wah_v3_icons[IC_SKULL], 104, 12, 2, 100);
    fb_text_center(e, 50, "ГИБЕЛЬ", EMU_COL_RED_BRIGHT, 2);
    if (cause == WAH_DEATH_NONE) {
        fb_text_center(e, 72, "ТЯЖЁЛОЕ РАНЕНИЕ", EMU_COL_GOLD_BRIGHT, 1);
    } else {
        fb_text_center(e, 72, death_cause_text(cause), EMU_COL_GOLD_BRIGHT, 1);
    }
    if (e->g.memorialCount > 0u && e->g.pendingDeath) {
        const wah_memorial_entry *me = &e->g.memorial[e->g.memorialCount - 1u];
        shown_rank = me->rank;
        shown_name = me->name;
    }
    if (shown_name == NULL || shown_name[0] == '\0') {
        shown_name = "БРАТ БЕЗЫМЯННЫЙ";
    }
    fb_text_center(e, 88, shown_name, EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "%s", wah_rank_name(shown_rank));
    fb_text_center(e, 106, buf, EMU_COL_GOLD, 1);
    idx = e->death_phrase_idx;
    if (idx < 0 || idx >= 20) {
        idx = 0;
    }
    phrase = DEATH_PHRASES[idx];
    emu_wrap_text(phrase, 32, lines, 3, &n);
    for (i = 0; i < n && i < 3; i++) {
        fb_text_center(e, 128 + i * 11, lines[i], EMU_COL_WHITE, 1);
    }
    fb_text_center(e, 188, "ПАМЯТЬ О НЁМ ЖИВА В ХРОНИКЕ", EMU_COL_STEEL, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[C] ДАЛЬШЕ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* T-0071: экран погребения в саркофаг. */
static void render_burial(Emu *e)
{
    char buf[96];
    const wah_marine *m = &e->g.marine;

    draw_bg(e, WAH_V3_GEN_BG_APOTHECARY);
    fb_frame(e, 6, 6, 228, 228, EMU_COL_GOLD);
    fb_text_center(e, 18, "ПОГРЕБЕНИЕ", EMU_COL_GOLD_BRIGHT, 2);
    fb_text_center(e, 34, "В САРКОФАГ", EMU_COL_RED_BRIGHT, 1);
    draw_fighter_sprite(e, 84, 42, 1, 100);
    snprintf(buf, sizeof(buf), "%s", wah_rank_name(m->rank));
    fb_text_center(e, 160, buf, EMU_COL_GOLD_BRIGHT, 1);
    snprintf(buf, sizeof(buf), "HP %u  AR %u  TH %u  RG %u",
             (unsigned)m->hp, (unsigned)m->armor, (unsigned)m->thirst,
             (unsigned)m->rage);
    fb_text_center(e, 174, buf, EMU_COL_WHITE, 1);
    fb_text_center(e, 188, "ПЛОТЬ МЕРТВА. МАШИННЫЙ ДУХ ПРОБУЖДЁН.", EMU_COL_STEEL, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[C] К СВОДКЕ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* T-0072: экран перехода в Роту Смерти. */
static void render_death_company(Emu *e)
{
    char lines[4][EMU_TEXT_MAX];
    int n = 0;
    int i;
    int idx = e->dc_phrase_idx;

    if (idx < 0 || idx >= 10) {
        idx = 0;
    }
    draw_bg(e, WAH_V3_GEN_BG_CHAPEL);
    fb_frame(e, 6, 6, 228, 228, EMU_COL_RED);
    draw_v3_scaled(e, &wah_v3_icons[IC_SKULL], 104, 12, 2, 100);
    fb_text_center(e, 50, "РОТА СМЕРТИ", EMU_COL_RED_BRIGHT, 2);
    fb_text_center(e, 74, "ПРЕДЕЛ ЯРОСТИ ПРЕВЫШЕН", EMU_COL_GOLD_BRIGHT, 1);
    emu_wrap_text(DC_PHRASES[idx], 32, lines, 4, &n);
    for (i = 0; i < n && i < 4; i++) {
        fb_text_center(e, 104 + i * 12, lines[i], EMU_COL_WHITE, 1);
    }
    fb_text_center(e, 176, "ТЫ ПРИНЯТ В РОТУ СМЕРТИ", EMU_COL_RED_BRIGHT, 1);
    fb_text_center(e, 190, "СЛУЖИ, ПОКА ЖИВ", EMU_COL_STEEL, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[C] ПОНЯТНО",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

static void render_memorial(Emu *e)
{
    int count = (int)e->g.memorialCount;
    int cursor = e->memorial_cursor;
    int visible = 6;
    int start;
    int i;
    char buf[64];

    draw_bg(e, WAH_V3_GEN_BG_MEMORIAL);
    fb_rect(e, 0, 0, EMU_W, 20, EMU_COL_DARK);
    draw_icon(e, IC_MEMORIAL, 3, 2, 100);
    fb_text(e, 23, 4, "МЕМОРИАЛ", EMU_COL_RED_BRIGHT, 2);
    fb_rect(e, 0, 19, EMU_W, 1, EMU_COL_FG_DIM);
    snprintf(buf, sizeof(buf), "ПАВШИХ: %d", count);
    fb_text_right(e, 236, 24, buf, EMU_COL_GOLD, 1);
    if (count <= 0) {
        fb_text_center(e, 100, "ПОТЕРЬ НЕТ", EMU_COL_STEEL, 1);
    } else {
        if (cursor < 0 || cursor >= count) {
            cursor = count - 1;
        }
        start = cursor - 3;
        if (start < 0) {
            start = 0;
        }
        if (start > count - visible) {
            start = count - visible;
        }
        if (start < 0) {
            start = 0;
        }
        for (i = start; i < count && i < start + visible; i++) {
            const wah_memorial_entry *me = &e->g.memorial[i];
            int y = 36 + (i - start) * 26;
            int sel = (i == cursor);
            fb_rect(e, 4, y, 232, 25, sel ? EMU_COL_PANEL : EMU_COL_DARK);
            fb_frame(e, 4, y, 232, 25, sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
            fb_text(e, 8, y + 2, me->name, EMU_COL_WHITE, 1);
            fb_text_right(e, 232, y + 2, wah_rank_name(me->rank), EMU_COL_GOLD, 1);
            snprintf(buf, sizeof(buf), "ФРАГИ: %u  ПРИЧИНА: %s", (unsigned)me->kills,
                     death_cause_text(me->cause));
            fb_text(e, 8, y + 10, buf, EMU_COL_STEEL, 1);
            if (me->dcDaysSurvived > 0u || me->dcSortiesSurvived > 0u) {
                snprintf(buf, sizeof(buf), "РОТА СМЕРТИ: %u ДН / %u ВЫЛ.",
                         (unsigned)me->dcDaysSurvived, (unsigned)me->dcSortiesSurvived);
                fb_text(e, 8, y + 17, buf, EMU_COL_RED_BRIGHT, 1);
            }
        }
    }
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[B] НАСЛЕДНИК",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

static void render_new_recruit(Emu *e)
{
    char buf[80];
    char lines[3][EMU_TEXT_MAX];
    int nl = 0;
    int i;
    fb_clear(e, EMU_COL_BG);
    /* T-0079b: окно «НАСЛЕДНИК» для Скаута и при старте игры, и при гибели предшественника. */
    fb_text_center(e, 8, "НАСЛЕДНИК", EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 30, 26, 180, 1, EMU_COL_FG_DIM);
    draw_fighter_sprite(e, 72, 32, 1, 100);
    fb_text_center(e, 150, e->g.marine.name[0] ? e->g.marine.name : "БРАТ НОВИЧОК",
                   EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "СКАУТ  LV %u", (unsigned)e->g.marine.level);
    fb_text_center(e, 168, buf, EMU_COL_GOLD, 1);
    emu_wrap_text(RANKUP_PHRASES[0][(int)(e->g.progress.deadMarinesCount & 1u)], 32,
                  lines, 2, &nl);
    for (i = 0; i < nl; i++) {
        fb_text_center(e, 181 + i * 9, lines[i], EMU_COL_GOLD_BRIGHT, 1);
    }
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[B] ПРИНЯТЬ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

static void render_patrol_away(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    uint32_t end = m->actionEndEpoch;
    uint32_t now = e->epoch;
    uint32_t rem = (end > now) ? (end - now) : 0u;
    char buf[80];

    draw_bg(e, WAH_V3_GEN_BG_SPACE_HULK);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text_center(e, 28, "АВТОНОМНЫЙ ПАТРУЛЬ", EMU_COL_GOLD_BRIGHT, 1);
    draw_v3_scaled(e, &wah_v3_icons[IC_CLOCK], 104, 46, 2, 100);
    snprintf(buf, sizeof(buf), "%u Ч", (unsigned)(m->actionParam ? m->actionParam : 1u));
    fb_text_center(e, 90, buf, EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "ДО ВОЗВРАЩЕНИЯ: %u:%02u:%02u",
             (unsigned)(rem / 3600u), (unsigned)((rem / 60u) % 60u),
             (unsigned)(rem % 60u));
    fb_text_center(e, 116, buf, EMU_COL_FG, 1);
    fb_text_center(e, 134, "ФРАГИ, XP, РЕЛИКВИИ — ПО ВОЗВРАЩЕНИИ", EMU_COL_STEEL, 1);
    /* T-0131: отзыв патруля — долгое [B] и подтверждение. */
    fb_text_center(e, 199, "ДОЛГО [B] — ОТОЗВАТЬ", EMU_COL_RED_BRIGHT, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[B] НА МОСТИК",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* T-0131: модалка подтверждения отзыва патруля — «ОТОЗВАТЬ? [B] ДА / [C] НЕТ». */
static void render_patrol_cancel_confirm(Emu *e)
{
    char buf[80];
    const wah_marine *m = &e->g.marine;
    int phase = ((int)(e->now_ms / 500.0)) & 1;
    uint32_t h = (m->actionParam >= 1u && m->actionParam <= 3u) ? m->actionParam : 1u;
    int i;

    for (i = 0; i < EMU_W * EMU_H; i++) {
        e->fb[i] = color_shade(e->fb[i], 35);
    }
    fb_rect(e, 20, 62, 200, 112, EMU_COL_DARK);
    fb_frame(e, 20, 62, 200, 112, EMU_COL_RED_BRIGHT);
    fb_frame(e, 23, 65, 194, 106, EMU_COL_FG_DIM);
    fb_text_center(e, 72, "ОТОЗВАТЬ?", EMU_COL_GOLD_BRIGHT, 2);
    snprintf(buf, sizeof(buf), "ПАТРУЛЬ %u Ч · НАГРАДЫ 0", (unsigned)h);
    fb_text_center(e, 94, buf, EMU_COL_WHITE, 1);
    fb_text_center(e, 106, "ЖАЖДА +5 · ЯРОСТЬ +3", EMU_COL_GOLD, 1);
    fb_text_center(e, 118, "ТЯЖЁЛОЕ РАНЕНИЕ (HP <= 20%)", EMU_COL_RED_BRIGHT, 1);
    fb_text_center(e, 152, "[B] ДА    [C] НЕТ",
                   phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD, 1);
}

/* ==== STATE_TITLE, загрузка, сон ==== */

static void render_title(Emu *e)
{
    char status[64];
    int phase = ((int)(e->now_ms / 500.0)) & 1;
    int sway = phase ? 1 : 0;

    draw_bg(e, WAH_V3_GEN_BG_TITLE);
    (void)sway;
    fb_text_center(e, 86, "WAHAGOTCHI", EMU_COL_FG, 2);
    fb_text_center(e, 104, "BLOOD ANGELS // v3.0", EMU_COL_GOLD_BRIGHT, 1);
    if (!e->had_save || e->g.newRecruit) {
        snprintf(status, sizeof(status), "%s", "НОВЫЙ РЕКРУТ");
    } else {
        fsm_title_status(&e->g, status, sizeof(status));
    }
    fb_text_center(e, 128, status, EMU_COL_WHITE, 1);
    fb_rect(e, 40, 140, 160, 1, EMU_COL_FG_DIM);
    fb_text_center(e, 188, "[B] START",
                   phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 72), 2);
}

static void render_boot(Emu *e)
{
    int pct = (int)(e->boot_ms * 100.0 / 600.0);
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    draw_bg(e, WAH_V3_GEN_BG_TITLE);
    fb_text_center(e, 118, "WAHAGOTCHI", EMU_COL_FG, 2);
    fb_text_center(e, 136, "BLOOD ANGELS // v3.0", EMU_COL_GOLD, 1);
    bar(e, 40, 166, 160, 8, pct, 100, EMU_COL_FG);
    fb_text_center(e, 182, "ЗАГРУЗКА КОГИТАТОРА...", EMU_COL_STEEL, 1);
}

/* ==== T-0058: заставка «ВЫСАДКА» (дроп-под) ==== */

/* Подмешать белый: pct 0..100 (вспышка фазы 3). */
static void fb_blend_white(Emu *e, int pct)
{
    size_t i;
    uint16_t white = EMU_RGB565(255, 255, 255);
    if (pct <= 0) {
        return;
    }
    if (pct > 100) {
        pct = 100;
    }
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        e->fb[i] = color_lerp(e->fb[i], white, pct, 100);
    }
}

/* Подмешать красный: pct 0..100 (T-0102: вспышка урона на карте). */
static void fb_blend_red(Emu *e, int pct)
{
    size_t i;
    uint16_t red = EMU_COL_RED_BRIGHT;
    if (pct <= 0) {
        return;
    }
    if (pct > 100) {
        pct = 100;
    }
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        e->fb[i] = color_lerp(e->fb[i], red, pct, 100);
    }
}

/* Затухание в чёрный: pct 0..100. */
static void fb_fade(Emu *e, int pct)
{
    size_t i;
    if (pct >= 100) {
        return;
    }
    if (pct < 0) {
        pct = 0;
    }
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        e->fb[i] = color_shade(e->fb[i], pct);
    }
}

/* Выхлоп и искры у основания пода (4-кадровый цикл, фаза 2). */
static void draw_splash_sparks(Emu *e, int pod_x, int base_y, int frame)
{
    static const int FLAME_X[4] = { 38, 54, 72, 90 };
    static const int FLAME_W[4] = { 9, 14, 13, 8 };
    static const int FLAME_H[4][4] = {
        { 8, 12, 11, 7 },
        { 11, 16, 14, 9 },
        { 7, 13, 15, 10 },
        { 10, 15, 12, 8 }
    };
    static const int SPARK_X[10] = { -46, -34, -22, -11, 2, 11, 21, 33, 43, 54 };
    static const int SPARK_Y[10] = { 3, -5, 1, -8, -2, 3, -6, 1, -4, 2 };
    int f = frame & 3;
    int i;

    /* Языки выхлопа по соплам основания: красная кромка, золото, белое ядро. */
    for (i = 0; i < 4; i++) {
        int h = FLAME_H[f][i];
        int x = pod_x + FLAME_X[i];
        int y = base_y - h;
        fb_rect(e, x - 1, y - 2, FLAME_W[i] + 2, h + 2, EMU_COL_RED_BRIGHT);
        fb_rect(e, x, y, FLAME_W[i], h, EMU_COL_GOLD);
        fb_rect(e, x + 2, y + 2, FLAME_W[i] - 4, h - 4, EMU_COL_GOLD_BRIGHT);
    }
    /* Искры: детерминированный разлёт от основания, 4 кадра. */
    for (i = 0; i < 10; i++) {
        int sx = 120 + SPARK_X[i] * (2 + f) / 3;
        int sy = base_y + SPARK_Y[i] * (2 + f) / 2;
        if (sx < 56 || sx > 182 || sy < 180 || sy > 212) {
            continue;
        }
        fb_rect(e, sx, sy, 2, 2,
                ((i + f) & 1) ? EMU_COL_GOLD_BRIGHT : EMU_COL_RED_BRIGHT);
    }
}

static void render_splash(Emu *e)
{
    double t = e->now_ms - e->splash_start_ms;
    int pod_x = EMU_SPLASH_POD_X;
    int pod_y = EMU_SPLASH_POD_Y;
    int bright = 100;
    int phase;
    int blink = ((int)(e->now_ms / 300.0)) & 1;

    if (t < 0.0) {
        t = 0.0;
    }
    if (t > EMU_SPLASH_MS) {
        t = EMU_SPLASH_MS;
    }
    if (t < EMU_SPLASH_PHASE2_MS) {
        phase = 1;
    } else if (t < EMU_SPLASH_PHASE3_MS) {
        phase = 2;
    } else {
        phase = 3;
    }
    fb_clear(e, EMU_COL_BG);

    if (phase == 1) {
        /* 0..0.5 с: под входит сверху (y от -80 к центру), тёмно-красный след. */
        double f = t / EMU_SPLASH_PHASE2_MS;
        int y = -80 + (int)((double)(EMU_SPLASH_POD_Y + 80) * f);
        int trail_top = (y > 44) ? (y - 44) : 0;
        int trail_bot = (y < EMU_H) ? y : EMU_H;
        pod_y = y;
        bright = 62 + (int)(36.0 * f);
        if (trail_bot > trail_top) {
            fb_rect(e, 97, trail_top, 46, trail_bot - trail_top, color_shade(EMU_COL_RED, 32));
            fb_rect(e, 107, trail_top, 26, trail_bot - trail_top, color_shade(EMU_COL_RED, 58));
            fb_rect(e, 116, trail_top, 8, trail_bot - trail_top,
                    color_shade(EMU_COL_RED_BRIGHT, 85));
        }
    } else if (phase == 2) {
        /* 0.5..1.7 с: под в центре, тряска ±1 px. */
        int st = (int)(t - EMU_SPLASH_PHASE2_MS);
        pod_x += ((st / 50) % 3) - 1;
        pod_y += ((st / 70) % 3) - 1;
    }

    draw_v3(e, &wah_v3_drop_pod, pod_x, pod_y, bright);

    if (phase == 2) {
        int st = (int)(t - EMU_SPLASH_PHASE2_MS);
        int frame = (st / 140) & 3;
        int scan_y = EMU_SPLASH_POD_Y +
                     (int)((double)((int)t % 700) * (double)EMU_SPLASH_POD_H / 700.0);
        draw_splash_sparks(e, pod_x, pod_y + 186, frame);
        fb_rect(e, pod_x, scan_y, EMU_SPLASH_POD_W, 1, color_shade(EMU_COL_FG, 55));
    }

    /* Полосы сверху/снизу: заголовок «ВЫСАДКА», строка легиона, подсказка [B]. */
    fb_clear_black(e, 0, 0, EMU_W, 21);
    fb_text_center(e, 3, EMU_SPLASH_TITLE, EMU_COL_FG, 2);
    fb_rect(e, 78, 19, 84, 1, EMU_COL_FG_DIM);
    fb_clear_black(e, 0, 216, EMU_W, EMU_H - 216);
    fb_text_center(e, 217, EMU_SPLASH_SUB, color_shade(EMU_COL_STEEL, 78), 1);
    if (phase == 3) {
        fb_rect(e, 40, 227, 160, 1, EMU_COL_FG_DIM);
        fb_text_center(e, 229, EMU_SPLASH_HINT_END, EMU_COL_GOLD_BRIGHT, 1);
    } else {
        fb_text_center(e, 228, EMU_SPLASH_HINT,
                       blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
    }

    /* 1.7..2.3 с: вспышка (0..200 мс) → затухание в чёрный (200..600 мс). */
    if (phase == 3) {
        double t3 = t - EMU_SPLASH_PHASE3_MS;
        if (t3 < 200.0) {
            int k = 100 - (int)(100.0 * t3 / 200.0);
            fb_blend_white(e, k * 9 / 10);
        } else {
            int span = (int)(EMU_SPLASH_MS - EMU_SPLASH_PHASE3_MS - 200.0);
            int pct = 100 - (int)(100.0 * (t3 - 200.0) / (double)span);
            fb_fade(e, pct);
        }
    }
}

/* ==== Общий рендер ==== */

static void apply_brightness(Emu *e)
{
    static const int FACT_PCT[4] = { 100, 75, 50, 25 };
    int pct = FACT_PCT[e->brightness_idx % EMU_BRIGHT_COUNT];
    size_t i;
    if (pct >= 100) {
        return;
    }
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        e->fb[i] = color_shade(e->fb[i], pct);
    }
}

/* ==== T-0082: ходьба по карте (TZ_V6 §T-0082) ==== */

/* T-0107: спрайт бойца «Кровавый Ангел вид сверху» 16×16, 4 направления:
 * красная броня (Кровавые Ангелы), наплечники с золотой отделкой, шлем с
 * белым визором, болтер впереди по направлению; читаемо на тёмном фоне. */
static void map_draw_marine(Emu *e, int fx, int fy, int dir)
{
    static const char *const ROWS[16] = {
        "......KKKK......",
        "......KkkK......",
        "......KkkK......",
        "......KKKK......",
        "..RRRRKkkKRRRR..",
        "..RGGGRkkRGGGR..",
        "..RRRRdRRdRRRR..",
        "..RRRdHHHHdRRR..",
        "..RRRdRRRRdRRR..",
        "..RRRRdRRdRRRR..",
        "..dddddddddddd..",
        "....drrddrrd....",
        "...dkGkddkGkd...",
        "....dddddddd....",
        "................",
        "................"
    };
    int y;
    int x;

    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            char c = ROWS[y][x];
            int dx;
            int dy;
            uint16_t col;

            if (c == '.') {
                continue;
            }
            if (dir == WAH_MAP_DIR_E) {
                dx = 15 - y;
                dy = x;
            } else if (dir == WAH_MAP_DIR_S) {
                dx = 15 - x;
                dy = 15 - y;
            } else if (dir == WAH_MAP_DIR_W) {
                dx = y;
                dy = 15 - x;
            } else {
                dx = x;
                dy = y;
            }
            switch (c) {
            case 'R': col = EMU_COL_RED_BRIGHT; break;
            case 'r': col = EMU_COL_RED; break;
            case 'd': col = EMU_RGB565(120, 12, 16); break;
            case 'G': col = EMU_COL_GOLD_BRIGHT; break;
            case 'g': col = EMU_COL_GOLD; break;
            case 'K': col = EMU_COL_IRON_LIGHT; break;
            case 'k': col = EMU_COL_IRON_MID; break;
            case 'H': col = EMU_COL_WHITE; break;
            default: col = EMU_COL_BG; break;
            }
            fb_px(e, fx - 8 + dx, fy - 8 + dy, col);
        }
    }
}

/* Маркер-ромб 5x5 (объекты/цели). */
static void map_draw_diamond(Emu *e, int cx, int cy, uint16_t col)
{
    static const int W[5] = { 1, 3, 5, 3, 1 };
    int i;

    for (i = 0; i < 5; i++) {
        fb_rect(e, cx - W[i] / 2, cy - 2 + i, W[i], 1, col);
    }
}

/* Уголки рамки зоны (только campaign: true). */
static void map_draw_zone(Emu *e, const wah_map_zone *z, int cam_x, int cam_y, uint16_t col)
{
    int x0 = (int)z->x * WAH_MAP_TILE - cam_x;
    int y0 = (int)z->y * WAH_MAP_TILE - cam_y;
    int x1 = x0 + (int)z->w * WAH_MAP_TILE - 1;
    int y1 = y0 + (int)z->h * WAH_MAP_TILE - 1;
    const int L = 5;

    if (z->w == 0u || z->h == 0u) {
        return;
    }
    fb_rect(e, x0, y0, L, 1, col);
    fb_rect(e, x0, y0, 1, L, col);
    fb_rect(e, x1 - L + 1, y0, L, 1, col);
    fb_rect(e, x1, y0, 1, L, col);
    fb_rect(e, x0, y1, L, 1, col);
    fb_rect(e, x0, y1 - L + 1, 1, L, col);
    fb_rect(e, x1 - L + 1, y1, L, 1, col);
    fb_rect(e, x1, y1 - L + 1, 1, L, col);
}

/* T-0085: процентная надбавка для экрана СБОР (округление вверх при плюсе). */
static int lo_pct(int base, int pct)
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

/* T-0085: текст с многоточием, если не влезает в max_chars (для СБОРа). */
static void fb_text_ell(Emu *e, int x, int y, const char *s, uint16_t color,
                        int max_chars)
{
    int n = emu_utf8_chars(s);
    if (n <= max_chars) {
        fb_text(e, x, y, s, color, 1);
        return;
    }
    fb_text_max(e, x, y, s, color, 1, max_chars - 2);
    fb_text(e, x + (max_chars - 2) * 6, y, "..", color, 1);
}

/* T-0090 (§T-0085c): перенос строки эффекта реликвии в рамку под
 * характеристиками. Первая строка начинается после префикса «РЕЛИКВИЯ:»,
 * поэтому её ширина w_first меньше; следующие — w_rest. Режем по запятым:
 * элемент эффекта («БРОНЯ +20%», «ПАРИР. БЕЗ ЖАЖДЫ») не разрывается. */
static int wrap_effect_items(const char *src, int w_first, int w_rest,
                             char out[][EMU_TEXT_MAX], int max_lines)
{
    const char *p = src;
    int line = 0;
    int bytes = 0;
    int chars = 0;
    int limit;

    if (src == NULL || out == NULL || max_lines <= 0) {
        return 0;
    }
    out[0][0] = '\0';
    while (*p != '\0' && line < max_lines) {
        const char *i0;
        int ib;
        int ic = 0;
        int sep;

        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        i0 = p;
        while (*p != '\0' && *p != ',') {
            (void)utf8_next(&p);
            ic++;
        }
        ib = (int)(p - i0);
        sep = (*p == ',') ? 1 : 0;
        limit = (line == 0) ? w_first : w_rest;
        if (chars > 0 && chars + 2 + ic > limit) {
            line++;
            if (line >= max_lines) {
                break;
            }
            bytes = 0;
            chars = 0;
            out[line][0] = '\0';
            limit = w_rest;
        }
        if (ic > limit) {
            /* элемент шире строки: обрезаем по границе символов + «..» */
            int n = 0;
            int tb;
            const char *q = i0;
            while (n < limit - 2 && q < i0 + ib) {
                (void)utf8_next(&q);
                n++;
            }
            tb = (int)(q - i0);
            p = i0 + ib;
            if (*p == ',') {
                p++;
            }
            if (bytes + tb + 2 < EMU_TEXT_MAX) {
                memcpy(out[line] + bytes, i0, (size_t)tb);
                bytes += tb;
                memcpy(out[line] + bytes, "..", 2);
                bytes += 2;
                out[line][bytes] = '\0';
                chars += n + 2;
            }
            continue;
        }
        if (chars > 0 && bytes + 2 < EMU_TEXT_MAX) {
            memcpy(out[line] + bytes, ", ", 2);
            bytes += 2;
            chars += 2;
        }
        if (bytes + ib < EMU_TEXT_MAX) {
            memcpy(out[line] + bytes, i0, (size_t)ib);
            bytes += ib;
            out[line][bytes] = '\0';
            chars += ic;
        }
        if (sep) {
            p++;
        }
    }
    return (chars > 0 || line > 0) ? line + 1 : 0;
}

/* T-0089 (§T-0085b): экран СБОР перед миссией — боец, «СНАРЯЖЕНИЕ» (два
 * готовых набора: выбранный в рамке и яркий, второй тусклый), внизу
 * характеристики выбранного набора (оружие 1: урон/очередь/дальность/нагрев;
 * оружие 2: урон/задержка), бафф/дебафф Роты Смерти/Дредноута — одной строкой
 * под ними, только когда есть.
 * T-0090 (§T-0085c): выбор РЕЛИКВИИ — справа в свободной зоне под наборами
 * (x 98..236, y 92..136): заголовок «РЕЛИКВИЯ» + имя выбранной (яркое в
 * фокусе, иначе обычное), [B] листает; эффект реликвии — отдельной рамкой
 * «РЕЛИКВИЯ: ...» сразу под характеристиками (нет — «РЕЛИКВИЯ: НЕТ»);
 * внизу строка эффекта не дублируется. «ПРОГНОЗ БОЯ» убран. */
static void render_loadout(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    wah_relic_effect re;
    char buf[224];
    char eff[160];
    char lines[2][EMU_TEXT_MAX];
    int nl = 0;
    int i;
    int k;
    int blink = ((int)(e->now_ms / 450.0)) & 1;
    int is_dc = (m->rank == WAH_RANK_DEATH_COMPANY);
    int rank = (int)e->loadout.rank;
    int kc = wah_loadout_kit_count(rank);
    int sel_kit = (int)e->loadout.kit;
    int relic_ok = (e->loadout.relic >= 0 &&
                    (int)e->loadout.relic < (int)WCH_RELICS_COUNT);
    int buff_y = 0;
    const char *buff_line = NULL;

    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_SORTIE); /* T-0130: крошки «ВЫСАДКА › СБОР» */
    draw_fighter_sprite(e, 2, 24, 1, 100);

    wah_loadout_relic_effect(&e->g.progress, (int)e->loadout.relic, &re);

    /* СНАРЯЖЕНИЕ: два готовых набора подряд (до двух строк оружия). */
    fb_text(e, 98, 24, "СНАРЯЖЕНИЕ", EMU_COL_GOLD, 1);
    for (k = 0; k < WAH_LOADOUT_KIT_MAX; k++) {
        int bx = 98;
        int by = 34 + k * 29;
        int bw = 138;
        int bh = 26;
        int cursor = (e->loadout_row == k);
        int active = (k < kc && sel_kit == k);
        const wah_loadout_kit *kd = (k < kc) ? wah_loadout_kit_at(rank, k) : NULL;

        if (active) {
            fb_rect(e, bx, by, bw, bh, EMU_COL_DARK);
            fb_frame(e, bx, by, bw, bh,
                     cursor ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD);
        } else if (cursor) {
            fb_frame(e, bx, by, bw, bh, EMU_COL_FG_DIM);
        }
        if (kd == NULL) {
            fb_text(e, bx + 4, by + 9, "-", EMU_COL_STEEL, 1);
            continue;
        }
        for (i = 0; i < WAH_LOADOUT_KIT_WEAPONS; i++) {
            int id = (int)kd->w[i];
            const wah_weapon_def *w;
            uint16_t col;
            if (id < 0) {
                continue;
            }
            w = wah_loadout_weapon_at(id);
            if (w == NULL) {
                continue;
            }
            if (active) {
                col = cursor ? EMU_COL_GOLD_BRIGHT : EMU_COL_WHITE;
            } else {
                col = cursor ? EMU_COL_FG : EMU_COL_FG_DIM;
            }
            fb_text_ell(e, bx + 4, by + 4 + i * 10, w->name, col, 21);
        }
    }

    /* T-0090 (§T-0085c): выбор реликвии — вправо, в зону под наборами
     * (x 98..236, y 92..136). Без рамки-подложки, только тонкая рамка
     * фокуса: яркая на строке «реликвия», тусклая иначе. */
    {
        const int rx = 98;
        const int ry = 92;
        const int rw = 138;
        const int rh = 44;
        int sel = (e->loadout_row == 2);

        fb_frame(e, rx, ry, rw, rh,
                 sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
        fb_text(e, rx + 4, ry + 4, "РЕЛИКВИЯ",
                sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD, 1);
        if (relic_ok) {
            const wah_content_relic *r = &wch_relics[(int)e->loadout.relic];
            emu_wrap_text(r->name, 21, lines, 2, &nl);
            for (i = 0; i < nl; i++) {
                fb_text(e, rx + 4, ry + 15 + i * 10, lines[i],
                        sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
            }
        } else {
            fb_text(e, rx + 4, ry + 15, "НЕТ (БЕЗ БАФФА)",
                    sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
        }
    }

    /* Характеристики выбранного набора — на месте рамки БАФФ/ДЕБАФФ. */
    fb_rect(e, 4, 140, 232, 34, EMU_COL_DARK);
    fb_frame(e, 4, 140, 232, 34, EMU_COL_FG_DIM);
    fb_text(e, 8, 143, "ХАРАКТЕРИСТИКИ НАБОРА", EMU_COL_GOLD, 1);
    {
        const wah_loadout_kit *sk = wah_loadout_kit_at(rank, sel_kit);
        for (i = 0; i < WAH_LOADOUT_KIT_WEAPONS; i++) {
            int id = (sk != NULL) ? (int)sk->w[i] : -1;
            const wah_weapon_def *w =
                (id >= 0) ? wah_loadout_weapon_at(id) : NULL;
            if (w == NULL) {
                continue;
            }
            if (w->slot == WAH_LSLOT_MELEE) {
                int d = lo_pct((int)w->damage, re.damage_pct);
                if (is_dc) {
                    d = d * 3 / 2;
                }
                snprintf(buf, sizeof(buf), "%d УРОН %d ЗАДЕРЖ %uМС", i + 1, d,
                         (unsigned)w->melee_delay_ms);
            } else {
                int d = lo_pct((int)w->damage, re.damage_pct);
                int h = lo_pct((int)w->heat, re.heat_pct);
                if (is_dc) {
                    d = d * 3 / 2;
                }
                snprintf(buf, sizeof(buf), "%d УРОН %d ОЧЕР %d ДАЛЬН %d НАГР %d",
                         i + 1, d, (int)w->burst, (int)w->range, h);
            }
            fb_text_max(e, 8, 153 + i * 10, buf, EMU_COL_FG, 1, 37);
        }
    }

    /* Бафф/дебафф Роты Смерти / Дредноута — одной строкой, только если есть. */
    if (is_dc) {
        buff_line = "РОТА СМЕРТИ: ЛЕЧЕНИЕ +50%, РИТУАЛ НЕТ";
    } else if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
               m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        buff_line = "ДРЕДНОУТ: РЕМОНТ AR, ПЛОТЬ НЕ ЛЕЧИТСЯ";
    }

    /* T-0090 (§T-0085c): эффект реликвии — отдельной рамкой сразу под
     * «ХАРАКТЕРИСТИКИ НАБОРА», с префиксом «РЕЛИКВИЯ:» (нет реликвии —
     * «РЕЛИКВИЯ: НЕТ»); внизу строка эффекта больше не дублируется. */
    {
        const int ey = 176;
        const char *pref = "РЕЛИКВИЯ:";
        int pchars = emu_utf8_chars(pref);
        int eh;

        if (relic_ok) {
            wah_loadout_effect_text(&re, eff, sizeof(eff));
        } else {
            snprintf(eff, sizeof(eff), "НЕТ");
        }
        nl = wrap_effect_items(eff, 37 - pchars - 1, 37, lines, 2);
        eh = nl * 9 + 5;
        fb_rect(e, 4, ey, 232, eh, EMU_COL_DARK);
        fb_frame(e, 4, ey, 232, eh, EMU_COL_FG_DIM);
        fb_text(e, 8, ey + 3, pref, EMU_COL_GOLD, 1);
        if (nl > 0) {
            fb_text(e, 8 + (pchars + 1) * 6, ey + 3, lines[0], EMU_COL_STEEL, 1);
        }
        for (i = 1; i < nl; i++) {
            fb_text(e, 8, ey + 3 + i * 9, lines[i], EMU_COL_STEEL, 1);
        }
        buff_y = ey + eh + 3;
    }
    if (buff_line != NULL) {
        fb_text_max(e, 4, buff_y, buff_line, EMU_COL_GOLD, 1, 38);
    }

    /* Кнопка «[B] В БОЙ» и подсказка. */
    fb_frame(e, 78, 212, 84, 14,
             (e->loadout_row == 3) ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
    fb_text_center(e, 215, "[B] В БОЙ",
                   (e->loadout_row == 3)
                       ? (blink ? EMU_COL_GOLD_BRIGHT : EMU_COL_GOLD)
                       : EMU_COL_FG,
                   1);
    fb_text_center(e, 229, EMU_HINT_SUB,
                   color_shade(EMU_COL_FG, 70), 1);
    render_toast(e);
}

/* T-0107: плашка старта волны — полоса на полэкрана во всю ширину (y 62..178):
 * чёрный фон, золотые линии сверху/снизу, заголовок крупно (2×): «КСЕНОСЫ
 * АТАКУЮТ» (первая волна) / «ВОЛНА N — ОХОТА»; подсказка «[C] ПРОДОЛЖИТЬ» —
 * отдельной строкой внизу экрана, не внутри плашки. */
static void render_wave_plaque(Emu *e)
{
    const char *title = (e->map_pause_title != NULL) ? e->map_pause_title : "";
    const char *hint = (e->map_pause_hint != NULL) ? e->map_pause_hint
                                                   : EMU_PLAQUE_HINT_CONTINUE;
    int phase = ((int)(e->now_ms / 500.0)) & 1;

    fb_rect(e, 0, 62, EMU_W, 116, EMU_COL_BG);
    fb_rect(e, 0, 62, EMU_W, 2, EMU_COL_GOLD);
    fb_rect(e, 0, 176, EMU_W, 2, EMU_COL_GOLD);
    fb_rect(e, 0, 64, EMU_W, 1, color_shade(EMU_COL_GOLD, 45));
    fb_rect(e, 0, 175, EMU_W, 1, color_shade(EMU_COL_GOLD, 45));
    fb_text_center(e, 108, title, EMU_COL_RED_BRIGHT, 2);
    /* нижняя строка экрана: на паузе волны — только подсказка (HUD-строку
     * таймера/цели не рисуем, чтобы текст не налезал). */
    fb_rect(e, 0, 223, EMU_W, 17, EMU_COL_BG);
    fb_text_center(e, 227, hint, phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG, 1);
}

/* T-0087: плашка взаимодействия поверх замороженной карты — рамка/фон как у
 * окон «НОВЫЙ РАНГ»/карточки события, крупный заголовок по центру, внизу
 * [B] ПРОДОЛЖИТЬ (или [B] ОТКРЫТЬ у закрытой гермодвери). */
static void render_map_plaque(Emu *e)
{
    char lines[3][EMU_TEXT_MAX];
    int nl = 0;
    int i;
    int phase = ((int)(e->now_ms / 500.0)) & 1;
    const char *title = (e->map_pause_title != NULL) ? e->map_pause_title : "";
    const char *sub = (e->map_pause_sub != NULL) ? e->map_pause_sub : "";
    const char *hint = (e->map_pause_hint != NULL) ? e->map_pause_hint
                                                   : EMU_PLAQUE_HINT_CONTINUE;

    if (e->map_pause_kind == EMU_PLAQUE_WAVE) {
        render_wave_plaque(e); /* T-0107: волна — своя плашка на полэкрана */
        return;
    }

    fb_rect(e, 2, 54, 236, 128, EMU_COL_BG);
    fb_frame(e, 4, 56, 232, 124, EMU_COL_GOLD);
    fb_frame(e, 8, 60, 224, 116, EMU_COL_FG_DIM);
    emu_wrap_text(title, 17, lines, 3, &nl);
    for (i = 0; i < nl && i < 3; i++) {
        fb_text_center(e, 76 + i * 18, lines[i], EMU_COL_GOLD_BRIGHT, 2);
    }
    if (sub[0] != '\0') {
        fb_text_center(e, 132, sub, EMU_COL_WHITE, 1);
    }
    fb_text_center(e, 158, hint, phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
}

/* T-0096: тайл карты с границами (вне карты — стена, чтобы контур замыкался). */
static char map_tile_safe(const wah_walk *w, int x, int y)
{
    if (w == NULL || w->def == NULL || w->def->rows == NULL) {
        return '#';
    }
    if (x < 0 || y < 0 || x >= (int)w->def->width || y >= (int)w->def->height) {
        return '#';
    }
    return w->def->rows[y * (int)w->def->width + x];
}

static void render_map(Emu *e)
{
    const wah_map_def *def = e->walk.def;
    const int T = WAH_MAP_TILE;
    const uint16_t col_wall = EMU_COL_FG;
    const uint16_t col_door = EMU_COL_GOLD_BRIGHT;
    int tx0;
    int ty0;
    int x;
    int y;
    int i;
    int fx;
    int fy;

    fb_clear(e, EMU_COL_BG);
    if (def == NULL) {
        return;
    }
    tx0 = e->walk.cam_x / T;
    ty0 = e->walk.cam_y / T;
    /* T-0096: 16x16 тайлов (15x15 + запас на дробный сдвиг камеры). */
    for (y = 0; y < WAH_MAP_VIEW + 1; y++) {
        for (x = 0; x < WAH_MAP_VIEW + 1; x++) {
            int mx = tx0 + x;
            int my = ty0 + y;
            int sx = mx * T - e->walk.cam_x;
            int sy = my * T - e->walk.cam_y;
            char t;

            if (mx < 0 || my < 0 || mx >= (int)def->width || my >= (int)def->height) {
                continue;
            }
            t = wah_walk_tile(&e->walk, mx, my);
            if (t == '#') {
                continue; /* T-0096: стены — зелёные линии по границам пола, не квадраты */
            }
            /* T-0096: пол — тёмная заливка без рамок-панелей. */
            fb_rect(e, sx, sy, T, T, EMU_COL_DARK);
            /* T-0096: контур — линия 2px по границе пола и стены/вне карты. */
            if (map_tile_safe(&e->walk, mx, my - 1) == '#') {
                fb_rect(e, sx, sy, T, 2, col_wall);
            }
            if (map_tile_safe(&e->walk, mx, my + 1) == '#') {
                fb_rect(e, sx, sy + T - 2, T, 2, col_wall);
            }
            if (map_tile_safe(&e->walk, mx - 1, my) == '#') {
                fb_rect(e, sx, sy, 2, T, col_wall);
            }
            if (map_tile_safe(&e->walk, mx + 1, my) == '#') {
                fb_rect(e, sx + T - 2, sy, 2, T, col_wall);
            }
            if (t == '+' && wah_walk_door_at(&e->walk, mx, my) >= 0) {
                /* T-0100: в миссиях дверей нет — '+' без двери рисуется полом. */
                /* T-0096: дверь — створ по проёму (закрытая яркая/заливкой, открытая — рамка). */
                int closed = wah_walk_door_closed(&e->walk, mx, my);
                int wn = map_tile_safe(&e->walk, mx, my - 1) == '#';
                int ws = map_tile_safe(&e->walk, mx, my + 1) == '#';
                int ww = map_tile_safe(&e->walk, mx - 1, my) == '#';
                int we = map_tile_safe(&e->walk, mx + 1, my) == '#';
                uint16_t dc = closed ? col_door : color_shade(col_door, 60);
                if (ww && we) {
                    /* стены слева/справа — проход север-юг, створ горизонтальный */
                    if (closed) {
                        fb_rect(e, sx + 1, sy + T / 2 - 2, T - 2, 4, dc);
                    } else {
                        fb_frame(e, sx + 1, sy + T / 2 - 2, T - 2, 4, dc);
                    }
                } else if (wn && ws) {
                    /* стены сверху/снизу — проход запад-восток, створ вертикальный */
                    if (closed) {
                        fb_rect(e, sx + T / 2 - 2, sy + 1, 4, T - 2, dc);
                    } else {
                        fb_frame(e, sx + T / 2 - 2, sy + 1, 4, T - 2, dc);
                    }
                } else {
                    /* неоднозначно — квадрат 8x8 в центре створа */
                    if (closed) {
                        fb_rect(e, sx + 4, sy + 4, 8, 8, dc);
                    } else {
                        fb_frame(e, sx + 4, sy + 4, 8, 8, dc);
                    }
                }
            } else if (t == '!' && e->mission.goal == WAH_GOAL_SEAL_EXIT &&
                       !e->mission.sealed) {
                /* T-0107: золотой крест-улей — только в миссии «запечатать улей»,
                 * пока улей не запечатан; в остальных миссиях это мусорный маркер. */
                fb_rect(e, sx + 7, sy + 2, 2, 12, EMU_COL_GOLD_BRIGHT);
                fb_rect(e, sx + 2, sy + 7, 12, 2, EMU_COL_GOLD_BRIGHT);
            }
            /* T-0107: '^' (опасность) в миссиях ничего не делает — не рисуем. */
        }
    }
    /* Зоны кампании (только campaign: true — TZ_V6 §T-0081). */
    for (i = 0; i < (int)def->zone_count; i++) {
        uint16_t zc = (def->zones[i].kind == WAH_MAP_ZONE_EXIT)
                          ? (wah_mission_exit_open(&e->mission) ? EMU_COL_GOLD_BRIGHT
                                                                : color_shade(EMU_COL_GOLD, 45))
                          : color_shade(EMU_COL_GOLD, 55);
        map_draw_zone(e, &def->zones[i], e->walk.cam_x, e->walk.cam_y, zc);
    }
    /* Объекты/цели — маркеры-ромбы (T-0083: цели миссии ярко, взятые гаснут).
     * T-0105: рисуются только цели (основные объекты) и цели-точки. */
    for (i = 0; i < (int)def->object_count; i++) {
        int target = (e->mission.goal == WAH_GOAL_MARKERS_EXIT &&
                      i < (int)e->mission.markers_need) ||
                     (e->mission.goal == WAH_GOAL_OBJECT_EXIT && i == 0);
        int ox;
        int oy;

        if (!target) {
            continue; /* T-0105/T-0107: декоративные объекты не рисуем */
        }
        ox = (int)def->objects[i].x * T + T / 2 - e->walk.cam_x;
        oy = (int)def->objects[i].y * T + T / 2 - e->walk.cam_y;
        if (wah_mission_object_taken(&e->mission, i)) {
            continue; /* взят */
        }
        map_draw_diamond(e, ox, oy, EMU_COL_GOLD_BRIGHT);
    }
    /* T-0105: цели-точки — ОСМОТРЕТЬ ромбом, терминал — рамка с лампой
     * (ВКЛЮЧИТЬ — зелёная, ОТКЛЮЧИТЬ — серая); выполненные не рисуем. */
    for (i = 0; i < (int)e->mission.goal_point_count; i++) {
        int ox;
        int oy;
        uint8_t gt;

        if (e->mission.goal_point_done[i]) {
            continue;
        }
        ox = (int)e->mission.goal_point_x[i] * T + T / 2 - e->walk.cam_x;
        oy = (int)e->mission.goal_point_y[i] * T + T / 2 - e->walk.cam_y;
        gt = e->mission.goal_point_type[i];
        if (gt == WAH_GOAL_POINT_EXAMINE) {
            map_draw_diamond(e, ox, oy, EMU_COL_GOLD_BRIGHT);
        } else {
            uint16_t lamp = (gt == WAH_GOAL_POINT_SWITCH_ON) ? EMU_COL_FG
                                                            : EMU_COL_STEEL;
            fb_frame(e, ox - 5, oy - 4, 10, 8, EMU_COL_GOLD_BRIGHT);
            fb_rect(e, ox - 2, oy - 1, 4, 3, lamp);
        }
    }
    /* T-0140 (TZ_V9 §2): после ОСМОТРЕТЬ метка следующей цели — пульс
     * (мигающая белая рамка) на точке goal_mark, пока она не выполнена. */
    if (e->mission.goal_mark < e->mission.goal_point_count &&
        !e->mission.goal_point_done[e->mission.goal_mark] &&
        (((int)(e->now_ms / 300.0)) & 1) == 0) {
        int mx = (int)e->mission.goal_point_x[e->mission.goal_mark] * T + T / 2 -
                 e->walk.cam_x;
        int my = (int)e->mission.goal_point_y[e->mission.goal_mark] * T + T / 2 -
                 e->walk.cam_y;

        fb_frame(e, mx - 7, my - 6, 15, 13, EMU_COL_WHITE);
    }
    /* T-0115: статические def->aliens (маркеры карты без функции) не рисуем —
     * только живые генокрады миссии (враги). */
    for (i = 0; i < (int)e->mission.mob_count; i++) {
        int ax;
        int ay;
        if (!e->mission.mobs[i].alive) {
            continue;
        }
        ax = (int)e->mission.mobs[i].x * T + T / 2 - e->walk.cam_x;
        ay = (int)e->mission.mobs[i].y * T + T / 2 - e->walk.cam_y;
        fb_fill_circle(e, ax, ay, 3, EMU_COL_PURPLE);
    }
    /* T-0143: Патриарх в зале — крупная фиолетовая плитка с золотой рамкой. */
    if (e->mission.patriarch_spawned &&
        e->mission.patriarch.state != WAH_PAT_DEAD) {
        int px = (int)e->mission.pat_x * T + T / 2 - e->walk.cam_x;
        int py = (int)e->mission.pat_y * T + T / 2 - e->walk.cam_y;

        fb_rect(e, px - 6, py - 6, 13, 13, EMU_COL_PURPLE);
        fb_frame(e, px - 6, py - 6, 13, 13, EMU_COL_GOLD_BRIGHT);
        map_draw_diamond(e, px, py, EMU_COL_RED_BRIGHT);
    }
    /* Боец — спрайт «Кровавый Ангел вид сверху» (T-0107), 16×16, 4 направления. */
    fx = wah_walk_px_x(&e->walk) - e->walk.cam_x;
    fy = wah_walk_px_y(&e->walk) - e->walk.cam_y;
    map_draw_marine(e, fx, fy, (int)e->walk.dir);

    /* T-0084: луч выстрела и подсказка окна [B]. */
    if (e->battle.shot_flash_ms > 0.0 && e->battle.shot_x >= 0 && e->battle.shot_y >= 0) {
        int tx = (int)e->battle.shot_x * T + T / 2 - e->walk.cam_x;
        int ty = (int)e->battle.shot_y * T + T / 2 - e->walk.cam_y;
        fb_line(e, fx, fy, tx, ty, EMU_COL_GOLD_BRIGHT);
    }
    /* T-0102: подсказка блока в ближнем бою/засаде — внизу строка «[B] - БЛОК»
     * и полоска окна 0.4 с (заполняется к окну / мигает в окне); над бойцом
     * статус: ЖДИ ОКНО -> ЖМИ [B]! -> УКУС. */
    {
        int hint = emu_melee_hint_state(e);

        if (hint != 0) {
            const char *st;
            uint16_t sc;
            uint16_t bc;
            double frac;
            int blink = ((int)(e->now_ms / 90.0)) & 1;
            int w;
            int tx;
            int ty;

            if (hint == 2) {
                st = "ЖМИ [B]!";
                sc = blink ? EMU_COL_WHITE : EMU_COL_RED_BRIGHT;
                bc = blink ? EMU_COL_WHITE : EMU_COL_RED_BRIGHT;
                frac = e->battle.parry_ms / WAH_BATTLE_PARRY_MS;
            } else if (hint == 3) {
                st = "УКУС";
                sc = EMU_COL_RED_BRIGHT;
                bc = EMU_COL_RED_BRIGHT;
                frac = 0.0;
            } else {
                st = "ЖДИ ОКНО";
                sc = EMU_COL_GOLD_BRIGHT;
                bc = EMU_COL_GOLD;
                frac = wah_battle_melee_wait_frac(&e->battle, &e->mission,
                                                  (int)e->walk.x, (int)e->walk.y);
            }
            if (frac < 0.0) {
                frac = 0.0;
            }
            if (frac > 1.0) {
                frac = 1.0;
            }
            w = emu_utf8_chars(st) * 6;
            tx = fx - w / 2;
            ty = fy - 18;
            if (tx < 2) {
                tx = 2;
            }
            if (tx > EMU_W - w - 2) {
                tx = EMU_W - w - 2;
            }
            if (ty < 30) {
                ty = fy + 10;
            }
            if (ty > 190) {
                ty = 190;
            }
            fb_rect(e, tx - 2, ty - 1, w + 4, 9, EMU_COL_BG);
            fb_text(e, tx, ty, st, sc, 1);
            fb_rect(e, 0, 194, EMU_W, 16, EMU_COL_BG);
            fb_text(e, 3, 197, "[B] - БЛОК",
                    (hint == 2) ? sc : EMU_COL_STEEL, 1);
            fb_rect(e, 78, 199, 158, 7, EMU_COL_PANEL);
            fb_frame(e, 78, 199, 158, 7, color_shade(EMU_COL_FG, 45));
            fb_rect(e, 79, 200, (int)(156.0 * frac), 5, bc);
        }
    }
    /* T-0144/T-0148: прицел-ползунок ручной стрельбы — по центру экрана по
     * горизонтали, на 24 px ниже спрайта бойца (TZ_V10 §1B, правка 29.12:
     * было в нижней плашке); только при цели в LOS/радиусе (в мили-зоне
     * ползунка нет, там окно [B]). */
    if (wah_battle_aim_active(&e->battle) && !e->battle.parry_active) {
        double pos = wah_battle_aim_pos(&e->battle);
        double ideal = wah_battle_aim_ideal_pct(&e->battle);
        const int bw = 120;               /* шкала 0..100 % */
        const int bx0 = (EMU_W - bw) / 2; /* 60: центр шкалы = центр экрана */
        int sy = fy + 8 + 24;             /* 24 px ниже спрайта (TZ: 20–30) */
        int iw = (int)(ideal * (double)bw / 100.0);
        int bx = bx0 + (int)(pos * (double)bw / 100.0);
        uint16_t mc = (pos >= 50.0 - ideal && pos <= 50.0 + ideal)
                          ? EMU_COL_WHITE : EMU_COL_GOLD_BRIGHT;

        if (sy < 36) {
            sy = 36;
        }
        if (sy > 192) {
            sy = 192;
        }
        fb_rect(e, bx0, sy, bw, 9, EMU_COL_PANEL);
        fb_frame(e, bx0, sy, bw, 9, color_shade(EMU_COL_FG, 45));
        /* окно ИДЕАЛА (|pos-50| <= ideal) — зелёная зона вокруг центра */
        fb_rect(e, EMU_W / 2 - iw, sy + 2, iw * 2, 5, EMU_COL_FG_DIM);
        /* метка центра (50 %) */
        fb_rect(e, EMU_W / 2, sy - 2, 1, 13, EMU_COL_GOLD_BRIGHT);
        /* бегунок */
        fb_rect(e, bx - 1, sy - 1, 3, 11, mc);
        /* подсказка клавиши в нижней плашке (сам ползунок — над бойцом) */
        fb_rect(e, 0, 194, EMU_W, 16, EMU_COL_BG);
        fb_text(e, 3, 197, "[B] ОГОНЬ", EMU_COL_STEEL, 1);
    }

    /* T-0110: рамка-когитатор (вариант A) поверх карты/боя, до HUD.
     * Альфа исходника бинарная (0/255): прозрачный индекс пропускаем — окно
     * 31..209 остаётся картой, бордюр перекрывает края экрана. */
    draw_frame_gothic_a(e);

    /* T-0084: полоса жара / перегрева / охлаждения. */
    {
        char lb[24];
        int hpct = wah_battle_heat_pct(&e->battle);
        double hfrac;
        uint16_t hcol;

        fb_rect(e, 0, 211, EMU_W, 12, EMU_COL_BG);
        if (e->battle.overheat_ms > 0.0) {
            snprintf(lb, sizeof(lb), "ПЕРЕГРЕВ %.1f", e->battle.overheat_ms / 1000.0);
            hfrac = e->battle.overheat_ms / WAH_BATTLE_OVERHEAT_MS;
            hcol = EMU_COL_RED_BRIGHT;
        } else if (e->battle.cooling) {
            snprintf(lb, sizeof(lb), "ОХЛАДИТЬ %d", hpct);
            hfrac = (double)hpct / WAH_BATTLE_HEAT_MAX;
            hcol = EMU_COL_BLUE;
        } else {
            snprintf(lb, sizeof(lb), "ЖАР %d", hpct);
            hfrac = (double)hpct / WAH_BATTLE_HEAT_MAX;
            hcol = (hpct >= 75) ? EMU_COL_RED_BRIGHT
                                : (hpct >= 50) ? EMU_COL_GOLD : EMU_COL_FG;
        }
        if (hfrac < 0.0) {
            hfrac = 0.0;
        }
        if (hfrac > 1.0) {
            hfrac = 1.0;
        }
        fb_text(e, 3, 213, lb, hcol, 1);
        fb_rect(e, 86, 215, 151, 4, EMU_COL_PANEL);
        fb_rect(e, 86, 215, (int)(151.0 * hfrac), 4, hcol);
    }

    /* T-0100: HUD — слева вверху две строки HP/AR поверх карты.
     * T-0102: третья строка — счётчик волны и фрагов. */
    {
        char lb[32];
        uint16_t mhp = wah_max_hp(&e->g.progress, &e->g.marine);
        uint16_t mar = wah_max_armor(&e->g.progress, &e->g.marine);
        fb_rect(e, 0, 0, 66, 28, EMU_COL_BG);
        /* T-0106: HUD — текущее/макс HP и AR. */
        snprintf(lb, sizeof(lb), "HP %u/%u", (unsigned)e->g.marine.hp,
                 (unsigned)mhp);
        fb_text(e, 3, 2, lb,
                (e->g.marine.hp <= 25u) ? EMU_COL_RED_BRIGHT : EMU_COL_WHITE, 1);
        snprintf(lb, sizeof(lb), "AR %u/%u", (unsigned)e->g.marine.armor,
                 (unsigned)mar);
        fb_text(e, 3, 11, lb, EMU_COL_STEEL, 1);
        snprintf(lb, sizeof(lb), "ВОЛНА %u ФРАГИ %u",
                 (unsigned)e->mission.waves_started,
                 (unsigned)e->mission.kills);
        fb_text(e, 3, 20, lb, EMU_COL_GOLD, 1);
    }

    /* T-0143 (TZ_V9 §5): HUD дуэли с Патриархом — HP, комбо, окно [B]
     * (замах -> парирование -> удар) полосой над нижней строкой. */
    if (e->mission.patriarch_spawned &&
        e->mission.patriarch.state != WAH_PAT_WAIT &&
        e->mission.patriarch.state != WAH_PAT_DEAD &&
        !e->mission.mission_done) {
        const wah_patriarch *pp = &e->mission.patriarch;
        char lb[40];
        const char *wl = NULL;
        uint16_t wc = EMU_COL_STEEL;
        double wf = 0.0;
        int hpw = 0;

        fb_rect(e, 96, 0, 144, 30, EMU_COL_BG);
        snprintf(lb, sizeof(lb), "ПАТРИАРХ %d/%d", pp->hp, pp->hp_max);
        fb_text(e, 99, 2, lb, EMU_COL_PURPLE, 1);
        if (pp->hp_max > 0) {
            hpw = (int)((double)pp->hp * 120.0 / (double)pp->hp_max);
        }
        if (hpw < 0) {
            hpw = 0;
        }
        fb_rect(e, 99, 11, 120, 5, EMU_COL_PANEL);
        fb_rect(e, 99, 11, hpw, 5, EMU_COL_PURPLE);
        snprintf(lb, sizeof(lb), "КОМБО x1.%02d Ф%u",
                 wah_patriarch_combo_pct(pp) - 100, (unsigned)pp->phase);
        fb_text(e, 99, 19, lb, EMU_COL_GOLD_BRIGHT, 1);

        switch (pp->state) {
        case WAH_PAT_RHYTHM:
            wl = "РИТМ";
            wc = EMU_COL_STEEL;
            wf = pp->t_ms / wah_patriarch_rhythm_ms(pp);
            break;
        case WAH_PAT_WINDUP:
            wl = "ЗАМАХ";
            wc = EMU_COL_GOLD;
            wf = pp->t_ms / WAH_PATRIARCH_WINDUP_MS;
            break;
        case WAH_PAT_PARRY:
            wl = "[B] ПАРИРОВАТЬ";
            wc = EMU_COL_FG;
            wf = pp->t_ms / WAH_PATRIARCH_PARRY_MS;
            break;
        case WAH_PAT_REPLY:
            wl = "[B] УДАР";
            wc = EMU_COL_RED_BRIGHT;
            wf = pp->t_ms / WAH_PATRIARCH_REPLY_MS;
            break;
        default:
            break;
        }
        if (wl != NULL) {
            if (wf < 0.0) {
                wf = 0.0;
            }
            if (wf > 1.0) {
                wf = 1.0;
            }
            fb_rect(e, 0, 194, EMU_W, 16, EMU_COL_BG);
            fb_text(e, 3, 197, wl, wc, 1);
            fb_rect(e, 96, 199, 120, 6, EMU_COL_PANEL);
            fb_rect(e, 96, 199, (int)(120.0 * wf), 6, wc);
        }
    }

    /* T-0083/T-0100: HUD — низ: ЭВАК mm:ss, цель (динамически) и фаза волны. */
    {
        char line[64];
        char right[24];
        double frac = 1.0;
        uint16_t bar_col = EMU_COL_FG;
        /* T-0140 (TZ_V9 §2): таймера-стены нет — в HUD шкала ТРЕВОГА 0..100. */
        double alarm = (e->mission.alarm > 0.0) ? e->mission.alarm : 0.0;
        int aval = (int)(alarm + 0.5);

        fb_rect(e, 0, 223, EMU_W, 17, EMU_COL_BG);
        right[0] = '\0';
        if (e->mission.failed) {
            snprintf(line, sizeof(line), "ВРЕМЯ ВЫШЛО — УЛЕЙ ПРОСНУЛСЯ");
            frac = 0.0;
            bar_col = EMU_COL_RED_BRIGHT;
        } else if (e->mission.mission_done) {
            snprintf(line, sizeof(line), "МИССИЯ ВЫПОЛНЕНА");
            frac = 1.0;
            bar_col = EMU_COL_GOLD_BRIGHT;
        } else {
            if (wah_mission_exit_open(&e->mission)) {
                snprintf(line, sizeof(line), "ТРЕВОГА %u ВЫХОД ОТКРЫТ",
                         (unsigned)aval);
            } else {
                /* T-0105: HUD целей — ЦЕЛИ k/N (точки + основная цель).
                 * T-0113: кратко лорное имя следующей невыполненной точки. */
                const char *hud = NULL;
                int gi;

                for (gi = 0; gi < (int)e->mission.goal_point_count; gi++) {
                    if (!e->mission.goal_point_done[gi]) {
                        const wah_goal_lore *gl =
                            wah_mission_goal_lore((int)e->mission.mission_no,
                                                  (int)e->mission.goal_point_type[gi]);
                        if (gl != NULL) {
                            hud = gl->hud;
                        }
                        break;
                    }
                }
                if (hud != NULL) {
                    snprintf(line, sizeof(line), "ТРЕВОГА %u ЦЕЛИ %u/%u %s",
                             (unsigned)aval,
                             (unsigned)wah_mission_objectives_done(&e->mission),
                             (unsigned)wah_mission_objectives_total(&e->mission),
                             hud);
                } else {
                    snprintf(line, sizeof(line), "ТРЕВОГА %u ЦЕЛИ %u/%u",
                             (unsigned)aval,
                             (unsigned)wah_mission_objectives_done(&e->mission),
                             (unsigned)wah_mission_objectives_total(&e->mission));
                }
            }
            if (e->mission.phase == WAH_WAVE_SPAWN ||
                e->mission.phase == WAH_WAVE_HUNT) {
                snprintf(right, sizeof(right), "%s %u/%u",
                         (e->mission.phase == WAH_WAVE_SPAWN) ? "СПАВН" : "ОХОТА",
                         (unsigned)e->mission.wave_spawned,
                         (unsigned)e->mission.wave_total);
                bar_col = EMU_COL_RED_BRIGHT;
            } else if (e->mission.phase == WAH_WAVE_CLEAR) {
                snprintf(right, sizeof(right), "%s", "ЗАЧИСТКА");
                bar_col = EMU_COL_STEEL;
            } else if (e->mission.phase == WAH_WAVE_BREATHE) {
                snprintf(right, sizeof(right), "%s", "ВЫДОХ");
                bar_col = EMU_COL_STEEL;
            }
            frac = alarm / 100.0;
            if (aval >= 70) {
                bar_col = EMU_COL_RED_BRIGHT;
            } else if (aval >= 40 && bar_col == EMU_COL_FG) {
                bar_col = EMU_COL_GOLD_BRIGHT;
            }
        }
        if (frac < 0.0) {
            frac = 0.0;
        }
        if (frac > 1.0) {
            frac = 1.0;
        }
        fb_text(e, 3, 226, line, EMU_COL_WHITE, 1);
        if (right[0] != '\0') {
            fb_text_right(e, 237, 226, right, EMU_COL_GOLD_BRIGHT, 1);
        }
        fb_rect(e, 0, 236, EMU_W, 4, EMU_COL_PANEL);
        fb_rect(e, 0, 236, (int)((double)EMU_W * frac), 4, bar_col);
    }
    if (e->now_ms < e->dmg_flash_until_ms) {
        /* T-0102: красная вспышка экрана при уроне (~200 мс). */
        double left = e->dmg_flash_until_ms - e->now_ms;

        fb_blend_red(e, (left > EMU_DMG_FLASH_MS / 2.0) ? 45 : 25);
    }
    if (e->map_pause) {
        render_map_plaque(e); /* T-0087: пауза + плашка взаимодействия */
    }
}

/* T-0130: рамка «вложенного экрана» и короткая шторка перехода. */
static void render_nested_frame(Emu *e)
{
    uint16_t c = EMU_COL_GOLD;

    if (emu_nav_depth(e) == 0) {
        return;
    }
    /* рамка вложенного экрана: снизу и по краям шапки (крошки уже с золотой рамкой) */
    fb_rect(e, 0, 207, EMU_W, 1, c);
}

static void render_nav_curtain(Emu *e)
{
    double t;
    int h;

    if (!emu_nav_anim_active(e)) {
        return;
    }
    t = (e->now_ms - e->nav_anim_start_ms) / EMU_NAV_ANIM_MS;
    if (t < 0.0) {
        t = 0.0;
    }
    if (t > 1.0) {
        t = 1.0;
    }
    h = (int)((double)EMU_H * (1.0 - t));
    if (h <= 0) {
        return;
    }
    if (e->nav_anim_dir > 0) {
        /* вход в подэкран: шторка уходит вверх, край — золотом */
        fb_rect(e, 0, 0, EMU_W, h, EMU_COL_BG);
        if (h < EMU_H) {
            fb_rect(e, 0, h, EMU_W, 1, EMU_COL_GOLD_BRIGHT);
        }
    } else {
        /* выход назад: шторка поднимается снизу */
        fb_rect(e, 0, EMU_H - h, EMU_W, h, EMU_COL_BG);
        if (h < EMU_H) {
            fb_rect(e, 0, EMU_H - h - 1, EMU_W, 1, EMU_COL_GOLD_BRIGHT);
        }
    }
}

static void render_nav_overlay(Emu *e)
{
    render_nested_frame(e);
    render_nav_curtain(e);
}

void emu_render(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->g.state == ST_SLEEP) {
        fb_clear(e, EMU_RGB565(0, 0, 0));
        return;
    }
    if (e->mission_menu_active) {
        /* T-0088: экран выбора миссии кампании. */
        render_mission_menu(e);
        render_nav_overlay(e);
        apply_brightness(e);
        return;
    }
    if (e->loadout_active) {
        /* T-0085: экран СБОР перед миссией. */
        render_loadout(e);
        render_nav_overlay(e);
        apply_brightness(e);
        return;
    }
    if (e->mission_brief_active) {
        /* T-0105: брифинг миссии (после выбора, до СБОРа/старта). */
        render_mission_brief(e);
        render_nav_overlay(e);
        apply_brightness(e);
        return;
    }
    if (e->map_active) {
        if (e->map_results) {
            /* T-0101: экран итогов миссии поверх замороженной карты. */
            render_map_results(e);
            apply_brightness(e);
            return;
        }
        /* T-0082: слой ходьбы по карте поверх fsm. */
        render_map(e);
        apply_brightness(e);
        return;
    }
    if (e->g.state == ST_BOOT) {
        render_boot(e);
        apply_brightness(e);
        return;
    }
    if (e->splash_active) {
        /* T-0058: заставка «ВЫСАДКА» — отдельный слой поверх 2/7, до старта миссии. */
        render_splash(e);
        apply_brightness(e);
        return;
    }
    if (e->rankup_active) {
        /* T-0079b: окно «НОВЫЙ РАНГ» поверх сводки. */
        render_rankup(e);
        apply_brightness(e);
        return;
    }
    if (e->card_active) {
        render_event_card(e);
        apply_brightness(e);
        return;
    }
    switch (e->g.state) {
    case ST_TITLE:
        render_title(e);
        break;
    case ST_MAIN:
        switch (e->page) {
        case EMU_PAGE_BRIDGE:
            render_bridge(e);
            break;
        case EMU_PAGE_SORTIE:
            render_sortie(e);
            break;
        case EMU_PAGE_RITUAL:
            render_ritual(e);
            break;
        case EMU_PAGE_RELIQUARY:
            render_reliquary(e);
            break;
        case EMU_PAGE_CHRONICLE:
            render_chronicle(e);
            break;
        case EMU_PAGE_COGITATOR:
            render_cogitator(e);
            break;
        default:
            render_bridge(e);
            break;
        }
        break;
    case ST_LIST:
        switch (e->page) {
        case EMU_PAGE_BRIDGE:
            /* T-0130: подэкран Досье на Мостике. */
            if (e->dossier_open) {
                render_dossier(e);
            } else {
                render_bridge(e);
            }
            break;
        case EMU_PAGE_SORTIE:
            render_sortie(e);
            break;
        case EMU_PAGE_RITUAL:
            render_ritual(e);
            break;
        case EMU_PAGE_RELIQUARY:
            render_reliquary(e);
            break;
        case EMU_PAGE_CHRONICLE:
            render_chronicle(e);
            break;
        case EMU_PAGE_COGITATOR:
            render_cogitator(e);
            break;
        default:
            render_bridge(e);
            break;
        }
        break;
    case ST_ORDER:
        render_order(e);
        break;
    case ST_SORTIE:
        render_radar(e);
        break;
    case ST_RESULT:
        render_result(e);
        break;
    case ST_DEATH:
        render_death(e);
        break;
    case ST_BURIAL:
        render_burial(e);
        break;
    case ST_DEATH_COMPANY:
        render_death_company(e);
        break;
    case ST_MEMORIAL:
        render_memorial(e);
        break;
    case ST_NEW_RECRUIT:
        render_new_recruit(e);
        break;
    case ST_PATROL_AWAY:
        render_patrol_away(e);
        break;
    default:
        fb_clear(e, EMU_COL_BG);
        break;
    }
    if (e->g.state != ST_SORTIE && e->now_ms < e->toast_until_ms) {
        render_toast(e);
    }
    if (e->patrol_cancel_confirm) {
        render_patrol_cancel_confirm(e); /* T-0131: подтверждение отзыва патруля */
    }
    render_nav_overlay(e);
    apply_brightness(e);
}

void emu_save_bmp(const Emu *e, const char *path)
{
    FILE *fp;
    unsigned char header[54];
    unsigned char row[EMU_W * 3];
    int x;
    int y;
    uint32_t row_size = EMU_W * 3u;
    uint32_t img_size = row_size * (uint32_t)EMU_H;
    uint32_t file_size = 54u + img_size;

    if (e == NULL || path == NULL) {
        return;
    }
    fp = fopen(path, "wb");
    if (fp == NULL) {
        return;
    }
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    header[2] = (unsigned char)(file_size & 0xFFu);
    header[3] = (unsigned char)((file_size >> 8) & 0xFFu);
    header[4] = (unsigned char)((file_size >> 16) & 0xFFu);
    header[5] = (unsigned char)((file_size >> 24) & 0xFFu);
    header[10] = 54u;
    header[14] = 40u;
    header[18] = (unsigned char)(EMU_W & 0xFF);
    header[19] = (unsigned char)((EMU_W >> 8) & 0xFF);
    header[22] = (unsigned char)(EMU_H & 0xFF);
    header[23] = (unsigned char)((EMU_H >> 8) & 0xFF);
    header[26] = 1u;
    header[28] = 24u;
    header[34] = (unsigned char)(img_size & 0xFFu);
    header[35] = (unsigned char)((img_size >> 8) & 0xFFu);
    header[36] = (unsigned char)((img_size >> 16) & 0xFFu);
    header[37] = (unsigned char)((img_size >> 24) & 0xFFu);
    fwrite(header, 1u, 54u, fp);
    for (y = EMU_H - 1; y >= 0; y--) {
        for (x = 0; x < EMU_W; x++) {
            uint16_t p = e->fb[y * EMU_W + x];
            int r = (int)((p >> 11) & 31u) * 8;
            int g = (int)((p >> 5) & 63u) * 4;
            int b = (int)(p & 31u) * 8;
            row[x * 3 + 0] = (unsigned char)b;
            row[x * 3 + 1] = (unsigned char)g;
            row[x * 3 + 2] = (unsigned char)r;
        }
        fwrite(row, 1u, row_size, fp);
    }
    fclose(fp);
}
