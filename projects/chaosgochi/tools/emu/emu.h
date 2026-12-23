#ifndef CGO_EMU_H
#define CGO_EMU_H

#include <stddef.h>
#include <stdint.h>

#include "cgo_core.h"
#include "cgo_games.h"

#define EMU_W 240
#define EMU_H 240
#define EMU_SCALE 3
#define EMU_FPS 30

#define EMU_RGB565(r, g, b) ((uint16_t)((((unsigned)(r) & 0xF8u) << 8) | \
                                       (((unsigned)(g) & 0xFCu) << 3) | \
                                       ((unsigned)(b) >> 3)))
#define COL_BLACK EMU_RGB565(0, 0, 0)
#define COL_WHITE EMU_RGB565(255, 245, 230)
#define COL_CREAM EMU_RGB565(255, 241, 222)
#define COL_MUTED EMU_RGB565(231, 179, 129)
#define COL_HP EMU_RGB565(255, 55, 88)
#define COL_SHIELD EMU_RGB565(79, 233, 235)
#define COL_CHAOS EMU_RGB565(211, 107, 255)
#define COL_GOLD EMU_RGB565(255, 211, 146)
#define COL_LINE EMU_RGB565(135, 83, 53)
#define COL_DANGER EMU_RGB565(255, 97, 91)
#define COL_OK EMU_RGB565(130, 239, 182)
#define COL_BG EMU_RGB565(10, 8, 16)
#define COL_PANEL EMU_RGB565(22, 14, 24)
#define COL_DIM EMU_RGB565(90, 62, 60)

enum {
    EMU_BTN_A = 0,
    EMU_BTN_B = 1,
    EMU_BTN_C = 2
};

enum {
    EMU_PAGE_LAIR = 0,
    EMU_PAGE_GAMES,
    EMU_PAGE_ITEMS,
    EMU_PAGE_PATH,
    EMU_PAGE_CHRONICLE,
    EMU_PAGE_SETTINGS,
    EMU_PAGE_COUNT
};

enum {
    EMU_SCR_CAROUSEL = 0,
    EMU_SCR_GAME,
    EMU_SCR_RESULT,
    EMU_SCR_NEW_RANK,
    EMU_SCR_PRAYER,
    EMU_SCR_ASC_SCENE,
    EMU_SCR_DEATH,
    EMU_SCR_SLEEP
};

typedef struct {
    uint8_t *blob;
    int owned;
    size_t len;
    uint32_t clip_off, bg_off, pidx_off, pdata_off, aidx_off, adata_off;
    uint32_t lair_fx_off, lair_fx_sz, ritual_fx_off, ritual_fx_sz;
    uint32_t seal_off, seal_sz, fidx_off, fdata_off;
    uint32_t gfx_off, gfx_sz, gcount, gtable;
    uint16_t audio_sizes[14];
    uint32_t audio_off[14];
    uint32_t bg_sizes[14];
} EmuAssets;

typedef struct {
    const uint8_t *pix;
    const uint16_t *pal;
    int ncolors;
    int w, h, bpp, alpha;
} EmuGfxFrame;

typedef struct {
    cgo_game g;
    cgo_session sess;
    EmuAssets assets;

    int screen;
    int page;
    int cursor;
    int list_mode;          /* 1 — курсор внутри списка страницы */
    int hall_mode;          /* 1 — подвкладка Зал славы */

    int game;               /* текущая игра CGI_GAME_* или CGO_SESSION_EMERGENCY */
    int rank_before;
    int new_rank;
    int result_new_rank;
    int result_dead;
    int result_ms;
    uint32_t game_ms;
    int newrank_ms;
    uint32_t asc_ms;
    uint32_t prayer_ms;
    uint32_t offering_ms;
    int offering_item;
    uint32_t anim_ms;
    uint32_t toast_ms;
    char toast[80];

    int asleep;
    int help_mode;          /* 0, 1 — подношение, 2 — отдых */
    uint32_t btn_hold_ms[3];
    uint8_t btn_held[3];
    int long_fired;
    int b_consumed;
    int help_chord;
    int reset_fired;
    int cancel_hold_ms;
    int save_timer_ms;
    uint64_t seed;
    uint8_t deferred[3];

    uint32_t epoch_sec;
    uint32_t epoch_frac_ms;
    float speed;
    void (*sfx_hook)(void *ctx, int idx);
    void *sfx_ctx;
    int sound_on;
    int muted;
    int quit;
    int checks;
    int fails;
    int trace;
    char save_path[260];
} Emu;

/* ---------- assets ---------- */
int emu_assets_load(EmuAssets *a, const char *path);
void emu_assets_free(EmuAssets *a);
int emu_assets_load_mem(EmuAssets *a, const uint8_t *data, size_t len);
int emu_gfx_get(EmuAssets *a, uint16_t id, uint32_t frame, EmuGfxFrame *out);

/* ---------- render ---------- */
void emu_render(Emu *e, uint16_t *fb);
/* примитивы для self-тестов/скринов */
void emu_fb_clear(uint16_t *fb, uint16_t c);
void emu_fb_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c);
void emu_fb_blend(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int alpha);
int emu_text_w(const char *s, int scale);
void emu_text(uint16_t *fb, int x, int y, const char *s, uint16_t c, int scale);
void emu_text_center(uint16_t *fb, int y, const char *s, uint16_t c, int scale);
void emu_draw_bg(uint16_t *fb, const EmuAssets *a, int idx);
void emu_draw_clip(uint16_t *fb, const EmuAssets *a, int rank, int state, int frame,
                   int x, int y, int scale);
void emu_draw_portal(uint16_t *fb, const EmuAssets *a, int frame);
void emu_draw_gfx(uint16_t *fb, const EmuAssets *a, uint16_t id, uint32_t frame,
                  int x, int y);

/* ---------- main logic ---------- */
void emu_init(Emu *e, uint64_t seed, const char *save_path, int reset,
              int assets_ok, const char *assets_path, float speed);
int emu_save(Emu *e);
int emu_load(Emu *e);
void emu_press(Emu *e, int btn);
void emu_release(Emu *e, int btn);
void emu_update(Emu *e, uint32_t dt_ms);
void emu_toast(Emu *e, const char *fmt, ...);
void emu_sfx(Emu *e, int idx);
int emu_help_ready(const cgo_game *g, int kind);
int emu_help_apply(cgo_game *g, int kind);

/* audio (SDL) */
int emu_audio_open(Emu *e);
void emu_audio_close(Emu *e);

/* selftest/benchmark */
int emu_selftest(Emu *e, const char *shots_dir);
int emu_benchmark(Emu *e, int seconds, uint16_t *fb);

#endif /* CGO_EMU_H */
