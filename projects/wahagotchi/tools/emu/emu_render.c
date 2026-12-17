#include "emu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets_v3_data.h"
#include "combat.h"
#include "content.h"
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

static const char *const PAGE_TITLES[EMU_PAGE_COUNT] = {
    "МОСТИК", "ВЫЛАЗКА", "РИТУАЛ", "ДОСЬЕ",
    "РЕЛИКВАРИЙ", "ХРОНИКА", "КОГИТАТОР"
};

static const int PAGE_ICONS[EMU_PAGE_COUNT] = {
    IC_PAGE_BRIDGE, IC_PAGE_SORTIE, IC_PAGE_RITUAL, IC_PAGE_DOSSIER,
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

static void fb_tint(Emu *e, uint16_t color, int alpha)
{
    size_t i;
    int ar;
    int ag;
    int ab;
    if (alpha <= 0) {
        return;
    }
    if (alpha > 100) {
        alpha = 100;
    }
    ar = (int)((color >> 11) & 31u);
    ag = (int)((color >> 5) & 63u);
    ab = (int)(color & 31u);
    for (i = 0; i < (size_t)(EMU_W * EMU_H); i++) {
        uint16_t p = e->fb[i];
        int r = (int)((p >> 11) & 31u);
        int g = (int)((p >> 5) & 63u);
        int b = (int)(p & 31u);
        r = (r * (100 - alpha) + ar * alpha) / 100;
        g = (g * (100 - alpha) + ag * alpha) / 100;
        b = (b * (100 - alpha) + ab * alpha) / 100;
        e->fb[i] = (uint16_t)(((unsigned)r << 11) | ((unsigned)g << 5) | (unsigned)b);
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

static void draw_v3(Emu *e, const WahV3Image *img, int x, int y, int bright)
{
    draw_v3_scaled(e, img, x, y, 1, bright);
}

static void draw_icon(Emu *e, int icon, int x, int y, int bright)
{
    if (icon < 0 || icon >= WAH_V3_ICONS_COUNT) {
        return;
    }
    draw_v3(e, &wah_v3_icons[icon], x, y, bright);
}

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
    return 6; /* Дредноут: пока спрайт Гвардии */
}

static int asset_state_index(const wah_game *g)
{
    uint16_t maxhp = wah_max_hp(&g->progress, &g->marine);
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        return 4;
    }
    if (g->marine.hp * 2u < maxhp) {
        return 5;
    }
    if (g->marine.activeActionType == WAH_ACTION_RITUAL_ART) {
        return 2;
    }
    if (g->marine.thirst >= 70u) {
        return 3;
    }
    if (g->marine.rage >= 80u) {
        return 4;
    }
    return 0;
}

static void draw_fighter_sprite(Emu *e, int x, int y, int scale, int bright)
{
    int rank = asset_rank_index(&e->g);
    int state = asset_state_index(&e->g);
    int idx = rank * WAH_V3_SPRITE_STATES + state;
    if (idx < 0 || idx >= WAH_V3_SPRITES_COUNT) {
        idx = 0;
    }
    draw_v3_scaled(e, &wah_v3_sprites[idx], x, y, scale, bright);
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

static void render_page_header(Emu *e, int page)
{
    fb_rect(e, 0, 0, EMU_W, 20, EMU_COL_DARK);
    draw_icon(e, PAGE_ICONS[page], 3, 2, 100);
    fb_text(e, 23, 4, PAGE_TITLES[page], EMU_COL_FG, 2);
    fb_rect(e, 0, 19, EMU_W, 1, EMU_COL_FG_DIM);
}

static void render_footer(Emu *e, const char *hint)
{
    char buf[24];
    int w;
    uint16_t tri_c = color_shade(EMU_COL_FG, 75);

    if (hint != NULL && hint[0] != '\0') {
        fb_text_center(e, 211, hint, color_shade(EMU_COL_FG, 70), 1);
    }
    snprintf(buf, sizeof(buf), "%d/7", e->page + 1);
    w = emu_utf8_chars(buf) * 6;
    fb_text(e, (EMU_W - w) / 2, 224, buf, EMU_COL_FG, 1);
    draw_tri(e, (EMU_W - w) / 2 - 14, 224, -1, tri_c);
    draw_tri(e, (EMU_W + w) / 2 + 9, 224, 1, tri_c);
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

    fb_rect(e, x, y, w, h, EMU_COL_DARK);
    fb_frame(e, x, y, w, h, EMU_COL_FG_DIM);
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
    const char *lbl[4] = { "HP", "AR", "TH", "RG" };
    const int icons[4] = { IC_HEART, IC_SHIELD, IC_DROP, IC_FLAME };
    const uint16_t cols[4] = { EMU_COL_FG, EMU_COL_BLUE, EMU_COL_GOLD, EMU_COL_RED_BRIGHT };
    int i;
    uint32_t lvl_xp;
    uint32_t next_xp;
    int xp_pct;

    fb_clear(e, EMU_COL_BG);
    fb_rect(e, 0, 0, EMU_W, 18, EMU_COL_DARK);
    draw_icon(e, IC_PAGE_BRIDGE, 3, 1, 100);
    fb_text(e, 23, 5, "МОСТИК", EMU_COL_FG, 1);
    if (fsm_indicator_60x(&e->g)) {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        uint16_t c = phase ? EMU_COL_GOLD : EMU_COL_GOLD_BRIGHT;
        fb_text_right(e, 236, 5, "[60x]", c, 1);
    }
    fb_rect(e, 0, 17, EMU_W, 1, EMU_COL_FG_DIM);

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

    draw_fighter_sprite(e, 4, 53, 1, 100);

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
        if (e->bridge_exact) {
            snprintf(buf, sizeof(buf), "%s %u/%u", lbl[i], (unsigned)values[i],
                     (unsigned)maxv[i]);
        } else {
            int pct = (maxv[i] > 0u) ? (int)((unsigned)values[i] * 100u / (unsigned)maxv[i]) : 0;
            snprintf(buf, sizeof(buf), "%s %d%%", lbl[i], pct);
        }
        fb_text(e, 124, y + 3, buf, col, 1);
        bar(e, 124, y + 13, 108, 5, (int)values[i], (int)maxv[i], col);
    }
    if (m->rank == WAH_RANK_DEATH_COMPANY) {
        fb_text(e, 104, 148, "РОТА СМЕРТИ", EMU_COL_RED_BRIGHT, 1);
    } else if (m->rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
               m->rank == WAH_RANK_DREADNOUGHT_LIB) {
        fb_text(e, 104, 148, "ДРЕДНОУТ", EMU_COL_GOLD_BRIGHT, 1);
    }

    render_quote(e, 4, 166, 232, 30);

    {
        const char *alarm = "СПОКОЙНО";
        uint16_t acol = color_shade(EMU_COL_FG, 75);
        if (m->rank == WAH_RANK_DEATH_COMPANY) {
            alarm = "ТРЕВОГА: РОТА СМЕРТИ";
            acol = EMU_COL_RED_BRIGHT;
        } else if (m->rage >= 90u) {
            alarm = "ТРЕВОГА: ЧЁРНАЯ ЯРОСТЬ";
            acol = EMU_COL_RED_BRIGHT;
        } else if (m->thirst >= 80u) {
            alarm = "ТРЕВОГА: КРАСНАЯ ЖАЖДА";
            acol = EMU_COL_GOLD_BRIGHT;
        } else if (m->activeActionType == WAH_ACTION_SORTIE) {
            alarm = "ТРЕВОГА: ВЫЛАЗКА";
            acol = EMU_COL_GOLD_BRIGHT;
        } else if (m->activeActionType == WAH_ACTION_PATROL) {
            alarm = "ТРЕВОГА: ПАТРУЛЬ";
            acol = EMU_COL_GOLD_BRIGHT;
        } else if (m->activeActionType == WAH_ACTION_RITUAL_ART) {
            alarm = "ТРЕВОГА: МОЛИТВА";
            acol = EMU_COL_GOLD_BRIGHT;
        } else if (e->g.progress.dailyQuestProgress > 0u && !e->g.progress.dailyQuestClaimed) {
            alarm = "ПРИКАЗ ДНЯ ГОТОВ К СДАЧЕ";
            acol = EMU_COL_FG;
        }
        fb_text_center(e, 199, alarm, acol, 1);
    }
    fb_text_center(e, 211, e->bridge_exact ? "[B] %   ДОЛГО [B] ПРИКАЗ/СОН"
                                           : "[B] ЧИСЛА   ДОЛГО [B] ПРИКАЗ/СОН",
                   color_shade(EMU_COL_FG, 65), 1);
    render_footer(e, NULL);
}

/* ==== 2/7 ВЫЛАЗКА ==== */

static void render_sortie(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    int n = emu_sortie_option_count(e);
    int i;
    char buf[80];
    EmuSortieOpt opt;

    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_SORTIE);
    if (n <= 0) {
        fb_text_center(e, 60, "НЕТ ДОСТУПНЫХ ОПЕРАЦИЙ", EMU_COL_RED_BRIGHT, 1);
    }
    for (i = 0; i < n && i < EMU_LIST_OPTS_MAX; i++) {
        int y = 28 + i * 24;
        uint16_t col = EMU_COL_FG;
        if (!emu_sortie_option_get(e, i, &opt)) {
            continue;
        }
        if (in_list && i == e->sortie_cursor) {
            fb_rect(e, 4, y, 232, 20, EMU_COL_PANEL);
            fb_frame(e, 4, y, 232, 20, EMU_COL_GOLD_BRIGHT);
            col = EMU_COL_GOLD_BRIGHT;
        } else {
            fb_rect(e, 4, y, 232, 20, EMU_COL_DARK);
            fb_frame(e, 4, y, 232, 20, EMU_COL_FG_DIM);
        }
        draw_icon(e, opt.is_patrol ? IC_CLOCK : IC_DAMAGE, 10, y + 2, 100);
        fb_text(e, 32, y + 6, opt.label, col, 1);
        if (in_list && i == e->sortie_cursor) {
            draw_tri(e, 218, y + 7, 1, EMU_COL_GOLD_BRIGHT);
        }
    }
    if (n > 0) {
        int cur = 0;
        if (in_list && n > 0) {
            cur = e->sortie_cursor % n;
            if (cur < 0) {
                cur += n;
            }
        }
        if (!emu_sortie_option_get(e, cur, &opt)) {
            opt.is_patrol = 0;
            opt.val = 2;
        }
        fb_rect(e, 4, 176, 232, 28, EMU_COL_DARK);
        fb_frame(e, 4, 176, 232, 28, EMU_COL_FG_DIM);
        if (e->g.marine.activeActionType != WAH_ACTION_NONE) {
            fb_text_center(e, 181, "БОЕЦ ЗАНЯТ", EMU_COL_GOLD_BRIGHT, 1);
            fb_text_center(e, 191, "ПАТРУЛЬ/ВЫЛАЗКА/МОЛИТВА", EMU_COL_STEEL, 1);
        } else if (opt.is_patrol) {
            snprintf(buf, sizeof(buf), "АВТОНОМНЫЙ ПАТРУЛЬ %d Ч", opt.val);
            fb_text_center(e, 181, buf, EMU_COL_GOLD, 1);
            fb_text_center(e, 191, "ФРАГИ, УРОН, XP, ШАНС РЕЛИКВИИ", EMU_COL_STEEL, 1);
        } else if (opt.val == 5) {
            fb_text_center(e, 181, "АКТИВНАЯ ВЫЛАЗКА 5 МИН", EMU_COL_GOLD, 1);
            fb_text_center(e, 191, "4 КОЛЬЦА, ПАТРИАРХ С 04:30", EMU_COL_RED_BRIGHT, 1);
        } else {
            snprintf(buf, sizeof(buf), "АКТИВНАЯ ВЫЛАЗКА %d МИН", opt.val);
            fb_text_center(e, 181, buf, EMU_COL_GOLD, 1);
            fb_text_center(e, 191, "3 КОЛЬЦА, ЛУЧ 2.5 С", EMU_COL_STEEL, 1);
        }
    }
    render_footer(e, in_list ? "[A/C] ВЫБОР [B] СТАРТ ДОЛГО [B] НАЗАД"
                             : "[A/C] СТРАНИЦА [B] ВЫБОР");
}

/* ==== 3/7 РИТУАЛ ==== */

static void render_ritual(Emu *e)
{
    int in_list = (e->g.state == ST_LIST);
    static const char *const NAMES[4] = {
        "РЕМОНТ", "АПОТЕКАРИОН", "КРАСНАЯ ЧАША", "ИСКУССТВО/МОЛИТВА"
    };
    static const char *const EFF[4] = {
        "AR +10 ЗА 1 РЕКВ./AR", "HP +10 ЗА 2 РЕКВ./HP",
        "TH -20, RG +5", "TH -15, RG -5"
    };
    static const char *const PRICE[4] = {
        "ЦЕНА: 1 РЕКВ. ЗА AR", "ЦЕНА: 2 РЕКВ. ЗА HP",
        "ЦЕНА: 20 РЕКВ.", "15-30 МИН, 0 РЕКВ."
    };
    static const int ICONS[4] = { IC_SHIELD, IC_HEART, IC_DROP, IC_STAR };
    int i;
    char buf[64];

    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_RITUAL);
    snprintf(buf, sizeof(buf), "РЕКВ: %u", (unsigned)e->g.progress.requisitionPoints);
    fb_text_right(e, 236, 6, buf, EMU_COL_GOLD_BRIGHT, 1);
    if (e->g.marine.rank == WAH_RANK_DEATH_COMPANY) {
        fb_text_center(e, 20, "РОТА СМЕРТИ: РИТУАЛ ЗАПРЕЩЕН", EMU_COL_RED_BRIGHT, 1);
    }
    for (i = 0; i < 4; i++) {
        int y = 30 + i * 38;
        uint16_t col = EMU_COL_FG;
        if (in_list && i == e->ritual_cursor) {
            fb_rect(e, 4, y, 232, 34, EMU_COL_PANEL);
            fb_frame(e, 4, y, 232, 34, EMU_COL_GOLD_BRIGHT);
            col = EMU_COL_GOLD_BRIGHT;
        } else {
            fb_rect(e, 4, y, 232, 34, EMU_COL_DARK);
            fb_frame(e, 4, y, 232, 34, EMU_COL_FG_DIM);
        }
        draw_icon(e, ICONS[i], 10, y + 8, 100);
        fb_text(e, 32, y + 4, NAMES[i], col, 1);
        fb_text(e, 32, y + 14, EFF[i], EMU_COL_STEEL, 1);
        fb_text(e, 32, y + 24, PRICE[i], color_shade(EMU_COL_FG, 75), 1);
    }
    render_footer(e, in_list ? "[A/C] ВЫБОР [B] ВЫПОЛНИТЬ ДОЛГО [B] НАЗАД"
                             : "[A/C] СТРАНИЦА [B] ВЫБОР");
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
    uint16_t maxhp = wah_max_hp(&e->g.progress, m);
    uint16_t maxar = wah_max_armor(&e->g.progress, m);
    uint32_t cur_xp;
    uint32_t next_xp;

    if (br > WAH_RANK_SANGUINARY_GUARD) {
        br = WAH_RANK_SANGUINARY_GUARD;
    }
    w = wah_combat_weapon(br);
    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_DOSSIER);

    snprintf(buf, sizeof(buf), "РАНГ: %s   УР. %u/20", wah_rank_name(m->rank),
             (unsigned)m->level);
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
            put_line(e, &y, "3 РЕЛИКВИИ IV + ПЕРО ПРИМАРХА", EMU_COL_GOLD);
            if (ok) {
                put_line(e, &y, "УСЛОВИЯ ВЫПОЛНЕНЫ", EMU_COL_FG);
            } else if (!open) {
                put_line(e, &y, "ПУТЬ ЗАКРЫТ (БЫЛ СРЫВ)", EMU_COL_RED_BRIGHT);
            } else {
                snprintf(buf, sizeof(buf), "НЕ ВЫПОЛНЕНО: ТИР IV %u/3",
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

    render_footer(e, e->g.state == ST_LIST ? "ДОЛГО [B] НАЗАД" : "[A/C] СТРАНИЦА [B] ВЫБОР");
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

    fb_clear(e, EMU_COL_BG);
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
    render_footer(e, in_list ? "[A/C] КУРСОР [B] ВКЛАДКА ДОЛГО [B] ВЫХОД"
                             : "[A/C] СТРАНИЦА [B] ОТКРЫТЬ");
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

    fb_clear(e, EMU_COL_BG);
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
    render_footer(e, in_list ? "[A/C] СКРОЛЛ [B] ВКЛАДКА ДОЛГО [B] ВЫХОД"
                             : "[A/C] СТРАНИЦА [B] ОТКРЫТЬ");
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

    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_COGITATOR);
    snprintf(value[0], sizeof(value[0]), "ЯРКОСТЬ: %d%%", BRIGHT[e->brightness_idx % 4]);
    snprintf(sub[0], sizeof(sub[0]), "ПОДСВЕТКА ЭКРАНА");
    snprintf(value[1], sizeof(value[1]), "ЗВУК: %s", e->sound_on ? "ВКЛ" : "ВЫКЛ");
    snprintf(sub[1], sizeof(sub[1]), "СИНТЕЗ КВАДРАТНЫХ ВОЛН");
    snprintf(value[2], sizeof(value[2]), "ВРЕМЯ: %s",
             (game_time_scale(&e->g) == 60u) ? "60x" : "1x");
    snprintf(sub[2], sizeof(sub[2]), "ТЕСТ-РЕЖИМ: ТАЙМЕРЫ /60, XP X5");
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
    if (game_time_scale(&e->g) == 60u) {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_right(e, 236, 6, "[60x]", phase ? EMU_COL_GOLD : EMU_COL_GOLD_BRIGHT, 1);
    }
    render_footer(e, in_list ? "[A/C] ВЫБОР [B] ИЗМЕНИТЬ ДОЛГО [B] НАЗАД"
                             : "[A/C] СТРАНИЦА [B] ВЫБОР");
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

static uint16_t kind_color(uint8_t kind)
{
    switch (kind) {
    case WAH_BLIP_SINGLE:
        return EMU_COL_FG;
    case WAH_BLIP_SWARM:
        return EMU_COL_GOLD_BRIGHT;
    case WAH_BLIP_JUMPER:
        return EMU_RGB565(80, 170, 255);
    case WAH_BLIP_SHOOTER:
        return EMU_RGB565(255, 180, 60);
    case WAH_BLIP_PATRIARCH:
        return EMU_COL_RED_BRIGHT;
    default:
        return EMU_COL_FG;
    }
}

static void draw_blip_shape(Emu *e, int x, int y, uint8_t kind, uint16_t col, int bright,
                            int pulse)
{
    uint16_t c = color_shade(col, bright);
    switch (kind) {
    case WAH_BLIP_SINGLE:
        fb_fill_circle(e, x, y, 2, c);
        break;
    case WAH_BLIP_SWARM:
        fb_fill_circle(e, x - 3, y, 2, c);
        fb_fill_circle(e, x + 3, y, 2, c);
        fb_fill_circle(e, x, y - 3, 2, c);
        fb_fill_circle(e, x, y + 1, 2, c);
        if (pulse) {
            fb_circle(e, x, y, 5, color_shade(EMU_COL_GOLD, bright));
        }
        break;
    case WAH_BLIP_JUMPER:
        fb_fill_circle(e, x, y, 2, c);
        fb_px(e, x, y - 4, c);
        fb_px(e, x, y + 4, c);
        fb_px(e, x - 4, y, c);
        fb_px(e, x + 4, y, c);
        break;
    case WAH_BLIP_SHOOTER:
        fb_frame(e, x - 3, y - 3, 7, 7, c);
        fb_fill_circle(e, x, y, 1, c);
        break;
    case WAH_BLIP_PATRIARCH:
        fb_fill_circle(e, x, y, 8, c);
        fb_circle(e, x, y, 11 + (pulse ? 2 : 0), EMU_COL_RED_BRIGHT);
        fb_circle(e, x, y, 8, EMU_COL_RED);
        break;
    default:
        fb_fill_circle(e, x, y, 2, c);
        break;
    }
}

static int blip_radius(const wah_radar *r, uint8_t ring)
{
    int rings = (int)r->rings;
    int radius;
    if (rings < 2) {
        return 24;
    }
    radius = 82 - (int)ring * 62 / (rings - 1);
    if (radius < 14) {
        radius = 14;
    }
    return radius;
}

static void render_radar(Emu *e)
{
    const wah_marine *m = &e->g.marine;
    const wah_radar *r = &e->g.radar;
    int cx = 120;
    int cy = 120;
    int i;
    int crit_ready = 0;
    int visible = 0;
    uint16_t maxhp = wah_max_hp(&e->g.progress, m);
    uint16_t maxar = wah_max_armor(&e->g.progress, m);
    char buf[80];
    uint32_t remain;
    uint32_t crit_window = wah_combat_crit_window_ms(&e->g);
    int boss_idx = -1;

    fb_clear(e, EMU_COL_BG);
    fb_fill_circle(e, cx, cy, 89, EMU_RGB565(4, 14, 7));
    fb_circle(e, cx, cy, 90, EMU_COL_FG_DIM);
    fb_circle(e, cx, cy, 88, color_shade(EMU_COL_FG, 45));
    for (i = 0; i < (int)r->rings; i++) {
        fb_circle(e, cx, cy, blip_radius(r, (uint8_t)i),
                  (i == 0) ? color_shade(EMU_COL_FG, 60) : color_shade(EMU_COL_FG, 32));
    }
    /* засечки на внешнем кольце */
    for (i = 0; i < 12; i++) {
        double a = (double)i * 30.0 * PI_D / 180.0;
        int x0 = cx + (int)(sin(a) * 86.0);
        int y0 = cy - (int)(cos(a) * 86.0);
        int x1 = cx + (int)(sin(a) * 90.0);
        int y1 = cy - (int)(cos(a) * 90.0);
        fb_line(e, x0, y0, x1, y1, color_shade(EMU_COL_FG, 50));
    }

    /* луч */
    {
        double a = (double)(r->beam_angle % 360u) * PI_D / 180.0;
        int ex = cx + (int)(sin(a) * 85.0);
        int ey = cy - (int)(cos(a) * 85.0);
        double a2 = (double)((r->beam_angle + 355u) % 360u) * PI_D / 180.0;
        int tx = cx + (int)(sin(a2) * 85.0);
        int ty = cy - (int)(cos(a2) * 85.0);
        fb_line(e, cx, cy, tx, ty, color_shade(EMU_COL_FG, 35));
        fb_line(e, cx, cy, ex, ey, EMU_COL_FG);
    }

    if (r->auspex_ms > 0u) {
        fb_circle(e, cx, cy, 87, EMU_COL_BLUE);
        fb_circle(e, cx, cy, 84, color_shade(EMU_COL_BLUE, 70));
    }

    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &r->blips[i];
        int is_vis;
        int fade = 0;
        int radius;
        double ang;
        int bx;
        int by;
        int pulse;
        uint16_t col;
        if (!b->active || b->venting) {
            continue;
        }
        if (b->kind == WAH_BLIP_PATRIARCH) {
            boss_idx = i;
        }
        is_vis = ((b->lit && b->lit_age_ms < r->fade_ms) || r->auspex_ms > 0u) ? 1 : 0;
        if (!is_vis) {
            continue;
        }
        visible = 1;
        if (b->lit && b->lit_age_ms < crit_window) {
            crit_ready = 1;
        }
        if (b->lit && r->fade_ms > 0u) {
            uint32_t age = b->lit_age_ms;
            if (age < r->fade_ms) {
                fade = 100 - (int)(age * 100u / r->fade_ms);
            } else {
                fade = 0;
            }
        }
        if (fade < 25) {
            fade = 25;
        }
        if (r->auspex_ms > 0u && !b->lit) {
            fade = 60;
        }
        radius = blip_radius(r, b->ring);
        ang = (double)(b->angle % 360u) * PI_D / 180.0;
        bx = cx + (int)(sin(ang) * (double)radius + 0.5);
        by = cy - (int)(cos(ang) * (double)radius + 0.5);
        pulse = ((int)(e->now_ms / 180.0)) & 1;
        col = kind_color(b->kind);
        if (b->kind == WAH_BLIP_SWARM && pulse) {
            fade = (fade > 70) ? fade : 70;
        }
        draw_blip_shape(e, bx, by, b->kind, col, fade, pulse);
        if (b->lit && b->lit_age_ms < crit_window) {
            fb_circle(e, bx, by, 7, EMU_COL_WHITE);
            fb_px(e, bx, by - 9, EMU_COL_GOLD_BRIGHT);
        }
        if (b->kind == WAH_BLIP_PATRIARCH) {
            int tx = (bx < cx) ? (bx - 20) : (bx + 11);
            if (tx < 2) {
                tx = 2;
            }
            if (tx > 214) {
                tx = 214;
            }
            snprintf(buf, sizeof(buf), "Ф%u", (unsigned)b->phase);
            fb_text(e, tx, by - 4, buf, EMU_COL_RED_BRIGHT, 1);
        }
    }

    /* центральный маркер */
    fb_circle(e, cx, cy, 5, EMU_COL_FG_DIM);
    fb_line(e, cx - 7, cy, cx + 7, cy, EMU_COL_FG);
    fb_line(e, cx, cy - 7, cx, cy + 7, EMU_COL_FG);
    fb_fill_circle(e, cx, cy, 2, EMU_COL_WHITE);

    /* Верхняя строка HUD: HP / таймер / AR */
    fb_rect(e, 0, 0, EMU_W, 16, EMU_COL_DARK);
    draw_icon(e, IC_HEART, 1, 0, 100);
    snprintf(buf, sizeof(buf), "HP %u", (unsigned)m->hp);
    fb_text(e, 19, 5, buf, EMU_COL_FG, 1);
    bar(e, 52, 6, 52, 5, (int)m->hp, (int)maxhp, EMU_COL_FG);
    remain = (r->duration_ms > r->elapsed_ms) ? (r->duration_ms - r->elapsed_ms) : 0u;
    snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(remain / 60000u),
             (unsigned)((remain / 1000u) % 60u));
    fb_text_center(e, 5, buf, EMU_COL_WHITE, 1);
    bar(e, 134, 6, 52, 5, (int)m->armor, (int)maxar, EMU_COL_BLUE);
    snprintf(buf, sizeof(buf), "AR %u", (unsigned)m->armor);
    fb_text(e, 190, 5, buf, EMU_COL_BLUE, 1);
    draw_icon(e, IC_SHIELD, 218, 0, 100);

    /* Вторая строка: TH/RG, нагрев, способность */
    fb_rect(e, 0, 16, EMU_W, 14, EMU_COL_DARK);
    snprintf(buf, sizeof(buf), "TH%u RG%u", (unsigned)m->thirst, (unsigned)m->rage);
    fb_text(e, 3, 20, buf, EMU_COL_GOLD, 1);
    {
        uint16_t hc = (r->heat >= 85u) ? EMU_COL_RED_BRIGHT
                      : (r->heat >= 60u) ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG;
        if (r->jammed) {
            int phase = ((int)(e->now_ms / 250.0)) & 1;
            snprintf(buf, sizeof(buf), "JAM! %u", (unsigned)r->heat);
            fb_text(e, 72, 20, buf, phase ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT, 1);
        } else {
            snprintf(buf, sizeof(buf), "ЖАР%u", (unsigned)r->heat);
            fb_text(e, 72, 20, buf, hc, 1);
        }
        bar(e, 124, 21, 54, 6, (int)r->heat, 100, hc);
    }
    {
        const char *ab = "НЕТ [C]";
        uint16_t acol = color_shade(EMU_COL_STEEL, 70);
        if (m->rank == WAH_RANK_DREADNOUGHT_LIB) {
            if (r->elapsed_ms >= r->auspex_ready_ms) {
                ab = "КОПЬЁ";
                acol = EMU_COL_BLUE;
            } else {
                snprintf(buf, sizeof(buf), "CD %u", (unsigned)((r->auspex_ready_ms - r->elapsed_ms + 999u) / 1000u));
                ab = buf;
            }
        } else if (wah_marine_base_rank(m) >= WAH_RANK_SERGEANT) {
            if (r->elapsed_ms >= r->auspex_ready_ms) {
                ab = "АУСПЕКС";
                acol = EMU_COL_FG;
            } else {
                snprintf(buf, sizeof(buf), "CD %u", (unsigned)((r->auspex_ready_ms - r->elapsed_ms + 999u) / 1000u));
                ab = buf;
            }
        }
        fb_text_right(e, 236, 20, ab, acol, 1);
    }

    /* Индикатор окна выстрела */
    {
        const char *st = "ПОИСК ЦЕЛИ";
        uint16_t sc = color_shade(EMU_COL_FG, 65);
        int blink = ((int)(e->now_ms / 220.0)) & 1;
        if (r->parry_active) {
            st = "ПАРИРОВАТЬ! [B]";
            sc = blink ? EMU_COL_RED_BRIGHT : EMU_COL_GOLD_BRIGHT;
        } else if (crit_ready) {
            st = "КРИТ! [B]";
            sc = blink ? EMU_COL_WHITE : EMU_COL_GOLD_BRIGHT;
        } else if (visible) {
            st = "ЦЕЛЬ ВИДНА";
            sc = EMU_COL_FG;
        }
        fb_rect(e, 50, 32, 140, 11, EMU_COL_BG);
        fb_text_center(e, 34, st, sc, 1);
    }
    if (boss_idx >= 0) {
        const wah_blip *b = &r->blips[boss_idx];
        snprintf(buf, sizeof(buf), "ПАТРИАРХ %u/%u Ф%u", (unsigned)b->hp,
                 (unsigned)b->max_hp, (unsigned)b->phase);
        fb_rect(e, 52, 44, 136, 10, EMU_COL_BG);
        fb_text_center(e, 46, buf, EMU_COL_RED_BRIGHT, 1);
        bar(e, 70, 56, 100, 5, (int)b->hp, (int)b->max_hp, EMU_COL_RED_BRIGHT);
    }
    /* Низ: подсказки или эвакуация */
    if (r->c_down) {
        int phase = ((int)(e->now_ms / 200.0)) & 1;
        fb_text_center(e, 212, "ЭВАКУАЦИЯ...", phase ? EMU_COL_GOLD_BRIGHT : EMU_COL_RED_BRIGHT, 1);
        bar(e, 50, 224, 140, 8, (int)r->c_hold_ms, (int)WAH_EVAC_HOLD_MS, EMU_COL_GOLD_BRIGHT);
    } else {
        fb_text_center(e, 212, "B ОГОНЬ  A СБРОС  C АУСПЕКС", color_shade(EMU_COL_FG, 70), 1);
        fb_text_center(e, 225, "УДЕРЖАНИЕ C 3С - ЭВАКУАЦИЯ", color_shade(EMU_COL_STEEL, 75), 1);
    }

    /* Вспышка попадания/крита/парирования */
    if (e->flash_until_ms > e->now_ms && e->flash_text[0] != '\0') {
        double rem = e->flash_until_ms - e->now_ms;
        int alpha = (int)(rem / 10.0);
        if (alpha > 22) {
            alpha = 22;
        }
        fb_tint(e, e->flash_color, alpha);
        fb_rect(e, 40, 184, 160, 15, EMU_COL_DARK);
        fb_frame(e, 40, 184, 160, 15, e->flash_color);
        fb_text_center(e, 188, e->flash_text, e->flash_color, 1);
    }
}

/* ==== Итоги ==== */

static void render_result(Emu *e)
{
    const wah_report *rep = &e->g.report;
    char buf[96];
    int y = 54;
    int is_evac = (rep->kind == WAH_REPORT_EVAC || rep->evac) ? 1 : 0;
    int is_patrol = (rep->kind == WAH_REPORT_PATROL) ? 1 : 0;

    fb_clear(e, EMU_COL_BG);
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
    if (is_evac) {
        fb_text_center(e, 194, "30% XP, БЕЗ РЕКВИЗИЦИИ, +15% RG", EMU_COL_STEEL, 1);
    } else if (is_patrol) {
        fb_text_center(e, 194, "ВОЗВРАЩЕНИЕ ИЗ ПАТРУЛЯ", EMU_COL_STEEL, 1);
    }
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 215, "[B] ПРОДОЛЖИТЬ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* ==== Гибель, мемориал, новичок, патруль ==== */

static void render_death(Emu *e)
{
    char buf[120];
    uint8_t cause = e->g.deathCause;
    const wah_memorial_entry *me = NULL;

    fb_clear(e, EMU_RGB565(18, 4, 6));
    fb_frame(e, 6, 6, 228, 228, EMU_COL_RED);
    draw_v3_scaled(e, &wah_v3_icons[IC_SKULL], 104, 16, 2, 100);
    fb_text_center(e, 56, "ГИБЕЛЬ", EMU_COL_RED_BRIGHT, 2);
    fb_text_center(e, 80, death_cause_text(cause), EMU_COL_GOLD_BRIGHT, 1);
    if (e->g.memorialCount > 0u) {
        me = &e->g.memorial[e->g.memorialCount - 1u];
        fb_text_center(e, 100, me->name, EMU_COL_WHITE, 2);
        snprintf(buf, sizeof(buf), "%s   ФРАГОВ: %u", wah_rank_name(me->rank),
                 (unsigned)me->kills);
        fb_text_center(e, 120, buf, EMU_COL_GOLD, 1);
    }
    fb_text_center(e, 144, "ПАМЯТЬ О НЁМ ЖИВА В ХРОНИКЕ", EMU_COL_STEEL, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[B] К МЕМОРИАЛУ",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

static void render_memorial(Emu *e)
{
    int count = (int)e->g.memorialCount;
    int cursor = e->memorial_cursor;
    int visible = 7;
    int start;
    int i;
    char buf[64];

    fb_clear(e, EMU_COL_BG);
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
            int y = 36 + (i - start) * 24;
            int sel = (i == cursor);
            fb_rect(e, 4, y, 232, 21, sel ? EMU_COL_PANEL : EMU_COL_DARK);
            fb_frame(e, 4, y, 232, 21, sel ? EMU_COL_GOLD_BRIGHT : EMU_COL_FG_DIM);
            fb_text(e, 8, y + 3, me->name, EMU_COL_WHITE, 1);
            fb_text_right(e, 232, y + 3, wah_rank_name(me->rank), EMU_COL_GOLD, 1);
            snprintf(buf, sizeof(buf), "ФРАГИ: %u  ПРИЧИНА: %s", (unsigned)me->kills,
                     death_cause_text(me->cause));
            fb_text(e, 8, y + 12, buf, EMU_COL_STEEL, 1);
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

    fb_clear(e, EMU_COL_BG);
    fb_text_center(e, 8, "НОВЫЙ РЕКРУТ", EMU_COL_GOLD_BRIGHT, 2);
    fb_rect(e, 30, 26, 180, 1, EMU_COL_FG_DIM);
    draw_fighter_sprite(e, 72, 32, 1, 100);
    fb_text_center(e, 150, e->g.marine.name[0] ? e->g.marine.name : "БРАТ НОВИЧОК",
                   EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "СКАУТ  LV %u", (unsigned)e->g.marine.level);
    fb_text_center(e, 168, buf, EMU_COL_GOLD, 1);
    fb_text_center(e, 184, "ПРИНЯТЬ ПРИСЯГУ И ВСТАТЬ В СТРОЙ", EMU_COL_STEEL, 1);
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

    fb_clear(e, EMU_COL_BG);
    render_page_header(e, EMU_PAGE_SORTIE);
    fb_text_center(e, 28, "АВТОНОМНЫЙ ПАТРУЛЬ", EMU_COL_GOLD_BRIGHT, 1);
    draw_v3_scaled(e, &wah_v3_icons[IC_CLOCK], 104, 46, 2, 100);
    snprintf(buf, sizeof(buf), "%u Ч", (unsigned)(m->actionParam ? m->actionParam : 1u));
    fb_text_center(e, 90, buf, EMU_COL_WHITE, 2);
    snprintf(buf, sizeof(buf), "ДО ВОЗВРАЩЕНИЯ: %u:%02u:%02u",
             (unsigned)(rem / 3600u), (unsigned)((rem / 60u) % 60u),
             (unsigned)(rem % 60u));
    fb_text_center(e, 116, buf, EMU_COL_FG, 1);
    fb_text_center(e, 134, "ФРАГИ, УРОН, XP И РЕЛИКВИИ - ПО ВОЗВРАЩЕНИИ", EMU_COL_STEEL, 1);
    {
        int phase = ((int)(e->now_ms / 500.0)) & 1;
        fb_text_center(e, 214, "[B] НА МОСТИК",
                       phase ? EMU_COL_FG : color_shade(EMU_COL_FG, 65), 1);
    }
}

/* ==== STATE_TITLE, загрузка, сон ==== */

static void render_title(Emu *e)
{
    char status[64];
    int phase = ((int)(e->now_ms / 500.0)) & 1;

    fb_clear(e, EMU_COL_BG);
    draw_v3(e, &wah_v3_emblems[0], 88, 8, 100);
    fb_frame(e, 16, 78, 208, 38, EMU_COL_GOLD);
    fb_frame(e, 19, 81, 202, 32, EMU_COL_FG_DIM);
    fb_text_center(e, 86, "WAHAGOTCHI", EMU_COL_FG, 2);
    fb_text_center(e, 104, "BLOOD ANGELS // v3.0", EMU_COL_GOLD_BRIGHT, 1);
    if (!e->had_save || e->g.newRecruit) {
        snprintf(status, sizeof(status), "%s", "НОВЫЙ РЕКРУТ");
    } else {
        fsm_title_status(&e->g, status, sizeof(status));
    }
    fb_text_center(e, 128, status, EMU_COL_WHITE, 1);
    fb_rect(e, 40, 140, 160, 1, EMU_COL_FG_DIM);
    fb_text_center(e, 150, "ЭМБЛЕМА КРОВАВЫХ АНГЕЛОВ", color_shade(EMU_COL_STEEL, 70), 1);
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
    fb_clear(e, EMU_COL_BG);
    draw_v3(e, &wah_v3_emblems[0], 88, 42, 70);
    fb_text_center(e, 118, "WAHAGOTCHI", EMU_COL_FG, 2);
    fb_text_center(e, 136, "BLOOD ANGELS // v3.0", EMU_COL_GOLD, 1);
    bar(e, 40, 166, 160, 8, pct, 100, EMU_COL_FG);
    fb_text_center(e, 182, "ЗАГРУЗКА КОГИТАТОРА...", EMU_COL_STEEL, 1);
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

void emu_render(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->g.state == ST_SLEEP) {
        fb_clear(e, EMU_RGB565(0, 0, 0));
        return;
    }
    if (e->g.state == ST_BOOT) {
        render_boot(e);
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
        case EMU_PAGE_DOSSIER:
            render_dossier(e);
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
        case EMU_PAGE_SORTIE:
            render_sortie(e);
            break;
        case EMU_PAGE_RITUAL:
            render_ritual(e);
            break;
        case EMU_PAGE_DOSSIER:
            render_dossier(e);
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
