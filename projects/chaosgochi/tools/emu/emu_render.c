#include "emu.h"

#include <stdio.h>
#include <string.h>

#include "font6x8.h"

/* ---------- примитивы ---------- */

void emu_fb_clear(uint16_t *fb, uint16_t c)
{
    int i;
    for (i = 0; i < EMU_W * EMU_H; i++) fb[i] = c;
}

void emu_fb_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    int xx, yy;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > EMU_W) w = EMU_W - x;
    if (y + h > EMU_H) h = EMU_H - y;
    for (yy = y; yy < y + h; yy++) {
        uint16_t *row = fb + yy * EMU_W;
        for (xx = x; xx < x + w; xx++) row[xx] = c;
    }
}

static uint16_t blend565(uint16_t a, uint16_t b, int alpha255)
{
    int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
    int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
    int ia = 255 - alpha255;
    int r = (ar * ia + br * alpha255) / 255;
    int g = (ag * ia + bg * alpha255) / 255;
    int bl = (ab * ia + bb * alpha255) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

void emu_fb_blend(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int alpha)
{
    int xx, yy;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > EMU_W) w = EMU_W - x;
    if (y + h > EMU_H) h = EMU_H - y;
    for (yy = y; yy < y + h; yy++) {
        uint16_t *row = fb + yy * EMU_W;
        for (xx = x; xx < x + w; xx++) row[xx] = blend565(row[xx], c, alpha);
    }
}

void emu_fb_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = x1 - x0, dy = y1 - y0;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    int err, e2;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    err = (dx > dy ? dx : -dy) / 2;
    for (;;) {
        if (x0 >= 0 && x0 < EMU_W && y0 >= 0 && y0 < EMU_H) fb[y0 * EMU_W + x0] = c;
        if (x0 == x1 && y0 == y1) break;
        e2 = err;
        if (e2 > -dx) { err -= dy; x0 += sx; }
        if (e2 < dy) { err += dx; y0 += sy; }
    }
}

static uint32_t utf8_next(const char **pp)
{
    const unsigned char *p = (const unsigned char *)*pp;
    uint32_t cp;
    if (*p < 0x80) { cp = *p; *pp += 1; }
    else if ((*p & 0xE0) == 0xC0 && p[1]) {
        cp = ((uint32_t)(*p & 0x1F) << 6) | (p[1] & 0x3F); *pp += 2;
    } else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
        cp = ((uint32_t)(*p & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        *pp += 3;
    } else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        cp = ((uint32_t)(*p & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
             ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        *pp += 4;
    } else { cp = '?'; *pp += 1; }
    return cp;
}

static uint32_t up_cp(uint32_t cp)
{
    if (cp >= 0x0430u && cp <= 0x044Fu) return cp - 0x20u;
    if (cp == 0x0451u) return 0x0401u;
    if (cp >= 'a' && cp <= 'z') return cp - 32u;
    return cp;
}

int emu_text_w(const char *s, int scale)
{
    int best = 0, cur = 0;
    while (*s) {
        if (*s == '\n') { if (cur > best) best = cur; cur = 0; s++; }
        else { utf8_next(&s); cur += 6 * scale; }
    }
    if (cur > best) best = cur;
    return best;
}

void emu_text(uint16_t *fb, int x, int y, const char *s, uint16_t c, int scale)
{
    int cx = x, cy = y;
    const char *p = s;
    while (*p) {
        uint32_t cp;
        uint8_t rows[7];
        int r, col;
        if (*p == '\n') { p++; cx = x; cy += 8 * scale; continue; }
        cp = up_cp(utf8_next(&p));
        font_glyph(cp, rows);
        for (r = 0; r < 7; r++) {
            for (col = 0; col < 5; col++) {
                if (rows[r] & (1u << (4 - col))) {
                    int px = cx + col * scale, py = cy + r * scale;
                    if (scale == 1) {
                        if (px >= 0 && px < EMU_W && py >= 0 && py < EMU_H)
                            fb[py * EMU_W + px] = c;
                    } else {
                        emu_fb_rect(fb, px, py, scale, scale, c);
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

void emu_text_center(uint16_t *fb, int y, const char *s, uint16_t c, int scale)
{
    int w = emu_text_w(s, scale);
    emu_text(fb, (EMU_W - w) / 2, y, s, c, scale);
}

static void text_wrap(uint16_t *fb, int x, int y, int maxw, const char *s,
                      uint16_t c, int scale)
{
    char line[128];
    int li = 0;
    const char *p = s;
    while (*p && y < EMU_H - 8 * scale) {
        const char *start = p;
        int w = 0;
        while (*p && *p != '\n') {
            const char *q = p;
            (void)utf8_next(&q);
            if (w + 6 * scale > maxw && p != start) break;
            w += 6 * scale;
            p = q;
        }
        li = (int)(p - start);
        if (li > (int)sizeof(line) - 1) li = (int)sizeof(line) - 1;
        memcpy(line, start, (size_t)li);
        line[li] = 0;
        emu_text(fb, x, y, line, c, scale);
        y += 8 * scale;
        if (*p == '\n') { p++; y += 2; }
        else if (*p && p != start && li == 0) break;
        else if (*p && p == start) { /* один слишком длинный символ */ utf8_next(&p); }
    }
}

/* ---------- отрисовка ассетов ---------- */

void emu_draw_bg(uint16_t *fb, const EmuAssets *a, int idx)
{
    const uint8_t *rec;
    uint16_t pal[16];
    const uint8_t *pix;
    int i, x, y;
    if (!a || !a->blob || idx < 0 || idx >= 14) return;
    rec = a->blob + a->bg_off + idx * 28832;
    for (i = 0; i < 16; i++) {
        pal[i] = (uint16_t)(rec[2 * i] | (rec[2 * i + 1] << 8));
    }
    pix = rec + 32;
    for (y = 0; y < 240; y++) {
        for (x = 0; x < 120; x++) {
            uint8_t b = pix[y * 120 + x];
            fb[y * EMU_W + 2 * x] = pal[b >> 4];
            fb[y * EMU_W + 2 * x + 1] = pal[b & 15];
        }
    }
}

static void draw_clip_record(uint16_t *fb, const uint8_t *rec, int frame,
                             int dx, int dy, int scale)
{
    uint16_t pal[16];
    int i, x, y;
    const uint8_t *pix;
    if (!rec) return;
    if (frame < 0 || frame > 3) frame = 0;
    for (i = 0; i < 16; i++) {
        pal[i] = (uint16_t)(rec[2 * i] | (rec[2 * i + 1] << 8));
    }
    pix = rec + 32 + frame * 5376;
    for (y = 0; y < 112; y++) {
        for (x = 0; x < 48; x++) {
            uint8_t b = pix[y * 48 + x];
            uint8_t hi = b >> 4, lo = b & 15;
            int px = dx + 2 * x * scale, py = dy + y * scale;
            if (hi) emu_fb_rect(fb, px, py, scale, scale, pal[hi]);
            if (lo) emu_fb_rect(fb, px + scale, py, scale, scale, pal[lo]);
        }
    }
}

void emu_draw_clip(uint16_t *fb, const EmuAssets *a, int rank, int state, int frame,
                   int x, int y, int scale)
{
    if (!a || !a->blob || rank < 1 || rank > 9 || state < 1 || state > 9) return;
    draw_clip_record(fb, a->blob + a->clip_off +
                     ((rank - 1) * 9 + (state - 1)) * 21536, frame, x, y, scale);
}

static void draw_figure(uint16_t *fb, const EmuAssets *a, int rank, int frame,
                        int x, int y, int scale)
{
    uint32_t off, sz;
    if (!a || !a->blob || rank < 1 || rank > 9) return;
    off = (uint32_t)(a->blob[a->fidx_off + 8 * (rank - 1)] |
                     (a->blob[a->fidx_off + 8 * (rank - 1) + 1] << 8) |
                     (a->blob[a->fidx_off + 8 * (rank - 1) + 2] << 16) |
                     (a->blob[a->fidx_off + 8 * (rank - 1) + 3] << 24));
    sz = (uint32_t)(a->blob[a->fidx_off + 8 * (rank - 1) + 4] |
                    (a->blob[a->fidx_off + 8 * (rank - 1) + 5] << 8) |
                    (a->blob[a->fidx_off + 8 * (rank - 1) + 6] << 16) |
                    (a->blob[a->fidx_off + 8 * (rank - 1) + 7] << 24));
    if (sz == 21536) draw_clip_record(fb, a->blob + off, frame, x, y, scale);
}

void emu_draw_portal(uint16_t *fb, const EmuAssets *a, int frame)
{
    const uint8_t *e;
    uint32_t off;
    uint16_t nc;
    uint16_t pal[64];
    int i, x, y;
    const uint8_t *pix;
    if (!a || !a->blob || frame < 0 || frame >= 40) return;
    e = a->blob + a->pidx_off + 8 * frame;
    off = (uint32_t)(e[0] | (e[1] << 8) | (e[2] << 16) | (e[3] << 24));
    nc = (uint16_t)(a->blob[off] | (a->blob[off + 1] << 8));
    if (nc > 64) return;
    for (i = 0; i < nc; i++) {
        pal[i] = (uint16_t)(a->blob[off + 2 + 2 * i] | (a->blob[off + 3 + 2 * i] << 8));
    }
    pix = a->blob + off + 2 + 2 * nc;
    for (y = 0; y < 240; y++) {
        for (x = 0; x < 240; x++) {
            fb[y * EMU_W + x] = pal[pix[y * 240 + x] % nc];
        }
    }
}

void emu_draw_gfx(uint16_t *fb, const EmuAssets *a, uint16_t id, uint32_t frame,
                  int dx, int dy)
{
    EmuGfxFrame g;
    int x, y;
    if (emu_gfx_get((EmuAssets *)a, id, frame, &g) != 0) return;
    for (y = 0; y < g.h; y++) {
        for (x = 0; x < g.w; x++) {
            int idx;
            int px = dx + x, py = dy + y;
            if (px < 0 || px >= EMU_W || py < 0 || py >= EMU_H) continue;
            if (g.bpp == 4) {
                uint8_t b = g.pix[y * (g.w / 2) + x / 2];
                idx = (x & 1) ? (b & 15) : (b >> 4);
            } else {
                idx = g.pix[y * g.w + x];
            }
            if (g.alpha) {
                if (idx == 0) continue;
                fb[py * EMU_W + px] = g.pal[idx - 1];
            } else {
                fb[py * EMU_W + px] = g.pal[idx];
            }
        }
    }
}

/* ---------- общие элементы ---------- */

static const char *txt(int i)
{
    return cgi_content_get()->texts[i].text;
}

static void draw_panel(uint16_t *fb, int x, int y, int w, int h, int alpha)
{
    emu_fb_blend(fb, x, y, w, h, COL_BG, alpha);
}

static void draw_seg_bar(uint16_t *fb, int x, int y, int value, uint16_t col,
                         int segs, int seg_w, int seg_h, int gap)
{
    int i;
    int fill = (value * segs + 99) / 100;
    for (i = 0; i < segs; i++) {
        uint16_t c = (i < fill) ? col : COL_DIM;
        emu_fb_rect(fb, x + i * (seg_w + gap), y, seg_w, seg_h, c);
    }
}

static void hud_top(Emu *e, uint16_t *fb, const char *title)
{
    const cgo_hero *h = &e->g.hero;
    char buf[64];
    draw_panel(fb, 0, 0, 240, 47, 190);
    emu_fb_rect(fb, 0, 46, 240, 1, COL_LINE);
    snprintf(buf, sizeof(buf), "%s", title);
    emu_text(fb, 4, 2, buf, COL_GOLD, 1);
    snprintf(buf, sizeof(buf), "ЯР %u  ВОЛ %u", h->rage, h->will);
    emu_text(fb, 240 - emu_text_w(buf, 1) - 4, 2, buf, COL_MUTED, 1);
    emu_text(fb, 4, 12, txt(CGI_TXT_HUD_HP), COL_CREAM, 1);
    draw_seg_bar(fb, 40, 13, h->hp, COL_HP, 12, 7, 7, 2);
    snprintf(buf, sizeof(buf), "%u", h->hp);
    emu_text(fb, 152, 12, buf, COL_CREAM, 1);
    emu_text(fb, 4, 22, txt(CGI_TXT_HUD_SHIELD), COL_CREAM, 1);
    draw_seg_bar(fb, 40, 23, h->shield, COL_SHIELD, 12, 7, 7, 2);
    snprintf(buf, sizeof(buf), "%u", h->shield);
    emu_text(fb, 152, 22, buf, COL_CREAM, 1);
    emu_text(fb, 4, 32, txt(CGI_TXT_HUD_CHAOS), COL_CREAM, 1);
    draw_seg_bar(fb, 40, 33, h->chaos, COL_CHAOS, 12, 7, 7, 2);
    snprintf(buf, sizeof(buf), "%u", h->chaos);
    emu_text(fb, 152, 32, buf, COL_CREAM, 1);
}

static void hud_common_hint(Emu *e, uint16_t *fb, const char *hint)
{
    draw_panel(fb, 0, 220, 240, 20, 200);
    emu_fb_rect(fb, 0, 220, 240, 1, COL_LINE);
    emu_text_center(fb, 226, hint, COL_MUTED, 1);
    if (e->toast_ms > 0) {
        draw_panel(fb, 4, 190, 232, 26, 220);
        emu_fb_rect(fb, 4, 190, 232, 1, COL_LINE);
        emu_text_center(fb, 199, e->toast, COL_GOLD, 1);
    }
}

static const char *state_name(Emu *e, int *state_out)
{
    const cgo_hero *h = &e->g.hero;
    int st;
    if (!cgo_alive(&e->g)) st = 0;
    else if (e->offering_ms) st = 8;
    else if (h->hp <= 25) st = 3;
    else if (h->hp <= 75) st = 2;
    else st = 1;
    if (state_out) *state_out = st;
    switch (st) {
    case 0: return txt(CGI_TXT_UI_STATE_DEAD);
    case 2: return txt(CGI_TXT_UI_STATE_WOUNDED);
    case 3: return txt(CGI_TXT_UI_STATE_CRITICAL);
    case 8: return txt(CGI_TXT_UI_STATE_OFFERING);
    default: return txt(CGI_TXT_UI_STATE_CALM);
    }
}

static int clip_state_for(int st)
{
    switch (st) {
    case 2: return 2;
    case 3: return 3;
    case 8: return 8;
    default: return 1;
    }
}

static int anim_frame(int state, uint32_t ms)
{
    static const uint16_t durs[9][4] = {
        {450, 450, 450, 450}, {400, 300, 350, 450}, {300, 200, 300, 400},
        {350, 350, 350, 350}, {280, 90, 120, 310}, {180, 180, 180, 180},
        {230, 210, 220, 200}, {240, 240, 240, 240}, {600, 600, 600, 600}
    };
    uint32_t total = 0, t;
    int i;
    if (state < 1 || state > 9) state = 1;
    for (i = 0; i < 4; i++) total += durs[state - 1][i];
    t = ms % total;
    total = 0;
    for (i = 0; i < 4; i++) {
        total += durs[state - 1][i];
        if (t < total) return i;
    }
    return 0;
}

/* ---------- страницы карусели ---------- */

static void page_lair(Emu *e, uint16_t *fb)
{
    cgo_hero *h = &e->g.hero;
    char buf[96];
    int st, rank, frame;
    uint32_t day, hh, mm;

    emu_draw_bg(fb, &e->assets, 0);
    st = 0;
    (void)state_name(e, &st);
    if (cgo_alive(&e->g)) {
        rank = cgo_hero_rank(&e->g);
        frame = anim_frame(clip_state_for(st), e->anim_ms);
        emu_draw_clip(fb, &e->assets, rank + 1, clip_state_for(st), frame, 24, 6, 2);
    }
    hud_top(e, fb, "1/6 ЛОГОВО");
    if (e->g.hero.ascended) emu_text(fb, 180, 2, "ДЕМОН", COL_CHAOS, 1);
    if (emu_help_ready(&e->g, 0)) {
        draw_panel(fb, 4, 50, 232, 16, 190);
        emu_text(fb, 6, 54, "[A+C] ПОДНОШЕНИЕ", COL_OK, 1);
    }
    if (emu_help_ready(&e->g, 1)) {
        draw_panel(fb, 4, 66, 232, 16, 190);
        emu_text(fb, 6, 70, "[A+C] ОТДЫХ", COL_OK, 1);
    }
    draw_panel(fb, 0, 220, 240, 20, 210);
    emu_fb_rect(fb, 0, 220, 240, 1, COL_LINE);
    rank = cgo_hero_rank(&e->g);
    snprintf(buf, sizeof(buf), "%02d %s", rank + 1, cgo_rank_name(rank));
    emu_text(fb, 4, 223, buf, COL_GOLD, 1);
    {
        uint32_t nx = cgo_rank_next_xp(rank);
        if (h->ascended) snprintf(buf, sizeof(buf), "XP %lu", (unsigned long)h->xp);
        else if (nx) snprintf(buf, sizeof(buf), "XP %lu/%lu", (unsigned long)h->xp, (unsigned long)nx);
        else snprintf(buf, sizeof(buf), "XP %lu", (unsigned long)h->xp);
        emu_text(fb, 240 - emu_text_w(buf, 1) - 4, 223, buf, COL_CREAM, 1);
    }
    day = h->time / 86400u;
    hh = (h->time % 86400u) / 3600u;
    mm = (h->time % 3600u) / 60u;
    snprintf(buf, sizeof(buf), "ДЕНЬ %lu %02lu:%02lu", (unsigned long)(day + 1),
             (unsigned long)hh, (unsigned long)mm);
    emu_text(fb, 4, 231, buf, COL_MUTED, 1);
    snprintf(buf, sizeof(buf), "%s%s", state_name(e, NULL),
             e->g.prog.timeScale == 60 ? " [60x]" : "");
    emu_text(fb, 240 - emu_text_w(buf, 1) - 4, 231, buf, COL_MUTED, 1);
    if (e->toast_ms > 0) {
        draw_panel(fb, 4, 190, 232, 26, 220);
        emu_text_center(fb, 199, e->toast, COL_GOLD, 1);
    }
}

static int game_locked_reason(const Emu *e, int gi)
{
    const cgi_game *gd = &cgi_content_get()->games[gi];
    const cgo_hero *h = &e->g.hero;
    if ((int)cgo_hero_rank(&e->g) + 1 < (int)gd->min_rank) return 1;
    if (gi == CGI_GAME_FORGE && h->chaos == 0) return 2;
    if (h->chaos < gd->chaos_cost) return 3;
    return 0;
}

static void page_games(Emu *e, uint16_t *fb)
{
    int i;
    char buf[128];
    emu_draw_bg(fb, &e->assets, 3);
    draw_panel(fb, 0, 0, 240, 240, 120);
    emu_text(fb, 6, 4, "2/6 ИСПЫТАНИЯ", COL_GOLD, 1);
    emu_text(fb, 240 - emu_text_w("[B] ВОЙТИ", 1) - 4, 4, "[B] ВОЙТИ", COL_MUTED, 1);
    emu_fb_rect(fb, 4, 15, 232, 1, COL_LINE);
    for (i = 0; i < 6; i++) {
        const cgi_game *gd = &cgi_content_get()->games[i];
        int y = 22 + i * 17;
        int locked = game_locked_reason(e, i);
        uint16_t col = (i == e->cursor) ? COL_GOLD : (locked ? COL_DIM : COL_CREAM);
        if (i == e->cursor) {
            draw_panel(fb, 4, y - 2, 232, 15, e->list_mode ? 230 : 150);
            emu_fb_rect(fb, 4, y - 2, 2, 15, COL_GOLD);
        }
        snprintf(buf, sizeof(buf), "%d %s", i + 1, gd->title);
        emu_text(fb, 12, y, buf, col, 1);
        snprintf(buf, sizeof(buf), "%us X%u %u/%u", gd->seconds, gd->chaos_cost,
                 gd->xp_win, gd->xp_loss);
        emu_text(fb, 240 - emu_text_w(buf, 1) - 4, y, buf, locked ? COL_DIM : COL_MUTED, 1);
    }
    {
        const cgi_game *gd = &cgi_content_get()->games[e->cursor];
        int locked = game_locked_reason(e, e->cursor);
        draw_panel(fb, 4, 128, 232, 80, 225);
        emu_fb_rect(fb, 4, 128, 232, 1, COL_LINE);
        snprintf(buf, sizeof(buf), "%s", gd->title);
        emu_text(fb, 8, 132, buf, COL_GOLD, 1);
        text_wrap(fb, 8, 144, 224, gd->objective, COL_CREAM, 1);
        if (locked) {
            const char *why = locked == 1 ? txt(CGI_TXT_STATUS_LOCKED_RANK) :
                              locked == 2 ? txt(CGI_TXT_STATUS_FORGE_CLOSED) :
                              txt(CGI_TXT_STATUS_NO_CHAOS);
            emu_text(fb, 8, 184, why, COL_DANGER, 1);
        } else {
            snprintf(buf, sizeof(buf), "ЦЕНА %u ХАОСА", gd->chaos_cost);
            emu_text(fb, 8, 184, buf, COL_MUTED, 1);
        }
    }
    hud_common_hint(e, fb, e->list_mode ? "A/C ВЫБОР  B СТАРТ  УДЕРЖ. B НАЗАД"
                                          : "A/C СТРАНИЦА  B ВЫБОР  УДЕРЖ. B НАЗАД");
}

static const char *item_state_line(const Emu *e, int i)
{
    const cgo_hero *h = &e->g.hero;
    if (i == CGI_ITEM_RELIC) return "нужна для Вознесения";
    if (h->stock[i] == 0) return "нет в запасе";
    if (i == CGI_ITEM_HEART && h->hp >= 100) return "жизнь полна";
    if (i == CGI_ITEM_CRYSTAL && h->shield >= 100) return "щит полон";
    return NULL;
}

static void page_items(Emu *e, uint16_t *fb)
{
    int i;
    char buf[128];
    emu_draw_bg(fb, &e->assets, 2);
    draw_panel(fb, 0, 0, 240, 240, 120);
    emu_text(fb, 6, 4, "3/6 ПОДНОШЕНИЯ", COL_GOLD, 1);
    emu_fb_rect(fb, 4, 15, 232, 1, COL_LINE);
    for (i = 0; i < 6; i++) {
        const cgi_item *it = &cgi_content_get()->items[i];
        int y = 24 + i * 18;
        int usable = item_state_line(e, i) == NULL;
        uint16_t col = (i == e->cursor) ? COL_GOLD : (usable ? COL_CREAM : COL_DIM);
        if (i == e->cursor) {
            draw_panel(fb, 4, y - 2, 232, 16, e->list_mode ? 230 : 150);
            emu_fb_rect(fb, 4, y - 2, 2, 16, COL_GOLD);
        }
        snprintf(buf, sizeof(buf), "%s", it->name);
        emu_text(fb, 12, y, buf, col, 1);
        snprintf(buf, sizeof(buf), "x%u", (unsigned)e->g.hero.stock[i]);
        emu_text(fb, 240 - emu_text_w(buf, 1) - 4, y, buf, col, 1);
    }
    {
        const cgi_item *it = &cgi_content_get()->items[e->cursor];
        const char *why = item_state_line(e, e->cursor);
        draw_panel(fb, 4, 136, 232, 76, 225);
        emu_fb_rect(fb, 4, 136, 232, 1, COL_LINE);
        emu_text(fb, 8, 140, it->name, COL_GOLD, 1);
        text_wrap(fb, 8, 152, 224, it->desc, COL_CREAM, 1);
        if (why) emu_text(fb, 8, 190, why, COL_DANGER, 1);
    }
    if (e->offering_ms > 0) {
        draw_panel(fb, 20, 90, 200, 44, 235);
        emu_fb_rect(fb, 20, 90, 200, 1, COL_GOLD);
        emu_text_center(fb, 100, txt(CGI_TXT_UI_STATE_OFFERING), COL_GOLD, 2);
    }
    hud_common_hint(e, fb, e->list_mode ? "A/C ВЫБОР  B ИСПОЛЬЗОВАТЬ  УДЕРЖ. B НАЗАД"
                                          : "A/C СТРАНИЦА  B ВЫБОР  УДЕРЖ. B НАЗАД");
}

static void page_path(Emu *e, uint16_t *fb)
{
    int i;
    char buf[128];
    cgo_hero *h = &e->g.hero;
    emu_draw_bg(fb, &e->assets, 12);
    draw_panel(fb, 0, 0, 240, 240, 120);
    emu_text(fb, 6, 4, "4/6 ПУТЬ", COL_GOLD, 1);
    emu_fb_rect(fb, 4, 15, 232, 1, COL_LINE);
    if (h->xp < 500) {
        emu_text(fb, 8, 22, txt(CGI_TXT_HINT_AVAILABLE_RAPTOR), COL_DANGER, 1);
    }
    for (i = 0; i < 5; i++) {
        const cgi_path *p = &cgi_content_get()->paths[i];
        int y = 36 + i * 17;
        int unlocked = cgo_path_unlocked(&e->g, i + 1);
        int active = h->path == (uint8_t)(i + 1);
        uint16_t col = active ? COL_OK : (i == e->cursor ? COL_GOLD :
                                          (unlocked ? COL_CREAM : COL_DIM));
        if (i == e->cursor) {
            draw_panel(fb, 4, y - 2, 232, 15, e->list_mode ? 230 : 150);
            emu_fb_rect(fb, 4, y - 2, 2, 15, COL_GOLD);
        }
        snprintf(buf, sizeof(buf), "%s", p->name);
        emu_text(fb, 12, y, buf, col, 1);
        if (active) emu_text(fb, 180, y, "АКТИВЕН", COL_OK, 1);
        else if (unlocked) emu_text(fb, 180, y, "ОТКРЫТ", COL_MUTED, 1);
        else emu_text(fb, 180, y, "ЗАКРЫТ", COL_DIM, 1);
    }
    {
        const cgi_path *p = &cgi_content_get()->paths[e->cursor];
        draw_panel(fb, 4, 124, 232, 86, 225);
        emu_fb_rect(fb, 4, 124, 232, 1, COL_LINE);
        emu_text(fb, 8, 128, p->name, COL_GOLD, 1);
        emu_text(fb, 8, 140, "УСЛОВИЕ:", COL_MUTED, 1);
        text_wrap(fb, 8, 150, 220, p->condition, COL_CREAM, 1);
        emu_text(fb, 8, 174, "ЭФФЕКТ:", COL_MUTED, 1);
        text_wrap(fb, 8, 184, 220, p->effect, COL_CREAM, 1);
        if (h->path != CGI_PATH_NONE && h->time < h->pathAt) {
            uint32_t left = h->pathAt - h->time;
            snprintf(buf, sizeof(buf), "СМЕНА ЧЕРЕЗ %lu Ч", (unsigned long)(left / 3600 + 1));
            emu_text(fb, 8, 200, buf, COL_DANGER, 1);
        }
    }
    hud_common_hint(e, fb, e->list_mode ? "A/C ВЫБОР  B ВЫБРАТЬ  УДЕРЖ. B НАЗАД"
                                          : "A/C СТРАНИЦА  B ВЫБОР  УДЕРЖ. B НАЗАД");
}

static const char *cause_name(int cause)
{
    switch (cause) {
    case CGO_CAUSE_STARVATION: return txt(CGI_TXT_CAUSE_STARVATION);
    case CGO_CAUSE_DAMAGE: return txt(CGI_TXT_CAUSE_DAMAGE);
    case CGO_CAUSE_POSSESSION: return txt(CGI_TXT_CAUSE_POSSESSION);
    default: return "-";
    }
}

static void draw_hall(Emu *e, uint16_t *fb, int y0)
{
    int i, shown = 0;
    char buf[96];
    emu_text(fb, 8, y0, txt(CGI_TXT_SCR_HALL_OF_GLORY), COL_GOLD, 1);
    for (i = 0; i < (int)CGO_FALLEN_MAX; i++) {
        const cgo_fallen *f = &e->g.prog.fallen[i];
        if (f->cause == 0 && f->days == 0 && f->rank == 0) continue;
        if (shown >= 5) break;
        snprintf(buf, sizeof(buf), "%s  ДЕНЬ %u  %s",
                 cgo_rank_name(f->rank), (unsigned)f->days, cause_name(f->cause));
        emu_text(fb, 10, y0 + 12 + shown * 12, buf, COL_CREAM, 1);
        shown++;
    }
    if (shown == 0) emu_text(fb, 10, y0 + 14, txt(CGI_TXT_SCR_HALL_EMPTY), COL_MUTED, 1);
}

static void page_chronicle(Emu *e, uint16_t *fb)
{
    char buf[128];
    cgo_hero *h = &e->g.hero;
    int rank = cgo_hero_rank(&e->g);
    emu_draw_bg(fb, &e->assets, 11);
    draw_panel(fb, 0, 0, 240, 240, 140);
    emu_text(fb, 6, 4, "5/6 ХРОНИКА", COL_GOLD, 1);
    emu_fb_rect(fb, 4, 15, 232, 1, COL_LINE);
    if (!e->hall_mode) {
        snprintf(buf, sizeof(buf), "%s", cgo_rank_name(rank));
        emu_text(fb, 10, 26, buf, COL_CREAM, 2);
        snprintf(buf, sizeof(buf), "XP %lu / %lu  ДЕНЬ %lu",
                 (unsigned long)h->xp,
                 (unsigned long)(cgo_rank_next_xp(rank) ? cgo_rank_next_xp(rank) : h->xp),
                 (unsigned long)(cgo_age_days(&e->g) + 1));
        emu_text(fb, 10, 46, buf, COL_MUTED, 1);
        snprintf(buf, sizeof(buf), "ПОБЕД %u  ПОРАЖЕНИЙ %u  ИДЕАЛЬНЫХ %u",
                 (unsigned)h->wins, (unsigned)h->losses, (unsigned)h->perfect);
        emu_text(fb, 10, 64, buf, COL_CREAM, 1);
        snprintf(buf, sizeof(buf), "БОССОВ %u  РЕЛИКВИЙ %u  ПУТИ %s",
                 (unsigned)h->bosses, (unsigned)h->stock[CGI_ITEM_RELIC],
                 h->path ? cgi_content_get()->paths[h->path - 1].name : txt(CGI_TXT_PATH_NONE));
        emu_text(fb, 10, 78, buf, COL_CREAM, 1);
        snprintf(buf, sizeof(buf), "СУЩНОСТЬ %u  СЛАВА %u  БЛАГОСКЛ. %u  СКВЕРНА %u",
                 (unsigned)h->essence, (unsigned)h->glory, (unsigned)h->favor,
                 (unsigned)h->corruption);
        emu_text(fb, 10, 92, buf, COL_DIM, 1);
        emu_text(fb, 10, 112, "[B] ЗАЛ СЛАВЫ", COL_GOLD, 1);
        if (e->g.ritual.active || e->g.hero.ascendAt) {
            /* ничего особенного: просто место под будущий таймер */
        }
    } else {
        draw_hall(e, fb, 24);
        emu_text(fb, 10, 112, "[B] К СТАТИСТИКЕ", COL_GOLD, 1);
    }
    hud_common_hint(e, fb, e->hall_mode ? "B НАЗАД" : "A/C СТРАНИЦА  B ЗАЛ СЛАВЫ");
}

static void page_settings(Emu *e, uint16_t *fb)
{
    char buf[96];
    int i;
    static const char *rows[5] = {"ЗВУК", "ЯРКОСТЬ", "ВРЕМЯ", "СОН", "СБРОС"};
    emu_draw_bg(fb, &e->assets, 13);
    draw_panel(fb, 0, 0, 240, 240, 140);
    emu_text(fb, 6, 4, "6/6 КОГИТАТОР", COL_GOLD, 1);
    emu_fb_rect(fb, 4, 15, 232, 1, COL_LINE);
    for (i = 0; i < 5; i++) {
        int y = 34 + i * 28;
        uint16_t col = (i == e->cursor) ? COL_GOLD : COL_CREAM;
        if (i == e->cursor) {
            draw_panel(fb, 4, y - 4, 232, 24, 220);
            emu_fb_rect(fb, 4, y - 4, 3, 24, COL_GOLD);
        }
        emu_text(fb, 12, y, rows[i], col, 2);
        if (i == 0) snprintf(buf, sizeof(buf), "%s", e->sound_on ? "ВКЛ" : "ВЫКЛ");
        else if (i == 1) snprintf(buf, sizeof(buf), "%u", (unsigned)e->g.prog.brightness);
        else if (i == 2) snprintf(buf, sizeof(buf), "%ux", (unsigned)e->g.prog.timeScale);
        else buf[0] = 0;
        if (buf[0]) emu_text(fb, 240 - emu_text_w(buf, 2) - 8, y, buf,
                             i == e->cursor ? COL_GOLD : COL_MUTED, 2);
    }
    emu_text(fb, 10, 182, "ЯРКОСТЬ: 64 / 128 / 200", COL_DIM, 1);
    emu_text(fb, 10, 194, "СБРОС: УДЕРЖИВАЙ [B] 2 С", COL_DANGER, 1);
    hud_common_hint(e, fb, e->list_mode ? "A/C ВЫБОР  B ИЗМЕНИТЬ  УДЕРЖ. B НАЗАД"
                                          : "A/C СТРАНИЦА  B ВЫБОР  УДЕРЖ. B НАЗАД");
}

/* ---------- игры ---------- */

static void game_title(Emu *e, uint16_t *fb, const char *title)
{
    draw_panel(fb, 0, 0, 240, 22, 200);
    emu_fb_rect(fb, 0, 21, 240, 1, COL_LINE);
    emu_text(fb, 4, 6, title, COL_GOLD, 1);
    if (e->game == CGO_SESSION_EMERGENCY) {
        emu_text(fb, 240 - emu_text_w("ЭКСТРЕННО", 1) - 4, 6, "ЭКСТРЕННО", COL_DANGER, 1);
    } else {
        char b[32];
        uint32_t sec = e->game_ms / 1000u;
        snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
        emu_text(fb, 240 - emu_text_w(b, 1) - 4, 6, b, COL_CREAM, 1);
    }
}

static void game_bottom_hint(Emu *e, uint16_t *fb, const char *hint)
{
    draw_panel(fb, 0, 220, 240, 20, 210);
    emu_fb_rect(fb, 0, 220, 240, 1, COL_LINE);
    emu_text_center(fb, 226, hint, COL_MUTED, 1);
    if (e->toast_ms > 0) {
        draw_panel(fb, 4, 186, 232, 26, 225);
        emu_text_center(fb, 195, e->toast, COL_GOLD, 1);
    }
}

static void draw_duel(Emu *e, uint16_t *fb)
{
    const cgo_duel *d = &e->sess.duel;
    char buf[64];
    int rank = cgo_hero_rank(&e->g);
    int enemy = (rank + 2) % 8;
    emu_draw_bg(fb, &e->assets, 4);
    emu_draw_clip(fb, &e->assets, rank + 1, d->phase == 1 ? 5 : 1, 0, 16, 44, 1);
    emu_draw_clip(fb, &e->assets, enemy + 1, 5, 0, 132, 44, 1);
    game_title(e, fb, "ДУЭЛЬ");
    snprintf(buf, sizeof(buf), "ВЫПАД %u/%u  КОНТР %u/%u", (unsigned)(d->round + 1),
             (unsigned)d->attacks, (unsigned)d->hits, (unsigned)d->required);
    emu_text(fb, 4, 28, buf, COL_CREAM, 1);
    if (d->phase == 0) snprintf(buf, sizeof(buf), "ЖДИ %s", d->dir ? "→" : "←");
    else if (d->phase == 1) snprintf(buf, sizeof(buf), "БЛОК %s", d->dir ? "[C]" : "[A]");
    else if (d->phase == 2) snprintf(buf, sizeof(buf), "ОТВЕТ [B]");
    else snprintf(buf, sizeof(buf), "…");
    emu_text_center(fb, 92, buf, d->phase == 1 ? COL_GOLD : COL_CREAM, 2);
    {
        int x = 30, w = 180;
        int y = 150;
        emu_fb_rect(fb, x, y, w, 8, COL_DIM);
        if (d->phase == 1) {
            int a = (int)(1400 * w / 3000), b = (int)(1800 * w / 3000);
            emu_fb_rect(fb, x + a, y, b - a, 8, COL_OK);
        }
        if (d->phase == 2) {
            int a = (int)(1400 * w / 3000), b = (int)(2100 * w / 3000);
            emu_fb_rect(fb, x + a, y, b - a, 8, COL_CHAOS);
        }
        {
            int p = (int)((d->roundMs * w) / 3000);
            if (p > w - 1) p = w - 1;
            emu_fb_rect(fb, x + p, y - 2, 2, 12, COL_WHITE);
        }
    }
    if (d->lastMiss) {
        const char *m = d->lastMiss == 1 ? "РАНО" : d->lastMiss == 2 ? "НЕ ТА КНОПКА" :
                        d->lastMiss == 3 ? "ПОЗДНО" : d->lastMiss == 4 ? "НУЖЕН [B]" : "НЕТ ОТВЕТА";
        emu_text_center(fb, 172, m, COL_DANGER, 1);
    }
    game_bottom_hint(e, fb, "ЖДИ · БЛОК [A]/[C] · ОТВЕТ [B]");
}

static void draw_invasion(Emu *e, uint16_t *fb)
{
    const cgo_invasion *v = &e->sess.invasion;
    char buf[64];
    int lane, i;
    uint32_t slot_start;
    emu_draw_gfx(fb, &e->assets, 0x0201, (e->game_ms / 50u) % 40u, 0, 23);
    if (v->turn < v->targets) {
        slot_start = v->prepMs + (uint32_t)v->turn * v->periodMs;
        lane = v->lane[v->turn];
        if (v->phase != 4u) {
            int landing = (v->elapsedMs < slot_start + v->landMs);
            uint32_t pf = landing ? (e->game_ms / 80u) % 5u :
                          (uint32_t)((v->elapsedMs - slot_start) / v->landMs) % 5u;
            static const int px[3] = {28, 78, 168};
            emu_draw_gfx(fb, &e->assets, 0x0209, pf, px[lane], 70);
            if (!landing) {
                snprintf(buf, sizeof(buf), "%c", lane == 0 ? 'A' : lane == 1 ? 'B' : 'C');
                emu_text(fb, px[lane] + 36, 110, buf, COL_GOLD, 2);
            }
        }
    }
    emu_draw_gfx(fb, &e->assets, 0x0202, (e->game_ms / 50u) % 40u, 0, 23);
    draw_panel(fb, 0, 0, 240, 22, 200);
    emu_fb_rect(fb, 0, 21, 240, 1, COL_LINE);
    snprintf(buf, sizeof(buf), "ЦЕЛЬ %u/22  СБИТО %u  ПРОРЫВ %u/3",
             (unsigned)(v->turn + 1), (unsigned)v->hits, (unsigned)v->breaches);
    emu_text(fb, 4, 6, buf, COL_GOLD, 1);
    for (i = 0; i < 22; i++) {
        uint16_t c = v->outcome[i] == 1 ? COL_OK : v->outcome[i] == 2 ? COL_DANGER :
                     (i == v->turn ? COL_GOLD : COL_DIM);
        emu_fb_rect(fb, 4 + i * 10, 15, 8, 4, c);
    }
    if (v->turn < v->targets) {
        uint32_t s = v->prepMs + (uint32_t)v->turn * v->periodMs;
        int w = (int)((v->elapsedMs > s ? (v->elapsedMs - s) : 0) * 220u / v->periodMs);
        if (w > 220) w = 220;
        emu_fb_rect(fb, 10, 214, 220, 4, COL_DIM);
        emu_fb_rect(fb, 10, 214, w, 4, v->phase == 3 ? COL_DANGER : COL_OK);
    }
    game_bottom_hint(e, fb, "A ЛЕВО  ·  B ЦЕНТР  ·  C ПРАВО");
}

static void draw_ritual(Emu *e, uint16_t *fb)
{
    const cgo_ritual *r = &e->sess.ritual;
    char buf[64];
    int i;
    emu_draw_bg(fb, &e->assets, 6);
    draw_panel(fb, 0, 24, 240, 196, 120);
    game_title(e, fb, "РИТУАЛ ХАОСА");
    snprintf(buf, sizeof(buf), "ЦЕПОЧКА %u/%u  ОШИБКИ %u/%u", (unsigned)(r->chain + 1),
             (unsigned)r->chainCount, (unsigned)r->errors, (unsigned)r->allowedErrors);
    emu_text(fb, 4, 30, buf, COL_CREAM, 1);
    if (r->phase == 0) {
        emu_text_center(fb, 62, "СМОТРИ", COL_GOLD, 2);
        {
            uint32_t cur = r->showElapsed / r->showMs;
            for (i = 0; i < r->chainLen; i++) {
                uint16_t c = (uint32_t)i < cur ? COL_OK : ((uint32_t)i == cur ? COL_GOLD : COL_DIM);
                snprintf(buf, sizeof(buf), "%c", r->signs[r->chain][i] == 0 ? 'A' :
                         r->signs[r->chain][i] == 1 ? 'B' : 'C');
                emu_text_center(fb, 96, "", 0, 1);
                emu_fb_rect(fb, 120 - r->chainLen * 15 + i * 30, 96, 24, 30, COL_PANEL);
                emu_fb_rect(fb, 120 - r->chainLen * 15 + i * 30, 96, 24, 2, c);
                emu_text(fb, 120 - r->chainLen * 15 + i * 30 + 7, 104, buf, c, 2);
            }
        }
    } else {
        emu_text_center(fb, 62, "ВВОДИ", COL_GOLD, 2);
        for (i = 0; i < r->chainLen; i++) {
            uint16_t c = i < r->pos ? COL_OK : COL_DIM;
            snprintf(buf, sizeof(buf), "%c", r->signs[r->chain][i] == 0 ? 'A' :
                     r->signs[r->chain][i] == 1 ? 'B' : 'C');
            emu_fb_rect(fb, 120 - r->chainLen * 15 + i * 30, 96, 24, 30, COL_PANEL);
            emu_fb_rect(fb, 120 - r->chainLen * 15 + i * 30, 96, 24, 2, c);
            emu_text(fb, 120 - r->chainLen * 15 + i * 30 + 7, 104, buf, c, 2);
        }
        emu_text_center(fb, 150, r->pos < r->chainLen && r->signs[r->chain][r->pos] == 0 ? "A" :
                        r->pos < r->chainLen && r->signs[r->chain][r->pos] == 1 ? "B" : "C",
                        COL_GOLD, 2);
        snprintf(buf, sizeof(buf), "%lu.%lu", (unsigned long)(r->inputElapsed / 1000),
                 (unsigned long)((r->inputElapsed % 1000) / 100));
        emu_text(fb, 232 - emu_text_w(buf, 1), 180, buf, COL_MUTED, 1);
    }
    game_bottom_hint(e, fb, "A / B / C  ·  ОТМЕНА [A]+[C]");
}

static void draw_forge(Emu *e, uint16_t *fb)
{
    const cgo_forge *f = &e->sess.forge;
    char buf[64];
    int x = 30, w = 180, y = 110;
    int zx, zw, px;
    emu_draw_bg(fb, &e->assets, 7);
    draw_panel(fb, 0, 24, 240, 196, 120);
    game_title(e, fb, "КУЗНИЦА");
    snprintf(buf, sizeof(buf), "ПОПЫТКА %u/%u  ПОПАДАНИЙ %u/%u",
             (unsigned)(f->attemptsDone + 1), (unsigned)f->attempts,
             (unsigned)f->hits, (unsigned)f->required);
    emu_text(fb, 4, 30, buf, COL_CREAM, 1);
    emu_fb_rect(fb, x, y, w, 18, COL_DIM);
    zx = x + (int)((int32_t)f->zoneStart * w / f->scaleMax);
    zw = (int)((int32_t)f->zoneWidth * w / f->scaleMax);
    emu_fb_rect(fb, zx, y, zw, 18, COL_OK);
    px = x + (int)(f->pos * w / f->scaleMax);
    emu_fb_rect(fb, px - 2, y - 6, 4, 30, COL_GOLD);
    emu_text_center(fb, 148, f->running ? "[B] УДАР" : "ПАУЗА", COL_MUTED, 1);
    game_bottom_hint(e, fb, "[B] ОСТАНОВИТЬ БЕГУНОК  ·  [A]+[C] ОТМЕНА");
}

static void draw_arena(Emu *e, uint16_t *fb)
{
    const cgo_arena *a = &e->sess.arena;
    static const int wave_enemy[5] = {2, 4, 5, 7, 8};
    static const int wave_repl[5] = {1, 3, 6, 6, 7};
    char buf[80];
    int hero = cgo_hero_rank(&e->g);
    int wave = a->wave < 5 ? a->wave : 4;
    int enemy = wave_enemy[wave];
    uint32_t hero_frame = 0;
    emu_draw_bg(fb, &e->assets, 8);
    if (hero == enemy) enemy = wave_repl[wave];
    if (a->answered && a->exchangeSuccess) {
        if (a->firstKind == 2) hero_frame = 4;
        else if (a->firstKind == 1) hero_frame = 2;
        else if (a->firstKind == 3) hero_frame = 7;
        if (a->comboStep == 2 || a->comboStep == 3) hero_frame = 8 + ((e->game_ms / 90u) % 8u);
        if (a->comboStep == 3) hero_frame = 16 + ((e->game_ms / 90u) % 8u);
    } else {
        hero_frame = (e->game_ms / 200u) % 2u;
    }
    emu_draw_gfx(fb, &e->assets, (uint16_t)(0x0101 + enemy), (e->game_ms / 180u) % 8u, 86, 74);
    emu_draw_gfx(fb, &e->assets, (uint16_t)(0x0101 + hero), hero_frame, 8, 74);
    game_title(e, fb, "АРЕНА");
    snprintf(buf, sizeof(buf), "ВОЛНА %u/5  ОБМЕН %u/3  %s", (unsigned)(a->wave + 1),
             (unsigned)(a->exchangeInWave + 1),
             a->sig == CGO_ARENA_SIG_SWING ? "ЗАМАХ" :
             a->sig == CGO_ARENA_SIG_THRUST ? "ВЫПАД" : "БРЕШЬ");
    emu_text(fb, 4, 26, buf, COL_GOLD, 1);
    for (int i = 0; i < 3; i++) {
        uint16_t c = i < a->waveSuccess ? COL_OK : COL_DIM;
        emu_fb_rect(fb, 4 + i * 12, 36, 9, 5, c);
    }
    if (!a->answered) {
        if (a->exchangeMs < a->respFrom) emu_text_center(fb, 46, "ЖДИ…", COL_MUTED, 1);
        else emu_text_center(fb, 46, a->sig == CGO_ARENA_SIG_SWING ? "[A] УКЛОН" :
                             a->sig == CGO_ARENA_SIG_THRUST ? "[A]/[B]" : "[C] УДАР",
                             COL_CREAM, 1);
    } else if (a->answered && a->exchangeSuccess) {
        if (a->comboStep == 1) emu_text_center(fb, 46, "«ОТВЕТ» > [C]", COL_OK, 1);
        else if (a->comboStep == 2) emu_text_center(fb, 46, "«ДОБЕЙ» > [C]", COL_OK, 1);
        else if (a->comboStep == 3) emu_text_center(fb, 46, "СВЯЗКА!", COL_GOLD, 1);
        else if (a->exchangeSuccess && !a->answered) emu_text_center(fb, 46, "", 0, 1);
        else emu_text_center(fb, 46, "ПРОМАХ", COL_DANGER, 1);
    } else {
        emu_text_center(fb, 46, "ПРОМАХ", COL_DANGER, 1);
    }
    if (a->answered && a->exchangeSuccess && a->comboStep >= 3) {
        snprintf(buf, sizeof(buf), "ЩИТ +%u", (unsigned)a->comboShield);
        emu_text(fb, 240 - emu_text_w(buf, 1) - 4, 26, buf, COL_SHIELD, 1);
    }
    game_bottom_hint(e, fb, a->sig == CGO_ARENA_SIG_THRUST ? "A УКЛОН · B ПАРИРОВАНИЕ · C"
                                                            : "A/O/B/C — СМОТРИ СИГНАЛ");
}

static void draw_control(Emu *e, uint16_t *fb)
{
    const cgo_control *c = &e->sess.control;
    char buf[80];
    int cx = 120, cy = 140;
    int sph = (int)(cx + c->x * 1.0);
    emu_draw_bg(fb, &e->assets, 9);
    draw_panel(fb, 0, 22, 240, 198, 110);
    game_title(e, fb, e->game == CGO_SESSION_EMERGENCY ? "ПОДАВЛЕНИЕ (ЭКСТР)" : "ПОДАВЛЕНИЕ");
    snprintf(buf, sizeof(buf), "В КРУГЕ %lu / %lu С", (unsigned long)(c->insideMs / 1000),
             (unsigned long)(c->insideNeedMs / 1000));
    emu_text_center(fb, 30, buf, COL_CREAM, 1);
    emu_fb_rect(fb, cx - 32, cy - 32, 65, 65, COL_DIM);
    /* круг грубо пикселями */
    for (int dy = -32; dy <= 32; dy++) {
        int dx = (int)(0.5 + 0.0);
        (void)dx;
        {
            int hw = 0;
            int v = 32 * 32 - dy * dy;
            while ((hw + 1) * (hw + 1) <= v) hw++;
            emu_fb_rect(fb, cx - hw, cy + dy, hw * 2 + 1, 1, (c->insideMs > 0 && sph >= cx - 32 && sph <= cx + 32) ? COL_LINE : COL_DIM);
            emu_fb_rect(fb, cx - hw, cy + dy, 1, 1, COL_LINE);
            emu_fb_rect(fb, cx + hw, cy + dy, 1, 1, COL_LINE);
        }
    }
    emu_fb_rect(fb, sph - 4, cy - 4, 9, 9, COL_CHAOS);
    emu_fb_rect(fb, sph - 2, cy - 2, 5, 5, COL_WHITE);
    snprintf(buf, sizeof(buf), "x %d   v %.1f", (int)c->x, (double)c->v);
    emu_text_center(fb, 190, buf, COL_DIM, 1);
    game_bottom_hint(e, fb, "A ВЛЕВО · B ТОРМОЗ · C ВПРАВО");
}

static void draw_game(Emu *e, uint16_t *fb)
{
    if (e->game == CGO_SESSION_EMERGENCY) { draw_control(e, fb); return; }
    switch (e->game) {
    case CGI_GAME_DUEL: draw_duel(e, fb); break;
    case CGI_GAME_INVASION: draw_invasion(e, fb); break;
    case CGI_GAME_RITUAL: draw_ritual(e, fb); break;
    case CGI_GAME_FORGE: draw_forge(e, fb); break;
    case CGI_GAME_ARENA: draw_arena(e, fb); break;
    case CGI_GAME_CONTROL: draw_control(e, fb); break;
    default: emu_fb_clear(fb, COL_BG); break;
    }
    if (e->toast_ms > 0) {
        draw_panel(fb, 4, 186, 232, 26, 225);
        emu_text_center(fb, 195, e->toast, COL_GOLD, 1);
    }
}

static void draw_result(Emu *e, uint16_t *fb)
{
    const cgo_session *s = &e->sess;
    char buf[96];
    int y = 40;
    if (e->game >= 0 && e->game < CGI_GAME_COUNT) emu_draw_bg(fb, &e->assets, 4);
    else emu_draw_bg(fb, &e->assets, 9);
    draw_panel(fb, 0, 0, 240, 240, 190);
    if (s->cancelled) {
        emu_text_center(fb, y, "ОТМЕНА", COL_MUTED, 2);
        y += 30;
    } else if (s->won && s->perfect) {
        emu_text_center(fb, y, txt(CGI_TXT_RES_PERFECT), COL_GOLD, 2);
        y += 28;
    } else if (s->won) {
        emu_text_center(fb, y, txt(CGI_TXT_RES_WIN), COL_OK, 2);
        y += 28;
    } else {
        emu_text_center(fb, y, txt(CGI_TXT_RES_LOSE), COL_DANGER, 2);
        y += 28;
    }
    if (!s->cancelled) {
        snprintf(buf, sizeof(buf), "%s: %u/%u", txt(CGI_TXT_RES_SCORE),
                 (unsigned)(e->game == CGI_GAME_DUEL ? s->duel.hits :
                            e->game == CGI_GAME_INVASION ? s->invasion.hits :
                            e->game == CGI_GAME_FORGE ? s->forge.hits :
                            e->game == CGI_GAME_ARENA ? s->arena.successTotal :
                            s->won ? 1 : 0),
                 (unsigned)(e->game == CGI_GAME_DUEL ? s->duel.attacks :
                            e->game == CGI_GAME_INVASION ? s->invasion.targets :
                            e->game == CGI_GAME_FORGE ? s->forge.attempts :
                            e->game == CGI_GAME_ARENA ? 15 :
                            e->game == CGI_GAME_RITUAL ? 3 : 25));
        emu_text(fb, 16, y, buf, COL_CREAM, 1);
        y += 14;
        snprintf(buf, sizeof(buf), "XP +%u", (unsigned)s->xp_gained);
        emu_text(fb, 16, y, buf, COL_OK, 1);
        y += 14;
        if (s->damage_taken) {
            snprintf(buf, sizeof(buf), "%s %u", txt(CGI_TXT_RES_DAMAGE), (unsigned)s->damage_taken);
            emu_text(fb, 16, y, buf, COL_DANGER, 1);
            y += 14;
        }
        if (s->loot_item >= 0 && s->loot_item < CGI_ITEM_COUNT) {
            snprintf(buf, sizeof(buf), "%s: %s", txt(CGI_TXT_RES_LOOT),
                     cgi_content_get()->items[s->loot_item].name);
            emu_text(fb, 16, y, buf, COL_GOLD, 1);
            y += 14;
        }
        if (s->rage_used) {
            emu_text(fb, 16, y, txt(CGI_TXT_RES_RAGE_SAVE), COL_CHAOS, 1);
            y += 14;
        }
        if (e->g.hero.todayXp >= cgi_content_get()->tuning->daily_xp_cap) {
            emu_text(fb, 16, y, txt(CGI_TXT_RES_XP_LIMIT), COL_MUTED, 1);
            y += 14;
        }
        if (e->result_new_rank) {
            emu_text(fb, 16, y, txt(CGI_TXT_RES_NEW_RANK), COL_GOLD, 1);
            y += 14;
        }
    }
    if (e->result_dead) emu_text_center(fb, 170, txt(CGI_TXT_UI_STATE_DEAD), COL_DANGER, 1);
    emu_text_center(fb, 208, "[B] В ЛОГОВО", COL_GOLD, 1);
    if (e->toast_ms > 0) emu_text_center(fb, 226, e->toast, COL_MUTED, 1);
}

static void draw_new_rank(Emu *e, uint16_t *fb)
{
    int rank = cgo_hero_rank(&e->g);
    emu_draw_bg(fb, &e->assets, 1);
    draw_panel(fb, 0, 0, 240, 240, 100);
    emu_draw_clip(fb, &e->assets, rank + 1, 1, 0, 24, 6, 2);
    draw_panel(fb, 0, 146, 240, 94, 210);
    emu_text_center(fb, 154, txt(CGI_TXT_RES_NEW_RANK), COL_GOLD, 2);
    emu_text_center(fb, 180, cgo_rank_name(rank), COL_CREAM, 2);
    emu_text_center(fb, 210, "[B] ДАЛЕЕ", COL_MUTED, 1);
}

static void draw_prayer(Emu *e, uint16_t *fb)
{
    char buf[96];
    int rank = cgo_hero_rank(&e->g);
    emu_draw_bg(fb, &e->assets, 6);
    draw_figure(fb, &e->assets, rank + 1, (int)((e->prayer_ms / 350u) % 4u), 24, 6, 2);
    draw_panel(fb, 0, 0, 240, 22, 190);
    emu_text_center(fb, 6, txt(CGI_TXT_SCR_PRAYER), COL_GOLD, 1);
    if (e->g.ritual.active) {
        uint8_t stage = e->g.ritual.stage;
        uint8_t n = e->g.ritual.signCount;
        uint8_t i;
        draw_panel(fb, 0, 176, 240, 64, 220);
        emu_fb_rect(fb, 0, 176, 240, 1, COL_LINE);
        if (stage == 1) {
            uint32_t show = cgi_content_get()->tuning->asc_show_ms;
            uint32_t cur = e->g.ritual.stageMs / (show ? show : 1u);
            emu_text_center(fb, 182, "ЗНАКИ", COL_MUTED, 1);
            for (i = 0; i < n && i < 8; i++) {
                uint16_t c = i < cur ? COL_OK : (i == cur ? COL_GOLD : COL_DIM);
                emu_fb_rect(fb, 52 + i * 28, 194, 22, 26, COL_PANEL);
                emu_fb_rect(fb, 52 + i * 28, 194, 22, 2, c);
                snprintf(buf, sizeof(buf), "%c", e->g.ritual.signs[i] == 0 ? 'A' :
                         e->g.ritual.signs[i] == 1 ? 'B' : 'C');
                emu_text(fb, 59 + i * 28, 202, buf, c, 2);
            }
        } else {
            uint32_t left = cgi_content_get()->tuning->asc_input_ms > e->g.ritual.stageMs ?
                            cgi_content_get()->tuning->asc_input_ms - e->g.ritual.stageMs : 0u;
            snprintf(buf, sizeof(buf), "ВВОД %u/%u  %luС", (unsigned)e->g.ritual.inputPos,
                     (unsigned)n, (unsigned long)((left + 999) / 1000));
            emu_text_center(fb, 182, buf, COL_CREAM, 1);
            for (i = 0; i < n && i < 8; i++) {
                uint16_t c = i < e->g.ritual.inputPos ? COL_OK : COL_DIM;
                emu_fb_rect(fb, 52 + i * 28, 198, 22, 22, COL_PANEL);
                emu_fb_rect(fb, 52 + i * 28, 198, 22, 2, c);
                snprintf(buf, sizeof(buf), "%c", e->g.ritual.signs[i] == 0 ? 'A' :
                         e->g.ritual.signs[i] == 1 ? 'B' : 'C');
                emu_text(fb, 59 + i * 28, 205, buf, c, 2);
            }
            emu_text_center(fb, 228, "A / B / C", COL_MUTED, 1);
        }
    } else {
        if (cgo_ascend_ready(&e->g)) {
            draw_panel(fb, 4, 176, 232, 52, 210);
            emu_fb_rect(fb, 4, 176, 232, 1, COL_GOLD);
            emu_text_center(fb, 182, txt(CGI_TXT_HINT_HOLD_B), COL_GOLD, 1);
            draw_seg_bar(fb, 30, 200, (int)(e->btn_hold_ms[EMU_BTN_B] * 100 / 3000),
                         COL_GOLD, 12, 12, 8, 3);
            if (e->toast_ms > 0) emu_text_center(fb, 212, e->toast, COL_DANGER, 1);
        } else {
            game_bottom_hint(e, fb, "[B] НАЗАД");
        }
    }
    if (e->toast_ms > 0 && (!cgo_ascend_ready(&e->g) || e->g.ritual.active)) {
        draw_panel(fb, 4, 150, 232, 24, 220);
        emu_text_center(fb, 158, e->toast, COL_GOLD, 1);
    }
}

static void draw_asc_scene(Emu *e, uint16_t *fb)
{
    uint32_t t = e->asc_ms;
    int rank = 9;
    emu_fb_clear(fb, COL_BLACK);
    if (t < 800) {
        emu_text_center(fb, 116, ". . .", COL_DIM, 1);
    } else if (t < 2600) {
        emu_text_center(fb, 112, txt(CGI_TXT_SCENE_ASCEND_1), COL_DANGER, 2);
    } else if (t < 5200) {
        int fl = ((t / 90u) & 1u);
        if (fl) emu_fb_rect(fb, 0, 0, 240, 240, EMU_RGB565(70, 4, 10));
        emu_draw_clip(fb, &e->assets, rank, 4, (int)((t / 120u) % 4u), 24, 6, 2);
    } else if (t < 7600) {
        emu_draw_bg(fb, &e->assets, 10);
        emu_text_center(fb, 112, txt(CGI_TXT_SCENE_ASCEND_2), COL_GOLD, 2);
    } else {
        emu_draw_bg(fb, &e->assets, 10);
        emu_draw_clip(fb, &e->assets, rank, 1, anim_frame(1, e->anim_ms), 24, 6, 2);
        emu_text_center(fb, 8, "ДЕМОН-ПРИНЦ", COL_GOLD, 1);
        emu_text_center(fb, 226, "[B] В ЛОГОВО", COL_MUTED, 1);
    }
}

static void draw_death(Emu *e, uint16_t *fb)
{
    emu_draw_bg(fb, &e->assets, 11);
    draw_panel(fb, 0, 0, 240, 240, 160);
    emu_text_center(fb, 14, "ЗАЛ СЛАВЫ", COL_GOLD, 2);
    draw_hall(e, fb, 50);
    emu_text_center(fb, 196, "[B] НОВЫЙ ОТСТУПНИК", COL_GOLD, 1);
}

void emu_render(Emu *e, uint16_t *fb)
{
    switch (e->screen) {
    case EMU_SCR_CAROUSEL:
        switch (e->page) {
        case EMU_PAGE_LAIR: page_lair(e, fb); break;
        case EMU_PAGE_GAMES: page_games(e, fb); break;
        case EMU_PAGE_ITEMS: page_items(e, fb); break;
        case EMU_PAGE_PATH: page_path(e, fb); break;
        case EMU_PAGE_CHRONICLE: page_chronicle(e, fb); break;
        case EMU_PAGE_SETTINGS: page_settings(e, fb); break;
        default: emu_fb_clear(fb, COL_BG); break;
        }
        break;
    case EMU_SCR_GAME: draw_game(e, fb); break;
    case EMU_SCR_RESULT: draw_result(e, fb); break;
    case EMU_SCR_NEW_RANK: draw_new_rank(e, fb); break;
    case EMU_SCR_PRAYER: draw_prayer(e, fb); break;
    case EMU_SCR_ASC_SCENE: draw_asc_scene(e, fb); break;
    case EMU_SCR_DEATH: draw_death(e, fb); break;
    case EMU_SCR_SLEEP: emu_fb_clear(fb, COL_BLACK); break;
    default: emu_fb_clear(fb, COL_BG); break;
    }
    if (e->offering_ms > 0 && e->screen == EMU_SCR_CAROUSEL) {
        /* подношение рисуется поверх страницы */
        draw_panel(fb, 24, 92, 192, 40, 230);
        emu_fb_rect(fb, 24, 92, 192, 1, COL_GOLD);
        emu_text_center(fb, 102, txt(CGI_TXT_UI_STATE_OFFERING), COL_GOLD, 2);
    }
}
