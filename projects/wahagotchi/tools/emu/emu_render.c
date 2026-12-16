#include "emu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets_data.h"
#include "combat.h"
#include "content.h"
#include "events.h"
#include "font6x8.h"
#include "tick.h"

#define RGB565(r, g, b) \
    ((uint16_t)((((unsigned)(r) & 0xF8u) << 8) | (((unsigned)(g) & 0xFCu) << 3) | \
                ((unsigned)(b) >> 3)))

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

/* ==== Ассеты этапа 6: blit 4bpp-индексированных картинок из assets_data.c ==== */
static void asset_px(Emu *e, const WahAssetImage *img, int dx, int dy, int clip_y0,
                     int clip_y1, int dim)
{
    int x, y;
    int stride = (img->w + 1) / 2;

    for (y = 0; y < (int)img->h; y++) {
        int py = dy + y;
        const uint8_t *src;
        if (py < clip_y0 || py > clip_y1 || py < 0 || py >= EMU_H) {
            continue;
        }
        src = img->pixels + (size_t)y * (size_t)stride;
        for (x = 0; x < (int)img->w; x++) {
            int px = dx + x;
            uint8_t idx;
            uint16_t c;
            if (px < 0 || px >= EMU_W) {
                continue;
            }
            idx = (x & 1) ? (uint8_t)(src[x >> 1] & 0x0Fu) : (uint8_t)(src[x >> 1] >> 4);
            if (idx == img->transparent) {
                continue;
            }
            c = img->palette[idx];
            if (dim) {
                /* приглушение фона до ~25 % яркости, чтобы радар читался */
                c = (uint16_t)((((c >> 1) & 0x7BEFu) >> 1) & 0x7BEFu);
            }
            e->fb[py * EMU_W + px] = c;
        }
    }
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

static void fb_hline(Emu *e, int x0, int x1, int y, uint16_t color)
{
    int x;
    for (x = x0; x <= x1; x++) {
        fb_px(e, x, y, color);
    }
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

static void fb_blend(Emu *e, int x, int y, int w, int h, uint16_t color, int alpha)
{
    int i;
    int j;
    int cr = (int)((color >> 11) & 31u) * 8;
    int cg = (int)((color >> 5) & 63u) * 4;
    int cb = (int)(color & 31u) * 8;

    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    for (j = y; j < y + h; j++) {
        if (j < 0 || j >= EMU_H) {
            continue;
        }
        for (i = x; i < x + w; i++) {
            uint16_t p;
            int r;
            int g;
            int b;
            int nr;
            int ng;
            int nb;
            if (i < 0 || i >= EMU_W) {
                continue;
            }
            p = e->fb[j * EMU_W + i];
            r = (int)((p >> 11) & 31u) * 8;
            g = (int)((p >> 5) & 63u) * 4;
            b = (int)(p & 31u) * 8;
            nr = (r * (255 - alpha) + cr * alpha) / 255;
            ng = (g * (255 - alpha) + cg * alpha) / 255;
            nb = (b * (255 - alpha) + cb * alpha) / 255;
            e->fb[j * EMU_W + i] = RGB565(nr, ng, nb);
        }
    }
}

/* UTF-8. */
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
    case 0x00ABu: /* « */
        return '<';
    case 0x00BBu: /* » */
        return '>';
    case 0x2014u: /* — */
    case 0x2013u: /* – */
    case 0x2212u: /* − */
        return '-';
    case 0x2026u: /* … */
        return '.';
    case 0x00D7u: /* × */
        return 'x';
    case 0x00B7u: /* · */
        return '.';
    case 0x2019u:
        return '\'';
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

void emu_wrap_text(const char *src, int width_chars, char out[][EMU_CARD_TEXT],
                   int max_lines, int *out_lines)
{
    char cur[EMU_CARD_TEXT];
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
        char word[EMU_CARD_TEXT];
        int wb = 0;
        int wc = 0;
        char ch[5];

        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && *p != ' ' && wb < (int)sizeof(word) - 5) {
            const char *before = p;
            uint32_t cp = utf8_next(&p);
            size_t len = (size_t)(p - before);
            (void)cp;
            memcpy(word + wb, before, len);
            wb += (int)len;
            wc++;
        }
        word[wb] = '\0';
        if (*p == ' ') {
            /* p остаётся на пробеле, следующий цикл его пропустит */
        }
        (void)ch;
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

int emu_career_stage_name(const wah_fighter *f, char *out, int cap)
{
    const char *s = "БОЕЦ";
    if (f == NULL) {
        return snprintf(out, (size_t)cap, "%s", s);
    }
    if (f->dreadnought == WAH_DREAD_FURIOSO) {
        s = "ДРЕДНОУТ ФУРИОЗО";
    } else if (f->dreadnought == WAH_DREAD_LIBRARIAN) {
        s = "БИБЛИАРИЙ-ДРЕДНОУТ";
    } else {
        switch (f->career_stage) {
        case 1:
            s = "НЕОФИТ";
            break;
        case 2:
            s = "ТАКТИЧЕСКИЙ ДЕСАНТНИК";
            break;
        case 3:
            if (f->branch == WAH_BRANCH_TERMINATOR) {
                s = "ТЕРМИНАТОР 1-Й РОТЫ";
            } else if (f->branch == WAH_BRANCH_STORMTROOPER) {
                s = "ШТУРМОВИК";
            } else {
                s = "ДЕСАНТНИК ВЕТВИ";
            }
            break;
        case 4:
            s = "САНГВИНАРНАЯ ГВАРДИЯ";
            break;
        default:
            s = "БОЕЦ";
            break;
        }
    }
    return snprintf(out, (size_t)cap, "%s", s);
}

int emu_death_cause_name(uint8_t cause, char *out, int cap)
{
    const char *s;
    switch (cause) {
    case WAH_DEATH_CAUSE_BLACK_RAGE:
        s = "РОТА СМЕРТИ СГОРЕЛА ДОТЛА";
        break;
    case WAH_DEATH_CAUSE_RUBICON:
        s = "РУБИКОН НЕ ПРОЙДЕН";
        break;
    case WAH_DEATH_CAUSE_BOSS:
        s = "ПАЛ В БОЮ С БОССОМ";
        break;
    case WAH_DEATH_CAUSE_MISSION:
        s = "ПАЛ НА ЗАЧИСТКЕ";
        break;
    default:
        s = "ПАЛ ЗА СКИТАЛЕЦ";
        break;
    }
    return snprintf(out, (size_t)cap, "%s", s);
}

/* ==== Заглушки спрайтов и иконок ==== */

/* ==== Спрайты бойца из assets (56 шт.: 4 скина x 14 вариантов) ==== */
static int fighter_face_state(const wah_fighter *f)
{
    if (f->curse.rage >= 60u || f->curse.thirst >= 70u) {
        return 2;
    }
    if (f->curse.thirst >= 40u || f->curse.rage >= 40u) {
        return 1;
    }
    return 0;
}

static const WahAssetImage *fighter_asset(const wah_fighter *f)
{
    int skin = (int)f->skin;
    int var;

    if (skin < 0 || skin >= 4) {
        skin = 0;
    }
    if (f->dreadnought != WAH_DREAD_NONE) {
        var = 13;
    } else if (f->flag_black_rage) {
        var = 12;
    } else {
        int st = (int)f->career_stage;
        if (st < 1) {
            st = 1;
        }
        if (st > 4) {
            st = 4;
        }
        var = (st - 1) * 3 + fighter_face_state(f);
    }
    return &wah_assets_sprites[skin * WAH_SPRITE_VARIANTS + var];
}

static void draw_fighter_sprite(Emu *e, int x, int y)
{
    const WahAssetImage *img = fighter_asset(&e->g.fighter);
    int frame = (int)((e->now_ms / 350.0)) % 4;
    int dy = (frame == 1) ? -2 : ((frame == 3) ? 2 : 0);
    asset_px(e, img, x, y + dy, 0, EMU_H - 1, 0);
}

static const char *const CARE_FOOD[8] = {
    "..####..",
    ".#....#.",
    ".#.##.#.",
    ".#.##.#.",
    "..#..#..",
    "...#.#..",
    "....#...",
    "........"
};
static const char *const CARE_BOLT[8] = {
    "....##..",
    "...##...",
    "..##....",
    ".######.",
    "....##..",
    "...##...",
    "..##....",
    ".##....."
};
static const char *const CARE_SHIELD[8] = {
    ".######.",
    ".#....#.",
    ".#.##.#.",
    ".#.##.#.",
    ".#.##.#.",
    "..#..#..",
    "...##...",
    "....#..."
};
static const char *const CARE_BOOK[8] = {
    ".###.###",
    ".#..#..#",
    ".#..#..#",
    ".#..#..#",
    ".#..#..#",
    ".#..#..#",
    ".###.###",
    "........"
};
static const char *const CARE_DROP[8] = {
    "...#....",
    "...#....",
    "..###...",
    "..#.#...",
    ".##.##..",
    ".#####..",
    ".#####..",
    "..###..."
};
static const char *const CARE_FLAME[8] = {
    "...##...",
    "..###...",
    "..####..",
    ".######.",
    ".##.####",
    ".##.####",
    "..######",
    "...####."
};

static void draw_grid8(Emu *e, int x, int y, const char *const rows[8], uint16_t color)
{
    int r;
    int c;
    for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
            if (rows[r][c] == '#') {
                fb_px(e, x + c, y + r, color);
            }
        }
    }
}

static void draw_care_icon(Emu *e, int idx, int x, int y, uint16_t color)
{
    switch (idx) {
    case 0:
        draw_grid8(e, x, y, CARE_FOOD, color);
        break;
    case 1:
        draw_grid8(e, x, y, CARE_BOLT, color);
        break;
    case 2:
        draw_grid8(e, x, y, CARE_SHIELD, color);
        break;
    case 3:
        draw_grid8(e, x, y, CARE_BOOK, color);
        break;
    case 4:
        draw_grid8(e, x, y, CARE_DROP, color);
        break;
    default:
        draw_grid8(e, x, y, CARE_FLAME, color);
        break;
    }
}

static void draw_menu_icon(Emu *e, uint8_t item, int x, int y, uint16_t c)
{
    int idx = (int)item;
    (void)c;
    if (idx < 0 || idx >= 12) {
        idx = 11;
    }
    asset_px(e, &wah_assets_icons[idx], x, y, 0, EMU_H - 1, 0);
}

static void draw_equip_icon(Emu *e, uint8_t equip, int x, int y, uint16_t c)
{
    int idx = 12 + (int)equip;
    (void)c;
    if (equip > 2u) {
        idx = 12;
    }
    asset_px(e, &wah_assets_icons[idx], x, y, 0, EMU_H - 1, 0);
}

/* ==== Общие элементы ==== */

static void render_topbar(Emu *e)
{
    const wah_game *g = &e->g;
    char buf[40];
    const char *status;
    uint16_t status_col;
    uint32_t day = (uint32_t)(g->tick / 1440u) + 1u;
    uint32_t mins = (uint32_t)(g->tick % 1440u);
    int batt;
    int i;

    fb_rect(e, 0, 0, EMU_W, 24, RGB565(10, 14, 22));
    fb_hline(e, 0, EMU_W - 1, 23, RGB565(55, 68, 88));
    snprintf(buf, sizeof(buf), "Д%u %02u:%02u", (unsigned)day, (unsigned)(mins / 60u),
             (unsigned)(mins % 60u));
    fb_text(e, 4, 3, buf, RGB565(235, 235, 230), 1);

    if (g->fighter.flag_black_rage && g->state != ST_NEW_RECRUIT && g->state != ST_MEMORIAL) {
        status = "РОТА СМЕРТИ";
        status_col = RGB565(255, 65, 60);
    } else if (g->state == ST_RADAR || g->state == ST_AMBUSH) {
        if (g->mission.blip_active) {
            status = "ДОЗОР";
            status_col = RGB565(255, 210, 80);
        } else {
            status = "ЗАЧИСТКА";
            status_col = RGB565(255, 170, 70);
        }
    } else {
        status = "НА БАЗЕ";
        status_col = RGB565(150, 220, 170);
    }
    fb_text(e, 4, 13, status, status_col, 1);

    /* Батарея: e->battery_pct (по умолчанию 100 %, на железе обновляет BSP). */
    fb_frame(e, 212, 4, 20, 9, RGB565(200, 205, 210));
    fb_rect(e, 232, 6, 3, 5, RGB565(200, 205, 210));
    batt = (e->battery_pct * 16 + 50) / 100;
    if (batt < 0) {
        batt = 0;
    }
    if (batt > 16) {
        batt = 16;
    }
    for (i = 0; i < batt; i += 2) {
        fb_rect(e, 214 + i, 6, 1, 5, RGB565(120, 230, 140));
    }

    /* Индикаторы: активная зачистка и новое событие/приказ. */
    if (g->mission.status == WAH_MISSION_ACTIVE) {
        fb_circle(e, 195, 8, 5, RGB565(255, 180, 80));
        fb_px(e, 195, 8, RGB565(255, 180, 80));
    }
    if (g->order_pending || g->urgent_active) {
        if (((int)(e->now_ms / 450.0)) % 2 == 0) {
            fb_rect(e, 181, 6, 4, 4, RGB565(255, 60, 60));
        }
    }
}

static void render_hints(Emu *e, const char *boot, const char *volm, const char *volp,
                         const char *extra)
{
    fb_rect(e, 0, 200, EMU_W, 40, RGB565(10, 14, 22));
    fb_hline(e, 0, EMU_W - 1, 200, RGB565(55, 68, 88));
    if (boot != NULL && boot[0] != '\0') {
        fb_text_center(e, 204, boot, RGB565(245, 230, 170), 1);
    }
    if (volm != NULL && volm[0] != '\0') {
        fb_text(e, 4, 215, volm, RGB565(170, 185, 205), 1);
    }
    if (volp != NULL && volp[0] != '\0') {
        fb_text_right(e, EMU_W - 4, 215, volp, RGB565(170, 185, 205), 1);
    }
    if (extra != NULL && extra[0] != '\0') {
        fb_text_center(e, 227, extra, RGB565(130, 145, 165), 1);
    }
}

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

static uint8_t mood_line_cat(const wah_fighter *f)
{
    if (f->flag_black_rage) {
        return (uint8_t)WCH_LCAT_DEATH_COMPANY;
    }
    if (f->curse.rage >= 50u) {
        return (uint8_t)WCH_LCAT_RAGE;
    }
    if (f->curse.thirst >= 50u) {
        return (uint8_t)WCH_LCAT_THIRST;
    }
    if (f->dreadnought != WAH_DREAD_NONE) {
        return (uint8_t)WCH_LCAT_DREADNOUGHT;
    }
    return (uint8_t)WCH_LCAT_CALM;
}

/* ==== Главный экран ==== */

static uint16_t care_color(uint8_t v)
{
    if (v > 50u) {
        return RGB565(90, 210, 110);
    }
    if (v >= 20u) {
        return RGB565(225, 205, 70);
    }
    return RGB565(225, 70, 65);
}

static void render_main(Emu *e)
{
    const wah_game *g = &e->g;
    const wah_fighter *f = &g->fighter;
    int i;
    char buf[64];
    uint8_t cares[4];
    const wah_content_line *ln;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);

    /* Левая колонка: 4 шкалы ухода. */
    cares[0] = f->care.satiety;
    cares[1] = f->care.energy;
    cares[2] = f->care.equipment;
    cares[3] = f->care.tradition;
    for (i = 0; i < 4; i++) {
        int x = 6 + i * 14;
        int h = 96;
        int fill = (int)((int)cares[i] * h / 100);
        fb_rect(e, x, 44, 8, h, RGB565(28, 34, 44));
        fb_frame(e, x, 44, 8, h, RGB565(65, 78, 96));
        if (fill > 0) {
            fb_rect(e, x + 1, 44 + h - fill, 6, fill, care_color(cares[i]));
        }
        draw_care_icon(e, i, x, 32, RGB565(180, 190, 205));
        {
            static const char *const lbl[4] = { "СЫ", "ЭН", "СН", "ТР" };
            fb_text_center_x(e, x + 4, 146, lbl[i], RGB565(150, 165, 185));
        }
    }

    /* Правая колонка: Жажда и Ярость. */
    {
        int h = 96;
        int fill_t = (int)((int)f->curse.thirst * h / 100);
        int fill_r = (int)((int)f->curse.rage * h / 100);
        int tx = 196;
        int rx = 214;
        fb_rect(e, tx, 44, 10, h, RGB565(28, 34, 44));
        fb_frame(e, tx, 44, 10, h, RGB565(95, 60, 60));
        if (fill_t > 0) {
            fb_rect(e, tx + 1, 44 + h - fill_t, 8, fill_t, RGB565(215, 45, 45));
        }
        fb_rect(e, rx, 44, 10, h, RGB565(38, 38, 44));
        {
            uint16_t border = RGB565(210, 35, 35);
            if (f->curse.rage > 70u && ((int)(e->now_ms / 250.0)) % 2 == 0) {
                border = RGB565(255, 230, 220);
            }
            fb_frame(e, rx, 44, 10, h, border);
            if (fill_r > 0) {
                fb_rect(e, rx + 1, 44 + h - fill_r, 8, fill_r, RGB565(0, 0, 0));
            }
            if (f->curse.rage > 70u) {
                fb_frame(e, rx - 2, 42, 14, h + 4,
                         ((int)(e->now_ms / 250.0)) % 2 == 0 ? RGB565(255, 70, 60)
                                                             : RGB565(120, 20, 20));
            }
        }
        draw_care_icon(e, 4, tx + 1, 32, RGB565(230, 90, 90));
        draw_care_icon(e, 5, rx + 1, 32, RGB565(220, 210, 210));
        fb_text_center_x(e, tx + 5, 146, "ЖА", RGB565(220, 120, 120));
        fb_text_center_x(e, rx + 5, 146, "ЯР", RGB565(220, 210, 210));
    }

    draw_fighter_sprite(e, 72, 28);

    fb_text_center(e, 132, f->name, RGB565(245, 240, 225), 1);
    emu_career_stage_name(f, buf, sizeof(buf));
    fb_text_center(e, 144, buf, f->flag_black_rage ? RGB565(255, 85, 80) : RGB565(230, 195, 95), 1);
    if (f->flag_black_rage) {
        fb_text_center(e, 156, "РОТА СМЕРТИ", RGB565(255, 70, 65), 1);
    } else {
        fb_text_center(e, 156, wah_skin_name(f->skin), RGB565(150, 160, 175), 1);
    }

    ln = pick_line(e, mood_line_cat(f), (uint32_t)(g->tick / 60u) + f->missions);
    if (ln != NULL && ln->text_count > 0 && ln->text[0] != NULL) {
        char wrapped[2][EMU_CARD_TEXT];
        int n = 0;
        emu_wrap_text(ln->text[0], 34, wrapped, 2, &n);
        for (i = 0; i < n && i < 2; i++) {
            fb_text_center(e, 172 + i * 9, wrapped[i], RGB565(145, 160, 180), 1);
        }
    }

    render_hints(e, "BOOT - МЕНЮ", NULL, NULL, "ДОЛГО BOOT - СОН");
}

/* ==== Меню ==== */

static void render_menu(Emu *e)
{
    const wah_game *g = &e->g;
    uint8_t count = fsm_menu_visible_count(g);
    int rows = 8;
    int i;
    int max_scroll;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    if (g->fighter.flag_black_rage) {
        fb_text(e, 6, 28, "МЕНЮ: НЕ СЛЫШУ ПРИКАЗОВ", RGB565(255, 80, 75), 1);
    } else {
        fb_text(e, 6, 28, "МЕНЮ", RGB565(235, 225, 190), 1);
    }
    if (count == 0u) {
        render_hints(e, "BOOT - НАЗАД", NULL, NULL, NULL);
        return;
    }
    max_scroll = (int)count - rows;
    if (max_scroll < 0) {
        max_scroll = 0;
    }
    if ((int)g->menu_cursor < e->menu_scroll) {
        e->menu_scroll = (int)g->menu_cursor;
    }
    if ((int)g->menu_cursor >= e->menu_scroll + rows) {
        e->menu_scroll = (int)g->menu_cursor - rows + 1;
    }
    if (e->menu_scroll < 0) {
        e->menu_scroll = 0;
    }
    if (e->menu_scroll > max_scroll) {
        e->menu_scroll = max_scroll;
    }
    for (i = 0; i < rows; i++) {
        int idx = e->menu_scroll + i;
        uint8_t item;
        int y;
        int sel;
        uint16_t fg;
        if (idx >= (int)count) {
            break;
        }
        item = fsm_menu_item_at(g, (uint8_t)idx);
        y = 40 + i * 19;
        sel = (idx == (int)g->menu_cursor);
        if (sel) {
            fb_rect(e, 4, y - 1, 230, 18, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(225, 230, 235);
        }
        draw_menu_icon(e, item, 9, y, fg);
        fb_text(e, 30, y + 4, fsm_menu_item_name(item), fg, 1);
    }
    /* Полоса прокрутки. */
    fb_rect(e, 235, 40, 3, 152, RGB565(32, 38, 48));
    if (count > (uint8_t)rows) {
        int thumb = 152 * rows / (int)count;
        int pos = 0;
        if (max_scroll > 0) {
            pos = (152 - thumb) * e->menu_scroll / max_scroll;
        }
        fb_rect(e, 235, 40 + pos, 3, thumb, RGB565(190, 170, 110));
    }
    render_hints(e, "BOOT - ВЫБОР", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

/* ==== Подэкраны ==== */

static void render_sub_header(Emu *e, const char *title)
{
    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text(e, 6, 28, title, RGB565(235, 225, 190), 1);
    fb_hline(e, 4, 236, 37, RGB565(45, 55, 72));
}

static void render_sub_sector(Emu *e)
{
    int i;
    char wrapped[5][EMU_CARD_TEXT];
    int n = 0;
    const wah_content_sector *sec = NULL;

    render_sub_header(e, "ВЫБОР ОТСЕКА");
    for (i = 0; i < 6; i++) {
        int y = 42 + i * 17;
        int sel = (i == e->sub_cursor);
        uint16_t fg;
        char danger[4];
        snprintf(danger, sizeof(danger), "%s", combat_sector_danger((uint8_t)i) >= 2 ? "!!" : "!");
        if (sel) {
            fb_rect(e, 4, y - 1, 232, 16, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(220, 228, 235);
        }
        fb_text(e, 10, y + 3, combat_sector_name((uint8_t)i), fg, 1);
        fb_text_right(e, 232, y + 3, danger, sel ? RGB565(150, 30, 30) : RGB565(210, 90, 70), 1);
    }
    if (e->sub_cursor >= 0 && e->sub_cursor < 6) {
        sec = &wch_sectors[e->sub_cursor];
        if (sec->summary != NULL) {
            emu_wrap_text(sec->summary, 36, wrapped, 4, &n);
            for (i = 0; i < n; i++) {
                fb_text(e, 8, 148 + i * 9, wrapped[i], RGB565(160, 175, 195), 1);
            }
        }
    }
    render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void render_sub_equipment(Emu *e)
{
    int i;
    char wrapped[4][EMU_CARD_TEXT];
    int n = 0;

    render_sub_header(e, "СНАРЯЖЕНИЕ");
    for (i = 0; i < 3; i++) {
        int y = 44 + i * 22;
        int sel = (i == e->sub_cursor);
        uint16_t fg;
        if (sel) {
            fb_rect(e, 4, y - 1, 232, 20, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(220, 228, 235);
        }
        draw_equip_icon(e, (uint8_t)i, 8, y, fg);
        fb_text(e, 28, y + 5, combat_equipment_name((uint8_t)i), fg, 1);
    }
    if (e->sub_cursor >= 0 && e->sub_cursor < 3) {
        const char *sum = wch_equipment[e->sub_cursor].summary;
        if (sum != NULL) {
            emu_wrap_text(sum, 36, wrapped, 4, &n);
            for (i = 0; i < n; i++) {
                fb_text(e, 8, 122 + i * 9, wrapped[i], RGB565(160, 175, 195), 1);
            }
        }
    }
    render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void render_sub_duration(Emu *e)
{
    static const char *const names[3] = { "5 МИН", "15 МИН", "45 МИН" };
    static const char *const descs[3] = {
        "5 МИН: ОДИН БЛИП, МАЛО ДОБЫЧИ.",
        "15 МИН: 2-4 БЛИПА, СРЕДНИЙ РИСК.",
        "45 МИН: 5-11 БЛИПОВ, БОЛЬШАЯ ДОБЫЧА."
    };
    int i;

    render_sub_header(e, "ДЛИТЕЛЬНОСТЬ");
    for (i = 0; i < 3; i++) {
        int y = 48 + i * 32;
        int sel = (i == e->sub_cursor);
        uint16_t fg;
        if (sel) {
            fb_rect(e, 14, y, 212, 24, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fb_frame(e, 14, y, 212, 24, RGB565(55, 68, 88));
            fg = RGB565(220, 228, 235);
        }
        fb_text_center(e, y + 4, names[i], fg, 2);
        if (sel) {
            fb_text_center(e, y + 27, descs[i], RGB565(170, 185, 205), 1);
        }
    }
    fb_text_center(e, 166, "ЧЕМ ДОЛЬШЕ ЗАЧИСТКА,", RGB565(140, 155, 175), 1);
    fb_text_center(e, 176, "ТЕМ БОЛЬШЕ БЛИПОВ И НАГРАД.", RGB565(140, 155, 175), 1);
    render_hints(e, "BOOT - ДАЛЕЕ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void render_sub_train(Emu *e)
{
    const wah_fighter *f = &e->g.fighter;
    uint8_t vals[4];
    int i;

    vals[0] = f->stats.strength;
    vals[1] = f->stats.agility;
    vals[2] = f->stats.will;
    vals[3] = f->stats.endurance;

    render_sub_header(e, "ТРЕНИРОВКА");
    for (i = 0; i < 4; i++) {
        int y = 44 + i * 24;
        int sel = (i == e->sub_cursor);
        uint16_t fg;
        char buf[48];
        if (sel) {
            fb_rect(e, 4, y - 1, 232, 22, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(220, 228, 235);
        }
        snprintf(buf, sizeof(buf), "%s: %u", wah_stat_name((uint8_t)i), (unsigned)vals[i]);
        fb_text(e, 14, y + 4, buf, fg, 1);
        fb_rect(e, 150, y + 5, 68, 6, RGB565(40, 46, 58));
        fb_rect(e, 150, y + 5, (int)vals[i] * 68 / 99, 6, sel ? RGB565(120, 50, 30) : RGB565(200, 180, 90));
    }
    for (i = 4; i < 6; i++) {
        int y = 44 + i * 24;
        int sel = (i == e->sub_cursor);
        uint16_t fg;
        if (sel) {
            fb_rect(e, 4, y - 1, 232, 22, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(200, 215, 230);
        }
        asset_px(e, &wah_assets_icons[i], 12, y + 1, 0, EMU_H - 1, 0);
        fb_text(e, 34, y + 4, i == 4 ? "СТРЕЛЬБА (ПОЛИГОН)" : "БЛОК (СТОЙКА)",
                fg, 1);
    }
    fb_text_center(e, 190, "ЦЕНА СТАТА: ЭНЕРГИЯ -15, ЖАЖДА +3.", RGB565(150, 165, 185), 1);
    render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void render_sub_unit_card(Emu *e)
{
    const wah_fighter *f = &e->g.fighter;
    char lines[32][EMU_CARD_TEXT];
    int n = 0;
    int i;
    int max_scroll;
    char tmp[64];
    char stage[48];

    snprintf(lines[n++], EMU_CARD_TEXT, "%s", f->name);
    snprintf(lines[n++], EMU_CARD_TEXT, "ОРДЕН: %s", wah_skin_name(f->skin));
    emu_career_stage_name(f, stage, sizeof(stage));
    snprintf(lines[n++], EMU_CARD_TEXT, "СТУПЕНЬ: %s", stage);
    if (f->primaris) {
        snprintf(lines[n++], EMU_CARD_TEXT, "ПРИМАРИС: ДА");
    }
    if (f->pending_rubicon) {
        snprintf(lines[n++], EMU_CARD_TEXT, "ТРЕБУЕТСЯ РУБИКОН");
    }
    snprintf(lines[n++], EMU_CARD_TEXT, "ОПЫТ: %u", (unsigned)f->xp);
    snprintf(lines[n++], EMU_CARD_TEXT, "РЕКВИЗИЦИЯ: %d", (int)f->requisition);
    snprintf(lines[n++], EMU_CARD_TEXT, "ВЫЛАЗОК: %u  УБИТО: %u", (unsigned)f->missions,
             (unsigned)f->kills);
    snprintf(lines[n++], EMU_CARD_TEXT, "СИЛА %u  ЛОВКОСТЬ %u", (unsigned)f->stats.strength,
             (unsigned)f->stats.agility);
    snprintf(lines[n++], EMU_CARD_TEXT, "ВОЛЯ %u  ВЫНОСЛИВОСТЬ %u", (unsigned)f->stats.will,
             (unsigned)f->stats.endurance);
    snprintf(lines[n++], EMU_CARD_TEXT, "ЖАЖДА: %u / 100", (unsigned)f->curse.thirst);
    snprintf(lines[n++], EMU_CARD_TEXT, "ЯРОСТЬ: %u / 100", (unsigned)f->curse.rage);
    snprintf(lines[n++], EMU_CARD_TEXT, "ГЕНОСЕМЯ: %u  РЕЛИКВИЙ: %u", (unsigned)f->gene_seed,
             (unsigned)f->relic_count);
    if (f->flag_black_rage) {
        snprintf(lines[n++], EMU_CARD_TEXT, "РОТА СМЕРТИ: ПРИКАЗЫ НЕ СЛЫШНЫ");
    }
    snprintf(lines[n++], EMU_CARD_TEXT, "ТРАВМ: %u", (unsigned)f->injury_count);
    for (i = 0; i < (int)f->injury_count && i < WAH_MAX_INJURIES && n < 32; i++) {
        snprintf(tmp, sizeof(tmp), " %s (%s)", wah_injury_name(f->injuries[i].kind),
                 f->injuries[i].severity == WAH_SEVERITY_HEAVY ? "ТЯЖ" : "ЛЕГК");
        snprintf(lines[n++], EMU_CARD_TEXT, "%s", tmp);
    }

    render_sub_header(e, "КАРТОЧКА БОЙЦА");
    max_scroll = n - 18;
    if (max_scroll < 0) {
        max_scroll = 0;
    }
    if (e->sub_scroll > max_scroll) {
        e->sub_scroll = max_scroll;
    }
    if (e->sub_scroll < 0) {
        e->sub_scroll = 0;
    }
    for (i = 0; i < 18; i++) {
        int idx = e->sub_scroll + i;
        if (idx >= n) {
            break;
        }
        fb_text_max(e, 8, 40 + i * 8, lines[idx], RGB565(220, 228, 235), 1, 38);
    }
    if (n > 18) {
        fb_rect(e, 235, 40, 3, 144, RGB565(32, 38, 48));
        fb_rect(e, 235, 40 + (144 - 30) * e->sub_scroll / (max_scroll > 0 ? max_scroll : 1), 3, 30,
                RGB565(190, 170, 110));
    }
    render_hints(e, "BOOT - -", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static const wah_content_relic *relic_for_slot(const wah_fighter *f, int slot)
{
    uint16_t id;
    int sector;
    int k;
    int i;
    int found = 0;
    const char *sector_id;

    if (slot < 0 || slot >= (int)f->relic_count) {
        return NULL;
    }
    id = f->relic_ids[slot];
    sector = (int)((id % 100u) / 10u);
    if (sector < 0 || sector >= (int)WCH_SECTORS_COUNT) {
        sector = 0;
    }
    k = (int)(id % 10u);
    sector_id = wch_sectors[sector].id;
    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        if (wch_relics[i].sector_id != NULL && strcmp(wch_relics[i].sector_id, sector_id) == 0) {
            if (found == k % 2) {
                return &wch_relics[i];
            }
            found++;
        }
    }
    return &wch_relics[(int)(id % WCH_RELICS_COUNT)];
}

static void render_sub_reliquary(Emu *e)
{
    const wah_fighter *f = &e->g.fighter;
    int i;
    char buf[64];

    render_sub_header(e, "РЕЛИКВАРИЙ");
    snprintf(buf, sizeof(buf), "СОБРАНО: %u / %d", (unsigned)f->relic_count, WAH_MAX_RELICS);
    fb_text(e, 8, 40, buf, RGB565(170, 185, 205), 1);
    if (f->relic_count == 0u) {
        fb_text(e, 8, 70, "ПУСТО.", RGB565(160, 175, 195), 1);
        fb_text(e, 8, 82, "РЕЛИКВИИ ЖДУТ В ГЛУБИНЕ.", RGB565(140, 155, 175), 1);
    } else {
        for (i = 0; i < 8; i++) {
            int slot = e->sub_scroll + i;
            const wah_content_relic *r;
            int y = 54 + i * 16;
            if (slot >= (int)f->relic_count) {
                break;
            }
            r = relic_for_slot(f, slot);
            if (i == 0) {
                fb_rect(e, 4, y - 1, 232, 15, RGB565(40, 48, 64));
            }
            fb_rect(e, 8, y + 3, 6, 6, RGB565(230, 195, 90));
            snprintf(buf, sizeof(buf), "%02d %s", slot + 1, r != NULL ? r->name : "?");
            fb_text_max(e, 20, y + 3, buf, RGB565(225, 230, 235), 1, 35);
        }
    }
    render_hints(e, "BOOT - -", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void format_chronicle_entry(const Emu *e, const wah_chronicle_entry *en,
                                   char *out, size_t cap)
{
    uint32_t day = (uint32_t)(en->tick / 1440u) + 1u;
    uint32_t mins = (uint32_t)(en->tick % 1440u);
    char what[72];
    char buf[32];

    switch (en->kind) {
    case WAH_CHRON_MISSION:
        if (en->a == 0 && en->b == 0) {
            snprintf(what, sizeof(what), "ОТСТУПЛЕНИЕ");
        } else {
            snprintf(what, sizeof(what), "ВЫЛАЗКА ОПЫТ+%d РЕКВ+%d", (int)en->a, (int)en->b);
        }
        break;
    case WAH_CHRON_DOZOR:
        snprintf(what, sizeof(what), "%s", en->a > 0 ? "ДОЗОР: КОНТАКТ" : "ДОЗОР: ПУСТО");
        break;
    case WAH_CHRON_INJURY:
        snprintf(what, sizeof(what), "ТРАВМА: %s", wah_injury_name((uint8_t)en->a));
        break;
    case WAH_CHRON_PROMOTION:
        snprintf(what, sizeof(what), "ПОВЫШЕНИЕ: СТУПЕНЬ %d", (int)en->a);
        break;
    case WAH_CHRON_DEATH_COMPANY:
        snprintf(what, sizeof(what), "РОТА СМЕРТИ");
        break;
    case WAH_CHRON_DEATH:
        emu_death_cause_name((uint8_t)en->a, buf, sizeof(buf));
        snprintf(what, sizeof(what), "ГИБЕЛЬ: %s", buf);
        break;
    case WAH_CHRON_ORDER:
        snprintf(what, sizeof(what), "ПРИКАЗ: %s", events_order_name((uint8_t)en->a));
        break;
    case WAH_CHRON_URGENT:
        snprintf(what, sizeof(what), "СРОЧНО: %s", events_urgent_name((uint8_t)en->a));
        break;
    case WAH_CHRON_RUBICON:
        snprintf(what, sizeof(what), "РУБИКОН");
        break;
    case WAH_CHRON_FEED:
        snprintf(what, sizeof(what), "КОРМЛЕНИЕ");
        break;
    case WAH_CHRON_ART:
        snprintf(what, sizeof(what), "ИСКУССТВО");
        break;
    case WAH_CHRON_TRAIN:
        snprintf(what, sizeof(what), "ТРЕНИРОВКА: %s", wah_stat_name((uint8_t)en->a));
        break;
    case WAH_CHRON_CUP:
        snprintf(what, sizeof(what), "КРАСНАЯ ЧАША");
        break;
    case WAH_CHRON_HEAL:
        snprintf(what, sizeof(what), "ЛЕЧЕНИЕ");
        break;
    case WAH_CHRON_SUCCESSION:
        snprintf(what, sizeof(what), "НАСЛЕДНИК");
        break;
    default:
        snprintf(what, sizeof(what), "ЗАПИСЬ");
        break;
    }
    snprintf(out, cap, "Д%u %02u:%02u %s", (unsigned)day, (unsigned)(mins / 60u),
             (unsigned)(mins % 60u), what);
    (void)e;
}

static void render_sub_chronicle(Emu *e)
{
    const wah_game *g = &e->g;
    int i;
    char buf[EMU_CARD_TEXT];
    int total;

    render_sub_header(e, e->chron_tab == 0 ? "ХРОНИКА" : "ДОСТИЖЕНИЯ");
    if (e->chron_tab == 0) {
        total = (int)g->chronicle_count;
        if (total == 0) {
            fb_text(e, 8, 60, "ХРОНИКА ПУСТА.", RGB565(150, 165, 185), 1);
        } else {
            for (i = 0; i < 8; i++) {
                int pos = e->sub_scroll + i;
                int k;
                int idx;
                int y = 44 + i * 16;
                if (pos >= total) {
                    break;
                }
                k = total - 1 - pos;
                idx = (int)(((unsigned)g->chronicle_head + (unsigned)k) %
                            (unsigned)WAH_CHRONICLE_MAX);
                format_chronicle_entry(e, &g->chronicle[idx], buf, sizeof(buf));
                fb_text_max(e, 8, y, buf, pos == 0 ? RGB565(245, 235, 200) : RGB565(200, 210, 225),
                            1, 38);
            }
        }
        fb_text_right(e, 232, 186, "BOOT - К ДОСТИЖЕНИЯМ", RGB565(130, 145, 165), 1);
    } else {
        total = (int)WCH_ACHIEVEMENTS_COUNT;
        for (i = 0; i < 8; i++) {
            int pos = e->sub_scroll + i;
            int y = 44 + i * 16;
            int got;
            if (pos >= total) {
                break;
            }
            got = (int)((g->fighter.achievement_bits >> (unsigned)pos) & 1u);
            snprintf(buf, sizeof(buf), "[%s] %s", got ? "X" : " ", wch_achievements[pos].name);
            fb_text_max(e, 8, y, buf, got ? RGB565(230, 210, 110) : RGB565(170, 180, 195), 1, 38);
        }
        fb_text_right(e, 232, 186, "BOOT - К ХРОНИКЕ", RGB565(130, 145, 165), 1);
    }
    render_hints(e, "BOOT - ВКЛАДКА", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

static void render_sub_settings(Emu *e)
{
    static const char *const labels[EMU_SET_COUNT] = {
        "ЗВУК", "ЯРКОСТЬ", "СОН ЭКРАНА", "ТЕМП ТИКА", "СБРОС"
    };
    static const char *const bright_vals[3] = { "100%", "70%", "40%" };
    static const char *const rate_vals[3] = { "1 МИН/МИН", "1 МИН/С", "10 МИН/С" };
    int i;

    render_sub_header(e, "НАСТРОЙКИ");
    for (i = 0; i < EMU_SET_COUNT; i++) {
        int y = 44 + i * 22;
        int sel = (i == e->settings_cursor);
        uint16_t fg;
        const char *val = "";
        char vbuf[24];
        if (sel) {
            fb_rect(e, 4, y - 1, 232, 20, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(220, 228, 235);
        }
        switch (i) {
        case EMU_SET_SOUND:
            val = e->setting_sound ? "ВКЛ" : "ВЫКЛ";
            break;
        case EMU_SET_BRIGHTNESS:
            val = bright_vals[e->setting_brightness_idx % 3];
            break;
        case EMU_SET_SCREEN_SLEEP:
            val = e->setting_screen_sleep ? "ВКЛ" : "ВЫКЛ";
            break;
        case EMU_SET_TICK_RATE:
            val = rate_vals[e->setting_tick_rate_idx % 3];
            break;
        case EMU_SET_RESET:
            val = ">>>";
            break;
        default:
            break;
        }
        fb_text(e, 12, y + 4, labels[i], fg, 1);
        snprintf(vbuf, sizeof(vbuf), "%s", val);
        fb_text_right(e, 228, y + 4, vbuf, fg, 1);
    }
    fb_text(e, 8, 162, "ТЕМП ТИКА - ТОЛЬКО ЭМУЛЯТОР.", RGB565(140, 155, 175), 1);
    fb_text(e, 8, 174, "СБРОС УДАЛИТ СЕЙВ БОЙЦА.", RGB565(140, 155, 175), 1);
    render_hints(e, "BOOT - ИЗМЕНИТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - НАЗАД");
}

/* ==== Брифинг ==== */

static void render_brief(Emu *e)
{
    const wah_game *g = &e->g;
    char wrapped[4][EMU_CARD_TEXT];
    int n = 0;
    int i;
    char buf[64];
    static const uint8_t durs[3] = { 5, 15, 45 };
    static const char *const dur_txt[3] = {
        "5 МИН: ОДИН БЛИП, МАЛО ДОБЫЧИ.",
        "15 МИН: 2-4 БЛИПА, СРЕДНИЙ РИСК.",
        "45 МИН: 5-11 БЛИПОВ, БОЛЬШАЯ ДОБЫЧА."
    };
    uint8_t idx = (uint8_t)(e->brief_duration_idx % 3);

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text(e, 6, 28, "БРИФИНГ", RGB565(235, 225, 190), 1);
    fb_hline(e, 4, 236, 37, RGB565(45, 55, 72));

    fb_text(e, 8, 44, "ОТСЕК", RGB565(140, 155, 175), 1);
    fb_text(e, 8, 55, combat_sector_name(g->selected_sector), RGB565(240, 235, 215), 1);
    fb_text(e, 8, 68, "СНАРЯЖЕНИЕ", RGB565(140, 155, 175), 1);
    emu_wrap_text(combat_equipment_name(g->selected_equipment), 38, wrapped, 2, &n);
    for (i = 0; i < n; i++) {
        fb_text(e, 8, 79 + i * 9, wrapped[i], RGB565(240, 235, 215), 1);
    }
    fb_text(e, 8, 104, "РИСК", RGB565(140, 155, 175), 1);
    snprintf(buf, sizeof(buf), "ОПАСНОСТЬ %u  ОКНО %u С",
             (unsigned)combat_sector_danger(g->selected_sector),
             (unsigned)(radar_window_ms(g->selected_sector, g->selected_equipment) / 1000u));
    fb_text(e, 8, 115, buf, RGB565(230, 190, 100), 1);
    fb_text(e, 8, 132, "ДЛИТЕЛЬНОСТЬ", RGB565(140, 155, 175), 1);
    snprintf(buf, sizeof(buf), "< %u МИН >", (unsigned)durs[idx]);
    fb_text(e, 8, 143, buf, RGB565(245, 235, 200), 1);
    fb_text_max(e, 8, 156, dur_txt[idx], RGB565(160, 175, 195), 1, 38);
    fb_text(e, 8, 176, "ВЫХОД - ТОЛЬКО ОТСТУПЛЕНИЕМ.", RGB565(140, 155, 175), 1);
    render_hints(e, "BOOT - НАЧАТЬ", "VOL- / VOL+ ВРЕМЯ", NULL, "ДОЛГО BOOT - НАЗАД");
}

/* ==== Радар ==== */

static uint32_t radar_hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static void blip_polar(const wah_mission *m, uint32_t index, int *ox, int *oy)
{
    uint32_t h = radar_hash32((uint32_t)(m->seed & 0xFFFFFFFFu) ^ (index * 0x9E3779B9u));
    uint32_t h2 = radar_hash32(h ^ 0xA511E9B3u);
    double ang = (double)(h % 3600u) * 0.01745329252 / 10.0;
    int rad = 18 + (int)(h2 % 59u);

    *ox = (int)(cos(ang) * (double)rad);
    *oy = (int)(sin(ang) * (double)rad);
}

static uint16_t blip_kind_color(uint8_t kind)
{
    switch (kind) {
    case WAH_BLIP_STALKER:
        return RGB565(220, 100, 220);
    case WAH_BLIP_CEILING:
        return RGB565(255, 210, 70);
    case WAH_BLIP_SWARM:
        return RGB565(255, 140, 50);
    case WAH_BLIP_RITUAL:
        return RGB565(230, 80, 160);
    case WAH_BLIP_WARP:
        return RGB565(110, 200, 255);
    case WAH_BLIP_CONTACT:
    default:
        return RGB565(255, 80, 60);
    }
}

static void draw_radar_field(Emu *e, int ox, int oy)
{
    const wah_mission *m = &e->g.mission;
    int cx = 120 + ox;
    int cy = 112 + oy;
    int i;
    uint16_t grid = RGB565(24, 76, 54);
    uint16_t grid_dim = RGB565(16, 48, 38);
    uint16_t sweep = RGB565(80, 235, 130);
    double t = e->now_ms;
    double a;

    {
        int sec = (int)m->sector;
        if (sec < 0 || sec >= WAH_BG_COUNT) {
            sec = 0;
        }
        /* Фон-панорама отсека 240x240 (полоса 32..207 -> поле 24..199), приглушён. */
        asset_px(e, &wah_assets_backgrounds[sec], 0, 24 - 32, 24, 199, 1);
    }
    for (i = 1; i <= 4; i++) {
        fb_circle(e, cx, cy, i * 20, i == 4 ? grid : grid_dim);
    }
    for (i = 0; i < 8; i++) {
        double ang = (double)i * 0.7853981634;
        fb_line(e, cx, cy, cx + (int)(cos(ang) * 80.0), cy + (int)(sin(ang) * 80.0), grid_dim);
    }
    /* Развёртка: 1 оборот / 3 с. */
    a = (double)((long)(t) % 3000) / 3000.0 * 6.28318530718 - 1.57079632679;
    fb_line(e, cx, cy, cx + (int)(cos(a) * 80.0), cy + (int)(sin(a) * 80.0), sweep);
    {
        double a2 = a - 0.12;
        double a3 = a - 0.24;
        fb_line(e, cx, cy, cx + (int)(cos(a2) * 80.0), cy + (int)(sin(a2) * 80.0),
                RGB565(40, 140, 85));
        fb_line(e, cx, cy, cx + (int)(cos(a3) * 80.0), cy + (int)(sin(a3) * 80.0),
                RGB565(22, 82, 54));
    }
    /* Шум: редкие точки внутри круга. */
    for (i = 0; i < 34; i++) {
        uint32_t h = radar_hash32((uint32_t)(m->seed & 0xFFFFFFFFu) + (uint32_t)i * 2654435761u);
        double ang = (double)(h % 360u) * 0.01745329252;
        int rad = 8 + (int)((h >> 9) % 70u);
        int px = cx + (int)(cos(ang) * (double)rad);
        int py = cy + (int)(sin(ang) * (double)rad);
        int tw = (int)((h >> 17) % 3u);
        if ((((int)(t / 300.0) + (int)(h >> 20)) % 4) == 0) {
            continue;
        }
        fb_px(e, px, py, tw == 0 ? RGB565(30, 90, 65) : RGB565(18, 55, 42));
    }

    /* Зелёная вспышка пойманного блипа. */
    if (e->flash_blip_id >= 1 && e->now_ms < e->blip_flash_until_ms) {
        int fx;
        int fy;
        uint32_t idx = (uint32_t)(e->flash_blip_id - 1);
        blip_polar(m, idx, &fx, &fy);
        fb_rect(e, cx + fx - 2, cy + fy - 2, 5, 5, RGB565(70, 255, 120));
        fb_circle(e, cx + fx, cy + fy, 7, RGB565(40, 160, 80));
    }

    /* Активный блип: 5x5, пульсирует, подписан '?'. */
    if (m->blip_active) {
        int bx;
        int by;
        int pulse = ((int)(t / 200.0)) % 2;
        uint16_t bc = blip_kind_color(m->blip_kind);
        uint32_t idx = (m->blips_spawned > 0u) ? (uint32_t)(m->blips_spawned - 1u) : 0u;
        blip_polar(m, idx, &bx, &by);
        fb_rect(e, cx + bx - 2 - pulse, cy + by - 2 - pulse, 5 + pulse * 2, 5 + pulse * 2, bc);
        if (pulse) {
            fb_rect(e, cx + bx - 1, cy + by - 1, 3, 3, RGB565(255, 255, 255));
        }
        fb_text(e, cx + bx + 5, cy + by - 8, "?", RGB565(255, 240, 200), 1);
    }
}

static void render_radar_bottom(Emu *e)
{
    const wah_game *g = &e->g;
    const wah_mission *m = &g->mission;
    char buf[32];
    uint32_t remain_ms;
    unsigned rem_s;
    uint16_t bar_bg = RGB565(32, 38, 48);

    fb_rect(e, 0, 200, EMU_W, 40, RGB565(10, 14, 22));
    fb_hline(e, 0, EMU_W - 1, 200, RGB565(55, 68, 88));
    draw_equip_icon(e, m->equipment, 4, 203, RGB565(210, 215, 225));

    /* Полоса топлива/перегрева (заглушка). */
    fb_rect(e, 24, 208, 86, 6, bar_bg);
    if (m->equipment == 1u) {
        int shots = (int)m->fuel_shots;
        if (shots > 3) {
            shots = 3;
        }
        if (shots > 0) {
            fb_rect(e, 24, 208, shots * 28, 6, RGB565(255, 150, 50));
        }
    } else {
        fb_rect(e, 24, 208, 86, 6, RGB565(90, 180, 110));
    }
    if (m->blip_active) {
        fb_text(e, 122, 207, "ДОЗОР", RGB565(255, 220, 90), 1);
    } else {
        fb_text(e, 122, 207, "ТИХО", RGB565(110, 130, 150), 1);
    }
    fb_text(e, 4, 222, "BOOT - ДОЗОР", RGB565(245, 230, 170), 1);
    fb_text_right(e, 236, 222, "ДОЛГО - ОТСТУПИТЬ", RGB565(170, 185, 205), 1);
    (void)buf;
    (void)remain_ms;
    (void)rem_s;
}

static void render_radar(Emu *e)
{
    const wah_game *g = &e->g;
    const wah_mission *m = &g->mission;
    char buf[40];
    uint32_t remain_ms;
    unsigned rem_s;

    fb_clear(e, RGB565(4, 8, 12));
    render_topbar(e);
    /* Верхняя строка радара: отсек, таймер, батарея (внутри топбара заменяем). */
    fb_rect(e, 0, 0, EMU_W, 24, RGB565(6, 12, 18));
    fb_text(e, 4, 4, combat_sector_name(m->sector), RGB565(235, 225, 190), 1);
    remain_ms = (m->duration_ms > m->elapsed_ms) ? (m->duration_ms - m->elapsed_ms) : 0u;
    rem_s = (remain_ms + 999u) / 1000u;
    snprintf(buf, sizeof(buf), "%u:%02u", rem_s / 60u, rem_s % 60u);
    fb_text(e, 118, 4, buf, RGB565(245, 240, 225), 1);
    fb_frame(e, 212, 4, 20, 9, RGB565(200, 205, 210));
    fb_rect(e, 232, 6, 3, 5, RGB565(200, 205, 210));
    {
        int k;
        for (k = 0; k < 16; k += 2) {
            fb_rect(e, 214 + k, 6, 1, 5, RGB565(120, 230, 140));
        }
    }
    /* Строка статуса под таймером: день/тик и ДОЗОР. */
    snprintf(buf, sizeof(buf), "Д%u %02u:%02u", (unsigned)g->day,
             (unsigned)((g->tick % 1440u) / 60u), (unsigned)(g->tick % 60u));
    fb_text(e, 4, 14, buf, RGB565(150, 165, 185), 1);
    if (g->fighter.flag_black_rage) {
        fb_text_right(e, 236, 14, "РОТА СМЕРТИ", RGB565(255, 75, 70), 1);
    } else if (m->blip_active) {
        fb_text_right(e, 236, 14, "ДОЗОР!", RGB565(255, 220, 90), 1);
    } else {
        fb_text_right(e, 236, 14, "СКАНЕР", RGB565(110, 140, 130), 1);
    }

    draw_radar_field(e, 0, 0);
    render_radar_bottom(e);

    if (e->now_ms < e->toast_until_ms && e->toast[0] != '\0') {
        int w = emu_utf8_chars(e->toast) * 6;
        fb_rect(e, (EMU_W - w) / 2 - 4, 176, w + 8, 14, RGB565(10, 16, 22));
        fb_text_center(e, 180, e->toast, RGB565(255, 230, 150), 1);
    }

    if (e->radar_confirm) {
        int i;
        static const char *const choices[2] = { "ОСТАТЬСЯ", "ОТСТУПИТЬ" };
        fb_blend(e, 0, 24, EMU_W, 176, RGB565(0, 0, 0), 150);
        fb_rect(e, 20, 54, 200, 116, RGB565(14, 18, 26));
        fb_frame(e, 20, 54, 200, 116, RGB565(230, 190, 90));
        fb_text_center(e, 66, "ОТСТУПИТЬ?", RGB565(255, 220, 140), 2);
        fb_text_center(e, 94, "ШТРАФ: РЕКВИЗИЦИЯ -20.", RGB565(220, 220, 225), 1);
        fb_text_center(e, 106, "ВОЗМОЖНА ТРАВМА.", RGB565(220, 220, 225), 1);
        for (i = 0; i < 2; i++) {
            int y = 126 + i * 18;
            int sel = (i == e->confirm_cursor);
            if (sel) {
                fb_rect(e, 48, y - 1, 144, 16, RGB565(238, 228, 190));
                fb_text_center(e, y + 3, choices[i], RGB565(12, 14, 18), 1);
            } else {
                fb_text_center(e, y + 3, choices[i], RGB565(200, 210, 220), 1);
            }
        }
    } else {
        /* нижняя строка радара уже нарисована в render_radar_bottom */
    }
    (void)remain_ms;
    (void)rem_s;
}

static void render_ambush(Emu *e)
{
    double elapsed = e->now_ms - e->state_start_ms;
    int sx = 0;
    int sy = 0;
    char buf[64];

    fb_clear(e, RGB565(4, 8, 12));
    if (elapsed < 500.0) {
        sx = ((int)(elapsed / 55.0) % 2 == 0) ? 4 : -4;
        sy = ((int)(elapsed / 45.0) % 2 == 0) ? 3 : -3;
    }
    render_topbar(e);
    draw_radar_field(e, sx, sy);
    render_radar_bottom(e);
    fb_blend(e, 0, 24, EMU_W, 176, RGB565(255, 20, 20),
             (int)(120 + 100 * (0.5 + 0.5 * sin(elapsed / 40.0))));
    fb_text_center(e, 84, "ЗАСАДА!", RGB565(255, 245, 230), 2);
    fb_text_center(e, 108, "ГЕНОКРАДЫ В КОРИДОРЕ!", RGB565(255, 220, 200), 1);
    if (e->g.fighter.flag_black_rage) {
        snprintf(buf, sizeof(buf), "%s", "РОТА СМЕРТИ НЕ ОТСТУПАЕТ.");
    } else {
        snprintf(buf, sizeof(buf), "%s", "ДЕРЖАТЬ ОРУЖИЕ!");
    }
    fb_text_center(e, 122, buf, RGB565(255, 230, 210), 1);
    render_hints(e, "ЗАСАДА", NULL, NULL, "BOOT 1 С - ПРОПУСТИТЬ");
}

/* ==== Карточка / приказ / итоги / рубикон ==== */

static void render_card(Emu *e)
{
    const EmuCard *c = &e->card;
    int i;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_rect(e, 8, 32, 224, 148, RGB565(18, 23, 34));
    fb_frame(e, 8, 32, 224, 148, RGB565(230, 195, 95));
    fb_rect(e, 8, 32, 224, 16, RGB565(60, 48, 28));
    fb_text_center(e, 36, c->title, RGB565(250, 235, 180), 1);
    for (i = 0; i < c->line_count; i++) {
        fb_text_max(e, 14, 56 + i * 13, c->lines[i], RGB565(225, 230, 235), 1, 36);
    }
    if (c->choice_count > 0) {
        int base_y = 130;
        if (c->choice_count == 1) {
            base_y = 160;
        } else if (c->choice_count == 2) {
            base_y = 148;
        }
        for (i = 0; i < c->choice_count; i++) {
            int y = base_y + i * 17;
            int sel = (i == c->cursor);
            if (sel) {
                fb_rect(e, 28, y - 1, 184, 15, RGB565(238, 228, 190));
                fb_text_center(e, y + 3, c->choices[i], RGB565(12, 14, 18), 1);
            } else {
                fb_text_center(e, y + 3, c->choices[i], RGB565(200, 210, 220), 1);
            }
        }
    }
    if (c->choice_count > 1) {
        render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВЛЕВО", "VOL+ ВПРАВО", NULL);
    } else {
        render_hints(e, "BOOT - ДАЛЕЕ", NULL, NULL, NULL);
    }
}

static void render_order(Emu *e)
{
    const wah_game *g = &e->g;
    int i;
    char wrapped[3][EMU_CARD_TEXT];

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text_center(e, 28, "ПРИКАЗ ДНЯ", RGB565(245, 225, 150), 1);
    fb_text_center(e, 38, "ВЫБЕРИ ОДИН НА СУТКИ", RGB565(140, 155, 175), 1);
    for (i = 0; i < 3; i++) {
        uint8_t id = g->order_offer[i];
        int y = 52 + i * 46;
        int sel = (i == e->order_cursor);
        int n = 0;
        if (sel) {
            fb_rect(e, 4, y, 232, 42, RGB565(238, 228, 190));
        } else {
            fb_frame(e, 4, y, 232, 42, RGB565(55, 68, 88));
        }
        {
            uint16_t fg = sel ? RGB565(12, 14, 18) : RGB565(235, 228, 205);
            uint16_t fg2 = sel ? RGB565(70, 55, 30) : RGB565(160, 175, 195);
            fb_text(e, 10, y + 4, events_order_name(id), fg, 1);
            emu_wrap_text(events_order_desc(id), 36, wrapped, 2, &n);
            {
                int k;
                for (k = 0; k < n; k++) {
                    fb_text_max(e, 10, y + 16 + k * 9, wrapped[k], fg2, 1, 36);
                }
            }
        }
    }
    render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО - ОТКАЗАТЬСЯ");
}

static void render_result(Emu *e)
{
    const wah_game *g = &e->g;
    const wah_fighter *f = &g->fighter;
    const wah_mission *m = &g->mission;
    char buf[64];
    int y = 44;
    const wah_content_line *ln;
    char wrapped[2][EMU_CARD_TEXT];
    int nl = 0;
    int i;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text_center(e, 28, m->status == WAH_MISSION_RETREAT ? "ОТСТУПЛЕНИЕ" : "ИТОГИ ЗАЧИСТКИ",
                   m->status == WAH_MISSION_RETREAT ? RGB565(255, 160, 90) : RGB565(235, 225, 190),
                   1);
    fb_hline(e, 4, 236, 39, RGB565(45, 55, 72));

    fb_text(e, 8, y, combat_sector_name(m->sector), RGB565(240, 235, 215), 1);
    y += 11;
    emu_wrap_text(combat_equipment_name(m->equipment), 36, wrapped, 2, &nl);
    for (i = 0; i < nl; i++) {
        fb_text_max(e, 8, y, wrapped[i], RGB565(160, 175, 195), 1, 36);
        y += 9;
    }
    snprintf(buf, sizeof(buf), "%u МИН | %s", (unsigned)m->duration_min,
             m->status == WAH_MISSION_RETREAT ? "ОТХОД" : "ЗАЧИЩЕНО");
    fb_text(e, 8, y, buf, RGB565(230, 190, 100), 1);
    y += 12;
    snprintf(buf, sizeof(buf), "ОПЫТ: +%u", (unsigned)m->xp_gained);
    fb_text(e, 8, y, buf, RGB565(225, 230, 235), 1);
    y += 10;
    snprintf(buf, sizeof(buf), "РЕКВИЗИЦИЯ: %+d", (int)m->req_gained);
    fb_text(e, 8, y, buf, RGB565(225, 230, 235), 1);
    y += 10;
    snprintf(buf, sizeof(buf), "НАХОДОК: %u  ЗАСАД: %u", (unsigned)m->finds_gained,
             (unsigned)m->ambushes);
    fb_text(e, 8, y, buf, RGB565(225, 230, 235), 1);
    y += 10;
    snprintf(buf, sizeof(buf), "БЛИПЫ: +%u / -%u", (unsigned)m->blips_dodged,
             (unsigned)m->blips_missed);
    fb_text(e, 8, y, buf, RGB565(225, 230, 235), 1);
    y += 10;
    if (f->injury_count > 0u) {
        snprintf(buf, sizeof(buf), "ТРАВМЫ: %u", (unsigned)f->injury_count);
        fb_text(e, 8, y, buf, RGB565(255, 130, 110), 1);
        y += 10;
        snprintf(buf, sizeof(buf), "ПОСЛ.: %s",
                 wah_injury_name(f->injuries[f->injury_count - 1u].kind));
        fb_text_max(e, 8, y, buf, RGB565(255, 130, 110), 1, 36);
        y += 10;
    } else {
        snprintf(buf, sizeof(buf), "ТРАВМ НЕТ.");
        fb_text(e, 8, y, buf, RGB565(150, 205, 165), 1);
        y += 10;
    }
    y += 2;
    ln = pick_line(e, mood_line_cat(f), (uint32_t)(g->tick / 60u) + f->missions);
    if (ln != NULL && ln->text_count > 0 && ln->text[0] != NULL) {
        emu_wrap_text(ln->text[0], 36, wrapped, 2, &nl);
        for (i = 0; i < nl; i++) {
            fb_text_max(e, 8, y + i * 9, wrapped[i], RGB565(150, 165, 185), 1, 36);
        }
    }
    render_hints(e, "BOOT - НА БАЗУ", NULL, NULL, NULL);
}

static void render_rubicon(Emu *e)
{
    static const char *const titles[2] = { "ПРИМАРИС", "САРКОФАГ" };
    static const char *const descs[2] = {
        "ПРОЙТИ ИСПЫТАНИЕ: ШАНС ОТ ВОЛИ.",
        "СТАТЬ ДРЕДНОУТОМ: ФУРИОЗО ИЛИ БИБЛИАРИЙ."
    };
    int i;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text_center(e, 30, "РУБИКОН ПРИМАРИС", RGB565(245, 225, 150), 2);
    fb_text_center(e, 58, "ДВА ТЯЖЁЛЫХ РАНЕНИЯ.", RGB565(220, 225, 230), 1);
    fb_text_center(e, 70, "ИСПЫТАНИЕ НАЧИНАЕТСЯ.", RGB565(220, 225, 230), 1);
    fb_text_center(e, 82, "ВЫБЕРИ ПУТЬ:", RGB565(160, 175, 195), 1);
    for (i = 0; i < 2; i++) {
        int y = 102 + i * 42;
        int sel = (i == e->rubicon_cursor);
        if (sel) {
            fb_rect(e, 6, y, 228, 36, RGB565(238, 228, 190));
        } else {
            fb_frame(e, 6, y, 228, 36, RGB565(55, 68, 88));
        }
        {
            uint16_t fg = sel ? RGB565(12, 14, 18) : RGB565(240, 230, 210);
            uint16_t fg2 = sel ? RGB565(70, 55, 30) : RGB565(160, 175, 195);
            fb_text(e, 12, y + 4, titles[i], fg, 1);
            fb_text_max(e, 12, y + 17, descs[i], fg2, 1, 36);
        }
    }
    render_hints(e, "BOOT - ВЫБРАТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", NULL);
}

/* ==== Смерть / мемориал / наследник ==== */

static void render_death(Emu *e)
{
    const wah_game *g = &e->g;
    const wah_fighter *f = &g->fighter;
    char buf[96];
    char cause[48];

    fb_clear(e, RGB565(4, 4, 6));
    fb_text_center(e, 30, "ПАЛ", RGB565(220, 40, 40), 3);
    fb_text_center(e, 72, f->name, RGB565(245, 240, 225), 1);
    fb_text_center(e, 86, wah_skin_name(f->skin), RGB565(180, 190, 205), 1);
    emu_death_cause_name(g->death_cause != WAH_DEATH_CAUSE_NONE ? g->death_cause
                                                                  : (g->memorial_count > 0u
                                                                         ? g->memorial[g->memorial_count - 1u].cause
                                                                         : WAH_DEATH_CAUSE_NONE),
                         cause, sizeof(cause));
    fb_text_center(e, 104, cause, RGB565(255, 120, 110), 1);
    snprintf(buf, sizeof(buf), "ВЫЛАЗОК: %u  УБИТО: %u", (unsigned)f->missions,
             (unsigned)f->kills);
    fb_text_center(e, 122, buf, RGB565(225, 230, 235), 1);
    snprintf(buf, sizeof(buf), "ОПЫТ: %u", (unsigned)f->xp);
    fb_text_center(e, 134, buf, RGB565(225, 230, 235), 1);
    fb_text_center(e, 156, "ПАМЯТЬ О НЁМ - В БРОНЕ НАСЛЕДНИКА.", RGB565(150, 165, 185), 1);
    fb_text_center(e, 168, "ЕГО ГЕНОСЕМЯ НЕ УМРЁТ.", RGB565(150, 165, 185), 1);
    fb_text_center(e, 222, "BOOT - В МЕМОРИАЛ", RGB565(245, 230, 170), 1);
}

static void render_memorial(Emu *e)
{
    const wah_game *g = &e->g;
    int i;
    int total = (int)g->memorial_count;
    int scroll = 0;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    fb_text_center(e, 28, "МЕМОРИАЛ", RGB565(235, 225, 190), 1);
    fb_text_center(e, 38, "ПАВШИЕ ЗА СКИТАЛЕЦ", RGB565(140, 155, 175), 1);
    if (total == 0) {
        fb_text_center(e, 90, "ПАВШИХ НЕТ.", RGB565(160, 175, 195), 1);
    } else {
        int rows = 6;
        int max_scroll = total - rows;
        if (max_scroll < 0) {
            max_scroll = 0;
        }
        if (e->memorial_cursor - 2 > scroll) {
            scroll = e->memorial_cursor - rows + 1;
            if (scroll < 0) {
                scroll = 0;
            }
            if (scroll > max_scroll) {
                scroll = max_scroll;
            }
        }
        for (i = 0; i < rows; i++) {
            int idx = scroll + i;
            int y = 52 + i * 24;
            const wah_memorial_entry *m;
            char cause[48];
            char line[96];
            if (idx >= total) {
                break;
            }
            m = &g->memorial[idx];
            emu_death_cause_name(m->cause, cause, sizeof(cause));
            if (idx == e->memorial_cursor) {
                fb_rect(e, 4, y - 1, 232, 22, RGB565(40, 46, 60));
            }
            fb_text_max(e, 10, y, m->name, RGB565(240, 235, 220), 1, 32);
            snprintf(line, sizeof(line), "ВЫЛАЗОК: %u | %s", (unsigned)m->missions,
                     wah_skin_name(m->skin));
            fb_text_max(e, 10, y + 10, line, RGB565(160, 175, 195), 1, 36);
        }
    }
    {
        char buf[40];
        snprintf(buf, sizeof(buf), "ПАВШИХ: %u / %d", (unsigned)g->memorial_count,
                 WAH_MEMORIAL_MAX);
        fb_text(e, 8, 188, buf, RGB565(170, 185, 205), 1);
    }
    render_hints(e, "BOOT - НАСЛЕДНИК", "VOL- ВВЕРХ", "VOL+ ВНИЗ", NULL);
}

static void render_new_recruit(Emu *e)
{
    static const char *const descs[4] = {
        "КРОВАВЫЕ АНГЕЛЫ: КРАСНАЯ БРОНЯ.",
        "РАСЧЛЕНИТЕЛИ: СИЛА +5, ВОЛЯ -5.",
        "АНГЕЛЫ ВЕРМИЛЛИОН: ВОЛЯ +5, ВЫН. -5.",
        "ПЛАКАЛЬЩИКИ: ВЫНОСЛ. +5, ЛОВК. -5."
    };
    int i;

    fb_clear(e, RGB565(10, 15, 24));
    render_topbar(e);
    if (e->g.pending_death) {
        fb_text_center(e, 28, "НАСЛЕДНИК", RGB565(245, 225, 150), 1);
        fb_text_center(e, 39, "ГЕНОСЕМЯ И РЕЛИКВИЯ ПЕРЕЙДУТ.", RGB565(160, 175, 195), 1);
    } else {
        fb_text_center(e, 28, "НОВЫЙ БОЕЦ", RGB565(245, 225, 150), 1);
        fb_text_center(e, 39, "ВЫБЕРИ ОРДЕН", RGB565(160, 175, 195), 1);
    }
    for (i = 0; i < WAH_SKIN_COUNT; i++) {
        int y = 56 + i * 27;
        int sel = (i == e->new_recruit_cursor);
        uint16_t fg;
        uint16_t sw = RGB565(172, 24, 28);
        if (i == WAH_SKIN_FLESH_TEARERS) {
            sw = RGB565(110, 16, 20);
        } else if (i == WAH_SKIN_ANGELS_VERMILLION) {
            sw = RGB565(205, 82, 26);
        } else if (i == WAH_SKIN_LAMENTERS) {
            sw = RGB565(225, 195, 40);
        }
        if (sel) {
            fb_rect(e, 6, y, 228, 24, RGB565(238, 228, 190));
            fg = RGB565(12, 14, 18);
        } else {
            fg = RGB565(225, 230, 235);
        }
        fb_rect(e, 12, y + 4, 16, 16, sw);
        fb_frame(e, 12, y + 4, 16, 16, sel ? RGB565(12, 14, 18) : RGB565(200, 200, 200));
        fb_text(e, 36, y + 7, wah_skin_name((uint8_t)i), fg, 1);
    }
    fb_text_max(e, 8, 176, descs[e->new_recruit_cursor % 4], RGB565(180, 195, 215), 1, 37);
    render_hints(e, "BOOT - ПРИНЯТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", NULL);
}

/* ==== Этап 7: мини-игры и бой с боссом ==== */

static void render_minigame(Emu *e)
{
    EmuMini *m = &e->mini;
    char buf[64];
    int ax;
    int i;

    if (m->kind != EMU_MINI_BLOCK) {
        int tleft = (int)(m->dur - m->t + 0.999);
        if (tleft < 0) {
            tleft = 0;
        }
        fb_clear(e, RGB565(10, 16, 26));
        render_topbar(e);
        fb_frame(e, 8, 28, 232, 178, RGB565(70, 96, 120));
        snprintf(buf, sizeof(buf), "СТРЕЛЬБА  ЦЕЛИ %d/%d  %d С", m->hits, m->goal, tleft);
        fb_text(e, 12, 32, buf, RGB565(235, 225, 190), 1);
        /* цель-блип */
        if (m->target_active) {
            int tx = (int)m->target_x;
            int ty = (int)m->target_y;
            fb_circle(e, tx, ty, 9, RGB565(210, 40, 40));
            fb_circle(e, tx, ty, 5, RGB565(250, 90, 70));
            fb_rect(e, tx - 1, ty - 12, 2, 24, RGB565(250, 200, 90));
            fb_rect(e, tx - 12, ty - 1, 24, 2, RGB565(250, 200, 90));
        }
        /* прицел */
        ax = (int)m->aim_x;
        fb_rect(e, ax - 1, 96, 3, 44, RGB565(255, 230, 120));
        fb_rect(e, ax - 14, 116, 29, 2, RGB565(255, 230, 120));
        /* перегрев */
        fb_text(e, 12, 184, "ПЕРЕГРЕВ", RGB565(200, 180, 140), 1);
        fb_rect(e, 74, 185, 150, 7, RGB565(40, 46, 58));
        fb_rect(e, 74, 185, m->heat * 150 / 100, 7,
                m->heat >= 80 ? RGB565(240, 70, 50) : RGB565(230, 170, 60));
        /* заклинивание */
        fb_text(e, 12, 193, "КЛИН", RGB565(200, 180, 140), 1);
        fb_rect(e, 74, 194, 150, 5, RGB565(40, 46, 58));
        fb_rect(e, 74, 194, m->jam * 150 / 100, 5, RGB565(130, 160, 200));
        if (m->overheat_left > 0.0) {
            fb_text_center(e, 152, "ПЕРЕГРЕВ! ЖДИ", RGB565(255, 90, 70), 2);
        } else if (m->jam_left > 0.0) {
            snprintf(buf, sizeof(buf), "ЗАКЛИНИЛО! ЖМИ BOOT %d/4", m->jam_taps);
            fb_text_center(e, 156, buf, RGB565(255, 160, 60), 1);
        }
        render_hints(e, "BOOT - ОГОНЬ", "VOL- ВЛЕВО", "VOL+ ВПРАВО", "ДОЛГО BOOT - ВЫХОД");
    } else {
        static const char *const lanes[3] = { "УДАР СВЕРХУ", "УДАР СЛЕВА", "УДАР СПРАВА" };
        static const char *const stances[3] = { "ВЕРХ", "СЛЕВА", "СПРАВА" };
        fb_clear(e, RGB565(12, 16, 22));
        render_topbar(e);
        if (m->result != 0) {
            snprintf(buf, sizeof(buf), "БЛОК  ИТОГ  ОТРАЖЕНО %d/%d", m->block_peer, m->goal);
        } else {
            snprintf(buf, sizeof(buf), "БЛОК  РАУНД %d/%d  ОТРАЖЕНО %d/%d",
                     (m->block_round < m->block_total ? m->block_round + 1 : m->block_total),
                     m->block_total, m->block_peer, m->goal);
        }
        fb_text(e, 8, 30, buf, RGB565(235, 225, 190), 1);
        if (m->result != 0) {
            /* итог рисуется модальным окном ниже */
        } else if (m->block_shown) {
            fb_rect(e, 16, 48, 208, 54, RGB565(70, 22, 22));
            fb_frame(e, 16, 48, 208, 54, RGB565(230, 70, 60));
            fb_text_center(e, 58, "ВХОДЯЩИЙ УДАР", RGB565(255, 200, 190), 1);
            fb_text_center(e, 76, lanes[m->block_lane % 3], RGB565(255, 240, 200), 2);
        } else {
            fb_text_center(e, 70, "ЖДИ УДАР...", RGB565(160, 175, 195), 1);
        }
        if (m->result == 0) {
            fb_text_center(e, 116, "ТВОЯ СТОЙКА:", RGB565(180, 195, 215), 1);
            for (i = 0; i < 3; i++) {
                int x = 10 + i * 76;
                int sel = (i == m->block_stance);
                fb_rect(e, x, 132, 68, 36, sel ? RGB565(238, 228, 190) : RGB565(28, 36, 48));
                fb_frame(e, x, 132, 68, 36, sel ? RGB565(255, 255, 255) : RGB565(80, 100, 124));
                fb_text(e, x + 8, 145, stances[i], sel ? RGB565(12, 14, 18) : RGB565(220, 228, 235), 1);
            }
        }
        render_hints(e, "BOOT - ПОДТВЕРДИТЬ", "VOL- ВЛЕВО", "VOL+ ВПРАВО", "ДОЛГО BOOT - ВЫХОД");
    }

    if (m->result != 0) {
        int win = (m->result == 1);
        fb_rect(e, 20, 78, 200, 70, RGB565(8, 10, 16));
        fb_frame(e, 20, 78, 200, 70, win ? RGB565(120, 220, 140) : RGB565(230, 70, 60));
        fb_text_center(e, 90, win ? "ПОБЕДА" : "ПОРАЖЕНИЕ",
                       win ? RGB565(140, 240, 160) : RGB565(255, 100, 80), 2);
        snprintf(buf, sizeof(buf), "СЧЁТ: %d", m->score);
        fb_text_center(e, 114, buf, RGB565(235, 225, 190), 1);
        fb_text_center(e, 130, "BOOT - ДАЛЬШЕ", RGB565(180, 195, 215), 1);
    }
}

static void render_boss(Emu *e)
{
    EmuBoss *b = &e->boss;
    char buf[64];
    int i;

    fb_clear(e, RGB565(18, 8, 10));
    render_topbar(e);
    snprintf(buf, sizeof(buf), "БОСС: %s", combat_boss_name((uint8_t)b->boss_id));
    fb_text(e, 8, 30, buf, RGB565(245, 205, 190), 1);
    fb_text(e, 8, 44, "БРОНЯ БОССА", RGB565(190, 170, 160), 1);
    fb_rect(e, 8, 56, 224, 8, RGB565(46, 30, 32));
    fb_rect(e, 8, 56, b->boss_hp * 224 / (b->boss_hp_max > 0 ? b->boss_hp_max : 1), 8,
            RGB565(210, 50, 44));
    snprintf(buf, sizeof(buf), "%d / %d", b->boss_hp, b->boss_hp_max);
    fb_text_right(e, 232, 44, buf, RGB565(245, 205, 190), 1);
    fb_text(e, 8, 72, "ТВОЯ БРОНЯ", RGB565(190, 170, 160), 1);
    fb_rect(e, 8, 84, 224, 8, RGB565(30, 36, 46));
    fb_rect(e, 8, 84, b->integrity * 224 / (b->integrity_max > 0 ? b->integrity_max : 1), 8,
            RGB565(80, 170, 220));
    snprintf(buf, sizeof(buf), "%d / %d", b->integrity, b->integrity_max);
    fb_text_right(e, 232, 72, buf, RGB565(220, 228, 235), 1);
    snprintf(buf, sizeof(buf), "ХОД %d / %d", b->turn + 1, b->max_turns);
    fb_text_right(e, 232, 98, buf, RGB565(200, 190, 170), 1);
    for (i = 0; i < 3; i++) {
        fb_text(e, 8, 100 + i * 11, b->log[i], RGB565(170, 185, 205), 1);
    }
    for (i = 0; i < 2; i++) {
        int sel = (i == b->action_cursor);
        int x = 20 + i * 104;
        fb_rect(e, x, 142, 96, 40, sel ? RGB565(238, 228, 190) : RGB565(36, 22, 26));
        fb_frame(e, x, 142, 96, 40, sel ? RGB565(255, 255, 255) : RGB565(110, 70, 70));
        fb_text(e, x + 26, 157, i == 0 ? "УДАР" : "БЛОК",
                sel ? RGB565(12, 14, 18) : RGB565(235, 220, 220), 1);
    }
    render_hints(e, "BOOT - ПОДТВЕРДИТЬ", "VOL- ВВЕРХ", "VOL+ ВНИЗ", "ДОЛГО BOOT - ВЫХОД");
}

static void render_boot(Emu *e)
{
    double t = e->now_ms - e->boot_start_ms;
    int prog = (int)(t * 140.0 / 1200.0);
    if (prog < 0) {
        prog = 0;
    }
    if (prog > 140) {
        prog = 140;
    }
    fb_clear(e, RGB565(6, 8, 13));
    fb_text_center(e, 68, "ВАХАГОЧИ", RGB565(235, 225, 190), 2);
    fb_text_center(e, 96, "ГРЕХ ПРОКЛЯТИЯ", RGB565(200, 45, 45), 1);
    fb_frame(e, 50, 140, 140, 10, RGB565(200, 190, 150));
    fb_rect(e, 52, 142, prog, 6, RGB565(220, 60, 50));
    fb_text_center(e, 160, "ЗАГРУЗКА...", RGB565(150, 165, 185), 1);
    fb_text_center(e, 184, "ЭМУЛЯТОР 240X240 X3", RGB565(90, 105, 125), 1);
    fb_text_center(e, 196, "ЭТАП 3", RGB565(90, 105, 125), 1);
}

/* ==== Яркость и общий рендер ==== */

static void apply_brightness(Emu *e)
{
    double factor = 1.0;
    size_t i;
    int k = e->setting_brightness_idx % 3;
    if (k == 1) {
        factor = 0.70;
    } else if (k == 2) {
        factor = 0.40;
    }
    if (e->g.state == ST_RADAR && e->dim_radar) {
        factor *= 0.20;
    }
    if (e->g.state == ST_MAIN && e->setting_screen_sleep &&
        e->now_ms - e->last_activity_ms > 60000.0) {
        factor *= 0.10;
    }
    if (factor >= 0.999) {
        return;
    }
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        uint16_t p = e->fb[i];
        int r = (int)((p >> 11) & 31u);
        int g = (int)((p >> 5) & 63u);
        int b = (int)(p & 31u);
        r = (int)((double)r * factor);
        g = (int)((double)g * factor);
        b = (int)((double)b * factor);
        e->fb[i] = (uint16_t)(((unsigned)r << 11) | ((unsigned)g << 5) | (unsigned)b);
    }
}

void emu_render(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->g.state == ST_SLEEP) {
        fb_clear(e, RGB565(0, 0, 0));
        return;
    }
    if (e->g.state == ST_BOOT) {
        render_boot(e);
        return;
    }
    switch (e->g.state) {
    case ST_MAIN:
        render_main(e);
        break;
    case ST_MENU:
        render_menu(e);
        break;
    case ST_SUB:
        switch (e->sub_mode) {
        case EMU_SUB_SECTOR:
            render_sub_sector(e);
            break;
        case EMU_SUB_EQUIPMENT:
            render_sub_equipment(e);
            break;
        case EMU_SUB_DURATION:
            render_sub_duration(e);
            break;
        case EMU_SUB_TRAIN:
            render_sub_train(e);
            break;
        case EMU_SUB_UNIT_CARD:
            render_sub_unit_card(e);
            break;
        case EMU_SUB_RELIQUARY:
            render_sub_reliquary(e);
            break;
        case EMU_SUB_CHRONICLE:
            render_sub_chronicle(e);
            break;
        case EMU_SUB_SETTINGS:
            render_sub_settings(e);
            break;
        default:
            render_sub_header(e, "ПОДЭКРАН");
            render_hints(e, "BOOT - -", NULL, NULL, "ДОЛГО BOOT - НАЗАД");
            break;
        }
        break;
    case ST_MISSION_BRIEF:
        render_brief(e);
        break;
    case ST_RADAR:
        render_radar(e);
        break;
    case ST_AMBUSH:
        render_ambush(e);
        break;
    case ST_CARD:
        render_card(e);
        break;
    case ST_ORDER:
        render_order(e);
        break;
    case ST_RESULT:
        render_result(e);
        break;
    case ST_RUBICON:
        render_rubicon(e);
        break;
    case ST_DEATH:
        render_death(e);
        break;
    case ST_MEMORIAL:
        render_memorial(e);
        break;
    case ST_NEW_RECRUIT:
        render_new_recruit(e);
        break;
    case ST_MINIGAME:
        render_minigame(e);
        break;
    case ST_BOSS:
        render_boss(e);
        break;
    case ST_SLEEP:
        fb_clear(e, RGB565(0, 0, 0));
        return;
    case ST_BOOT:
    default:
        render_boot(e);
        break;
    }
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
