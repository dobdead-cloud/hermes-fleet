#if defined(__ANDROID__)
#include <SDL.h>
#include <SDL_system.h>
#include <android/log.h>
#else
#define SDL_MAIN_HANDLED
#include <SDL.h>
#endif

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
#include "events.h"
#include "font6x8.h"
#include "sound.h"

/* ==== Android (этап 3А): экранные кнопки, касания, ассеты из APK ==== */
#if defined(__ANDROID__)
#define WAH_AND_LOG(...) __android_log_print(ANDROID_LOG_INFO, "Wahagotchi", __VA_ARGS__)
#define WAH_PRINTF(...) WAH_AND_LOG(__VA_ARGS__)
#define WAH_AND_MAX_FINGERS 10

typedef struct {
    SDL_FingerID id;
    int active;
    int btn;
} WahAndFinger;

static const int g_and_btn_order[EMU_BTN_COUNT] = { EMU_BTN_VOLM, EMU_BTN_BOOT, EMU_BTN_VOLP };
static WahAndFinger g_and_fingers[WAH_AND_MAX_FINGERS];
static int g_and_btn_pressed[EMU_BTN_COUNT];
static int g_and_asset_bytes = -1;
static int g_and_buttons = 0;
static SDL_Renderer *g_and_ren = NULL;

/* Раскладка трёх кнопок: слева VOL-, по центру BOOT, справа VOL+.
 * Игровой квадрат 240x240 масштабируется по ширине и центрируется; в портрете
 * под ним остаётся полоса, в которой и живут кнопки. */
static void and_button_rects(int w, int h, SDL_Rect rects[EMU_BTN_COUNT])
{
    float aspect;
    float margin, gap, bw, bh, x0, y0;
    int i;

    if (w <= 0) {
        w = 720;
    }
    if (h <= 0) {
        h = 720;
    }
    aspect = (float)w / (float)h;
    if (aspect <= 1.0f) {
        float sq = (float)w;
        float bar = ((float)h - sq) * 0.5f;
        margin = (float)w * 0.035f;
        gap = (float)w * 0.025f;
        bw = ((float)w - 2.0f * margin - 2.0f * gap) / 3.0f;
        if (bar > sq * 0.30f) {
            bh = sq * 0.30f;
            y0 = ((float)h + sq) * 0.5f + (bar - bh) * 0.5f;
        } else {
            bh = bar * 0.72f;
            y0 = ((float)h + sq) * 0.5f + bar * 0.14f;
            if (bh < (float)h * 0.06f) {
                bh = (float)h * 0.06f;
            }
        }
        x0 = margin;
    } else {
        margin = (float)w * 0.02f;
        gap = (float)w * 0.015f;
        bw = ((float)w - 2.0f * margin - 2.0f * gap) / 3.0f;
        bh = (float)h * 0.17f;
        x0 = margin;
        y0 = (float)h - margin - bh;
        if (y0 < (float)h * 0.70f) {
            y0 = (float)h * 0.70f;
        }
    }
    for (i = 0; i < EMU_BTN_COUNT; i++) {
        rects[i].x = (int)(x0 + (bw + gap) * (float)i + 0.5f);
        rects[i].y = (int)(y0 + 0.5f);
        rects[i].w = (int)(bw + 0.5f);
        rects[i].h = (int)(bh + 0.5f);
    }
}

static void and_draw_label(SDL_Renderer *ren, int cx, int cy, int scale, const char *s,
                           Uint8 r, Uint8 g, Uint8 b)
{
    int n = (int)strlen(s);
    int x0 = cx - (n * 6 * scale) / 2;
    int y0 = cy - (8 * scale) / 2;
    int i, row, col;
    uint8_t rows[7];

    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    for (i = 0; i < n; i++) {
        font_glyph((uint32_t)(unsigned char)s[i], rows);
        for (row = 0; row < 7; row++) {
            for (col = 0; col < 5; col++) {
                if ((rows[row] & (uint8_t)(1u << (4 - col))) != 0u) {
                    SDL_Rect p;
                    p.x = x0 + (i * 6 + col) * scale;
                    p.y = y0 + row * scale;
                    p.w = scale;
                    p.h = scale;
                    SDL_RenderFillRect(ren, &p);
                }
            }
        }
    }
}

static void and_draw_buttons(SDL_Renderer *ren)
{
    static const char *labels[EMU_BTN_COUNT] = { "VOL-", "BOOT", "VOL+" };
    SDL_Rect rects[EMU_BTN_COUNT];
    int ow = 0, oh = 0;
    int i;

    if (ren == NULL) {
        return;
    }
    if (SDL_GetRendererOutputSize(ren, &ow, &oh) != 0 || ow <= 0 || oh <= 0) {
        return;
    }
    and_button_rects(ow, oh, rects);
    for (i = 0; i < EMU_BTN_COUNT; i++) {
        SDL_Rect r = rects[i];
        SDL_Rect inner;
        int down = g_and_btn_pressed[g_and_btn_order[i]] > 0;
        int scale;

        SDL_SetRenderDrawColor(ren, (Uint8)(down ? 118 : 44), (Uint8)(down ? 100 : 42),
                               (Uint8)(down ? 80 : 50), 255);
        SDL_RenderFillRect(ren, &r);
        SDL_SetRenderDrawColor(ren, (Uint8)(down ? 226 : 118), (Uint8)(down ? 196 : 114),
                               (Uint8)(down ? 140 : 124), 255);
        SDL_RenderDrawRect(ren, &r);
        inner = r;
        inner.x += 2;
        inner.y += 2;
        inner.w -= 4;
        inner.h -= 4;
        SDL_RenderDrawRect(ren, &inner);
        scale = r.h / 22;
        if (scale < 2) {
            scale = 2;
        }
        if (scale > 5) {
            scale = 5;
        }
        and_draw_label(ren, r.x + r.w / 2, r.y + r.h / 2, scale, labels[i],
                       (Uint8)(down ? 255 : 226), (Uint8)(down ? 250 : 216),
                       (Uint8)(down ? 230 : 196));
    }
}

static void and_finger_down(Emu *e, const SDL_TouchFingerEvent *tf)
{
    int w = 0, h = 0, i, slot = -1;
    SDL_Rect rects[EMU_BTN_COUNT];
    int px, py, btn = -1;

    if (e == NULL) {
        return;
    }
    if (g_and_ren == NULL || SDL_GetRendererOutputSize(g_and_ren, &w, &h) != 0 || w <= 0 ||
        h <= 0) {
        w = 720;
        h = 720;
    }
    and_button_rects(w, h, rects);
    px = (int)(tf->x * (float)w);
    py = (int)(tf->y * (float)h);
    for (i = 0; i < EMU_BTN_COUNT; i++) {
        if (px >= rects[i].x && px < rects[i].x + rects[i].w && py >= rects[i].y &&
            py < rects[i].y + rects[i].h) {
            btn = g_and_btn_order[i];
            break;
        }
    }
    for (i = 0; i < WAH_AND_MAX_FINGERS; i++) {
        if (!g_and_fingers[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return;
    }
    WAH_AND_LOG("touch down: x=%.3f y=%.3f px=%d py=%d btn=%d (screen %dx%d)",
                (double)tf->x, (double)tf->y, px, py, btn, w, h);
    g_and_fingers[slot].id = tf->fingerId;
    g_and_fingers[slot].active = 1;
    g_and_fingers[slot].btn = btn;
    if (btn >= 0) {
        g_and_btn_pressed[btn]++;
        emu_button_down(e, btn);
    }
}

static void and_finger_up(Emu *e, const SDL_TouchFingerEvent *tf)
{
    int i;

    for (i = 0; i < WAH_AND_MAX_FINGERS; i++) {
        if (g_and_fingers[i].active && g_and_fingers[i].id == tf->fingerId) {
            int btn = g_and_fingers[i].btn;
            g_and_fingers[i].active = 0;
            g_and_fingers[i].btn = -1;
            if (btn >= 0 && e != NULL) {
                if (g_and_btn_pressed[btn] > 0) {
                    g_and_btn_pressed[btn]--;
                }
                emu_button_up(e, btn);
            }
            return;
        }
    }
}

/* Ассеты из APK читаются через SDL_RWFromFile (AAssetManager). */
static int and_probe_assets(void)
{
    static const char *names[] = { "wahagotchi/README.md", "wahagotchi/assets.txt", "README.md" };
    size_t k;

    for (k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
        SDL_RWops *rw = SDL_RWFromFile(names[k], "rb");
        if (rw != NULL) {
            Sint64 sz = SDL_RWsize(rw);
            char head[80];
            size_t n = SDL_RWread(rw, head, 1, sizeof(head) - 1);
            size_t q;
            head[n] = '\0';
            for (q = 0; q < n; q++) {
                if (head[q] == '\n' || head[q] == '\r') {
                    head[q] = ' ';
                }
            }
            SDL_RWclose(rw);
            g_and_asset_bytes = (int)sz;
            WAH_AND_LOG("asset %s: %d bytes, head=[%s]", names[k], g_and_asset_bytes, head);
            return 0;
        }
    }
    g_and_asset_bytes = -1;
    WAH_AND_LOG("asset: NOT FOUND in APK (%s)", SDL_GetError());
    return -1;
}
#endif /* __ANDROID__ */
#if !defined(__ANDROID__)
#define WAH_PRINTF(...) printf(__VA_ARGS__)
#endif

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
        return EMU_BTN_VOLM;
    case SDLK_DOWN:
    case SDLK_RIGHT:
        return EMU_BTN_VOLP;
    case SDLK_SPACE:
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return EMU_BTN_BOOT;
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
#if defined(__ANDROID__)
        } else if (ev.type == SDL_FINGERDOWN) {
            and_finger_down(e, &ev.tfinger);
        } else if (ev.type == SDL_FINGERUP) {
            and_finger_up(e, &ev.tfinger);
#endif
        }
    }
}

static void present(Emu *e, SDL_Renderer *ren, SDL_Texture *tex)
{
    SDL_UpdateTexture(tex, NULL, e->fb, EMU_W * (int)sizeof(uint16_t));
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
#if defined(__ANDROID__)
    /* Кадр 240x240 растягивается на ширину экрана (SDL_RenderSetLogicalSize),
     * а экранные кнопки рисуются в пикселях окна под ним. Логический размер
     * на время между кадрами сброшен, чтобы SDL отдавал касания в координатах
     * всего окна, а не только квадрата 240x240. */
    SDL_RenderSetLogicalSize(ren, EMU_W, EMU_H);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderSetLogicalSize(ren, 0, 0);
    if (g_and_buttons) {
        and_draw_buttons(ren);
    }
#else
    SDL_RenderCopy(ren, tex, NULL, NULL);
#endif
    SDL_RenderPresent(ren);
}

/* Держит ровно 30 FPS: абсолютные дедлайны, грубый сон + короткий дожим. */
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

/* ==== Звук: трекер событий + SDL-аудио / запись WAV (этап 4) ==== */

typedef struct {
    SDL_AudioDeviceID dev;
    WahSndTracker trk;
    WahSndWav wav;
    int wav_on;
    int16_t pcm[WAH_SND_MAX_SAMPLES];
} WahAudio;

static WahAudio g_audio;
static const char *g_sound_wav = "";

static void audio_init(Emu *e, const char *wav_path, int open_dev)
{
    memset(&g_audio, 0, sizeof(g_audio));
    wah_snd_init(&g_audio.trk, e);
    if (wav_path != NULL && wav_path[0] != '\0') {
        if (wah_snd_wav_open(&g_audio.wav, wav_path, WAH_SND_RATE) == 0) {
            g_audio.wav_on = 1;
        }
    }
    if (open_dev && SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want;
        SDL_AudioSpec have;
        SDL_zero(want);
        SDL_zero(have);
        want.freq = WAH_SND_RATE;
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 1024;
        g_audio.dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (g_audio.dev != 0) {
            SDL_PauseAudioDevice(g_audio.dev, 0);
#if defined(__ANDROID__)
            WAH_AND_LOG("audio: SDL audio device opened, %d Hz mono S16", have.freq);
#endif
        } else {
#if defined(__ANDROID__)
            WAH_AND_LOG("audio: SDL audio device unavailable (%s)", SDL_GetError());
#endif
        }
    }
}

static void audio_poll(Emu *e)
{
    int ev = wah_snd_poll(&g_audio.trk, e);
    int n;

    if (ev == WAH_SND_NONE) {
        return;
    }
    n = wah_snd_render(ev, g_audio.pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
    if (n <= 0) {
        return;
    }
    if (g_audio.dev != 0) {
        (void)SDL_QueueAudio(g_audio.dev, g_audio.pcm, (Uint32)(n * 2));
    }
    if (g_audio.wav_on) {
        wah_snd_wav_append(&g_audio.wav, g_audio.pcm, n);
    }
}

static void audio_finish(void)
{
    if (g_audio.wav_on) {
        wah_snd_wav_close(&g_audio.wav);
        g_audio.wav_on = 0;
    }
    if (g_audio.dev != 0) {
        SDL_CloseAudioDevice(g_audio.dev);
        g_audio.dev = 0;
    }
}

/* ==== Самотест: полный цикл тремя кнопками через SDL-события клавиатуры ==== */

typedef struct {
    Emu *e;
    double dt;
    int fails;
    const char *shots;
    int shot_no;
} TestCtx;

static void t_check(TestCtx *t, int cond, const char *msg)
{
    if (!cond) {
#if defined(__ANDROID__)
        WAH_AND_LOG("SELFTEST FAIL: %s (state=%s day=%u tick=%llu)", msg,
                    fsm_state_name(t->e->g.state), (unsigned)t->e->g.day,
                    (unsigned long long)t->e->g.tick);
#endif
        fprintf(stderr, "SELFTEST FAIL: %s (state=%s day=%u tick=%llu)\n", msg,
                fsm_state_name(t->e->g.state), (unsigned)t->e->g.day,
                (unsigned long long)t->e->g.tick);
        t->fails++;
    }
}

static void t_shot(TestCtx *t, const char *name)
{
    char path[700];
    if (t->shots == NULL || t->shots[0] == '\0') {
        return;
    }
    emu_render(t->e);
    snprintf(path, sizeof(path), "%s/%02d_%s.bmp", t->shots, t->shot_no++, name);
    emu_save_bmp(t->e, path);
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
        audio_poll(t->e);
        if (do_render) {
            emu_render(t->e);
        }
    }
}

static void t_hold(TestCtx *t, SDL_Keycode key, double ms)
{
    int frames = (int)(ms / t->dt) + 1;
    int i;
    t_push_key(key, 1);
    t_pump(t);
    for (i = 0; i < frames; i++) {
        t_pump(t);
        emu_update(t->e, t->dt);
        audio_poll(t->e);
        emu_render(t->e);
    }
    t_push_key(key, 0);
    t_pump(t);
}

static void t_open_menu_item(TestCtx *t, uint8_t item)
{
    int guard = 0;
    t_check(t, t->e->g.state == ST_MAIN, "ожидался ST_MAIN перед меню");
    if (t->e->g.state != ST_MAIN) {
        return;
    }
    t_tap(t, SDLK_SPACE);
    t_check(t, t->e->g.state == ST_MENU, "BOOT на главном должен открыть меню");
    while (fsm_menu_current_item(&t->e->g) != item && guard++ < 30) {
        t_tap(t, SDLK_DOWN);
    }
    t_check(t, fsm_menu_current_item(&t->e->g) == item, "пункт меню не найден");
    t_tap(t, SDLK_SPACE);
}

static void t_leave_sub(TestCtx *t)
{
    t_hold(t, SDLK_SPACE, 800.0);
    t_hold(t, SDLK_SPACE, 800.0);
    t_check(t, t->e->g.state == ST_MAIN, "возврат долгим BOOT в ST_MAIN");
}

static int run_selftest(const char *shots_dir, uint64_t seed)
{
    Emu e;
    TestCtx t;
    char save_path[700];
    char old_name[WAH_NAME_MAX];
    uint8_t old_skin;
    int caught = 0;
    int ambush_shots = 0;
    int shot_blip = 0;
    int shot_dozor = 0;
    int guard = 0;
    int missions_in_dc = 0;
    int mem_before;
    int total_fails;
    char path[700];

    memset(&t, 0, sizeof(t));
    t.e = &e;
    t.dt = 1000.0 / 30.0;
    t.shots = shots_dir;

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

    emu_init(&e, seed, save_path[0] != '\0' ? save_path : NULL, 1);
    audio_init(&e, g_sound_wav, 0);
    e.tick_rate = 1.0;      /* 1 игровая минута в секунду */
    e.radar_speed = 60.0;   /* ускорение виртуального времени радара для самотеста */
    e.setting_screen_sleep = 0;

    /* 1. Загрузка. */
    t_check(&t, e.g.state == ST_BOOT, "старт в ST_BOOT");
    t_frames(&t, 12, 1);
    t_shot(&t, "boot");
    t_frames(&t, 30, 1);
    t_check(&t, e.g.state == ST_NEW_RECRUIT, "ST_BOOT -> ST_NEW_RECRUIT без сейва");
#if defined(__ANDROID__)
    t_check(&t, g_and_asset_bytes > 0, "ассет из APK прочитан");
#endif
    t_shot(&t, "new_recruit");

    /* 2. Неофит. */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "новый боец -> ST_MAIN");
    t_check(&t, e.g.fighter.career_stage == 1u && !e.g.fighter.flag_black_rage,
            "карьера начинается с неофита");
    t_shot(&t, "main");
    if (save_path[0] != '\0') {
        FILE *fp = fopen(save_path, "rb");
        t_check(&t, fp != NULL, "сейв создан после зачисления");
        if (fp != NULL) {
            fclose(fp);
        }
    }

    /* 3. Приказ дня как модалка из меню. */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MENU, "BOOT -> меню");
    t_check(&t, fsm_menu_current_item(&e.g) == WAH_MENU_ORDER, "первый пункт — приказ дня");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_ORDER, "выбор приказа открывает ST_ORDER");
    t_shot(&t, "order");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "приказ выбран -> ST_MAIN");

    /* 4. Подэкраны §6: карточка, реликварий, хроника, настройки. */
    t_open_menu_item(&t, WAH_MENU_UNIT_CARD);
    t_check(&t, e.g.state == ST_SUB && e.sub_mode == EMU_SUB_UNIT_CARD, "карточка бойца");
    t_shot(&t, "unit_card");
    t_leave_sub(&t);

    t_open_menu_item(&t, WAH_MENU_RELIQUARY);
    t_check(&t, e.g.state == ST_SUB && e.sub_mode == EMU_SUB_RELIQUARY, "реликварий");
    t_shot(&t, "reliquary");
    t_leave_sub(&t);

    t_open_menu_item(&t, WAH_MENU_CHRONICLE);
    t_check(&t, e.g.state == ST_SUB && e.sub_mode == EMU_SUB_CHRONICLE, "хроника");
    t_shot(&t, "chronicle");
    t_leave_sub(&t);

    t_open_menu_item(&t, WAH_MENU_SETTINGS);
    t_check(&t, e.g.state == ST_SUB && e.sub_mode == EMU_SUB_SETTINGS, "настройки");
    t_shot(&t, "settings");
    t_leave_sub(&t);

    /* 5. Зачистка 15 минут → 3 блипа → засада. */
    e.tick_rate = 1.0;
    t_open_menu_item(&t, WAH_MENU_MISSION);
    t_check(&t, e.g.state == ST_SUB && e.sub_mode == EMU_SUB_SECTOR, "выбор отсека");
    t_shot(&t, "sector");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.sub_mode == EMU_SUB_EQUIPMENT, "выбор снаряжения");
    t_shot(&t, "equipment");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.sub_mode == EMU_SUB_DURATION, "выбор длительности");
    while (e.sub_cursor != 1) {
        t_tap(&t, SDLK_DOWN);
    }
    t_shot(&t, "duration");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MISSION_BRIEF, "брифинг");
    t_check(&t, e.g.selected_duration_idx == 1u, "длительность 15 мин");
    t_shot(&t, "brief");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_RADAR, "брифинг -> ST_RADAR");
    WAH_PRINTF("selftest: mission seed=%llu dur=%u min next_blip=%u ms\n",
           (unsigned long long)e.g.mission.seed, (unsigned)e.g.mission.duration_min,
           (unsigned)e.g.mission.next_blip_at_ms);

    guard = 0;
    while (e.g.state == ST_RADAR && guard++ < 4000) {
        t_pump(&t);
        emu_update(&e, t.dt);
        audio_poll(&e);
        emu_render(&e);
        if (e.g.state == ST_RADAR && e.g.mission.blip_active) {
            if (!shot_blip) {
                t_shot(&t, "radar_blip");
                shot_blip = 1;
            }
            if (e.g.mission.blips_spawned <= 2u) {
                t_tap(&t, SDLK_SPACE);
                caught++;
                if (!shot_dozor) {
                    t_shot(&t, "radar_dozor");
                    shot_dozor = 1;
                }
            }
        }
        if (e.g.state == ST_AMBUSH) {
            if (ambush_shots == 0) {
                t_shot(&t, "ambush");
            }
            ambush_shots++;
            {
                int ag = 0;
                while (e.g.state == ST_AMBUSH && ag++ < 120) {
                    t_pump(&t);
                    emu_update(&e, t.dt);
                    audio_poll(&e);
                    emu_render(&e);
                }
            }
        }
    }
    WAH_PRINTF("selftest: radar end state=%s spawned=%u dodged=%u missed=%u ambushes=%u caught_taps=%d ambush_screens=%d\n",
           fsm_state_name(e.g.state), (unsigned)e.g.mission.blips_spawned,
           (unsigned)e.g.mission.blips_dodged, (unsigned)e.g.mission.blips_missed,
           (unsigned)e.g.mission.ambushes, caught, ambush_shots);
    t_check(&t, e.g.mission.blips_spawned >= 3u, "на зачистке не менее 3 блипов");
    t_check(&t, e.g.mission.blips_dodged >= 2u, "два блипа пойманы дозором");
    t_check(&t, e.g.mission.ambushes >= 1u && ambush_shots >= 1, "пропуск блипа дал засаду");
    t_check(&t, e.g.state == ST_RESULT, "зачистка завершена экраном итогов");
    t_shot(&t, "result");
    t_tap(&t, SDLK_SPACE);
    if (e.g.state == ST_ORDER) {
        t_tap(&t, SDLK_SPACE);
    }
    t_check(&t, e.g.state == ST_MAIN, "итоги -> ST_MAIN");

    /* 6. Голод доводит Ярость до 100 → Рота Смерти. */
    e.tick_rate = 600.0;
    guard = 0;
    while (!e.g.fighter.flag_black_rage && guard++ < 4000) {
        emu_update(&e, t.dt);
        audio_poll(&e);
    }
    t_check(&t, e.g.fighter.flag_black_rage != 0u, "Ярость 100 -> Рота Смерти");
    t_check(&t, e.g.fighter.curse.rage == 100u, "Ярость 100");
    t_frames(&t, 1, 1);
    if (e.g.state == ST_MAIN) {
        t_frames(&t, 1, 1);
    }
    t_check(&t, e.g.state == ST_CARD, "ключевая сцена Роты Смерти (ST_CARD)");
    t_shot(&t, "death_company_card");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "после сцены -> ST_MAIN");
    t_shot(&t, "death_company_main");

    /* Меню Роты Смерти урезано. */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MENU, "меню в Роте Смерти");
    t_check(&t, fsm_menu_visible_count(&e.g) == 5u, "в Роте Смерти 5 пунктов меню");
    t_check(&t, fsm_menu_current_item(&e.g) == WAH_MENU_MISSION, "первый пункт Роты — Зачистка");
    t_shot(&t, "death_company_menu");
    t_hold(&t, SDLK_SPACE, 800.0); /* долгий BOOT из меню → ST_MAIN */
    {
        int g2 = 0;
        while (e.g.state == ST_CARD && g2++ < 3) {
            t_tap(&t, SDLK_SPACE); /* закрыть карточку (срочная операция/сцена) */
        }
    }
    t_check(&t, e.g.state == ST_MAIN, "выход из меню Роты в ST_MAIN");

    /* 7. Вылазки Роты Смерти до гибели. */
    e.tick_rate = 1.0;
    snprintf(old_name, sizeof(old_name), "%s", e.g.fighter.name);
    old_skin = e.g.fighter.skin;
    mem_before = (int)e.g.memorial_count;
    missions_in_dc = 0;
    guard = 0;
    while (e.g.state != ST_DEATH && guard++ < 40) {
        if (e.g.state == ST_MAIN) {
            int mg = 0;
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.state == ST_MENU, "меню перед вылазкой Роты");
            while (fsm_menu_current_item(&e.g) != WAH_MENU_MISSION && mg++ < 20) {
                t_tap(&t, SDLK_DOWN);
            }
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.sub_mode == EMU_SUB_SECTOR, "выбор отсека в Роте");
            t_tap(&t, SDLK_SPACE);
            t_tap(&t, SDLK_SPACE);
            while (e.sub_cursor != 0 && mg++ < 40) {
                t_tap(&t, SDLK_UP);
            }
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.state == ST_MISSION_BRIEF, "брифинг Роты");
            t_tap(&t, SDLK_SPACE);
            t_check(&t, e.g.state == ST_RADAR, "радар Роты");
            missions_in_dc++;
            {
                int rg = 0;
                while (e.g.state == ST_RADAR && rg++ < 1500) {
                    t_pump(&t);
                    emu_update(&e, t.dt);
                    audio_poll(&e);
                    emu_render(&e);
                    if (e.g.state == ST_RADAR && e.g.mission.blip_active) {
                        t_tap(&t, SDLK_SPACE); /* дозор, чтобы не копить травмы */
                    }
                }
            }
        } else if (e.g.state == ST_AMBUSH) {
            t_frames(&t, 40, 1);
        } else if (e.g.state == ST_RESULT) {
            t_tap(&t, SDLK_SPACE);
        } else if (e.g.state == ST_RUBICON) {
            if (e.rubicon_cursor == 0) {
                t_tap(&t, SDLK_DOWN);
            }
            t_tap(&t, SDLK_SPACE); /* саркофаг */
        } else if (e.g.state == ST_CARD) {
            t_tap(&t, SDLK_SPACE);
        } else if (e.g.state == ST_ORDER) {
            t_tap(&t, SDLK_SPACE);
        } else if (e.g.state == ST_DEATH) {
            break;
        } else if (e.g.state == ST_MEMORIAL) {
            break;
        } else {
            break;
        }
    }
    WAH_PRINTF("selftest: death company missions=%d death_cause=%u state=%s\n", missions_in_dc,
           (unsigned)e.g.death_cause, fsm_state_name(e.g.state));
    t_check(&t, e.g.state == ST_DEATH, "счётчик Роты довёл до ST_DEATH");
    t_check(&t, e.g.death_cause == WAH_DEATH_CAUSE_BLACK_RAGE, "гибель в Роте Смерти");
    t_check(&t, e.g.memorial_count == (uint8_t)(mem_before + 1), "запись в мемориале");
    t_shot(&t, "death");

    /* 8. Мемориал → наследник. */
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MEMORIAL, "ST_DEATH -> ST_MEMORIAL");
    t_check(&t, e.g.memorial_count >= 1u, "мемориал не пуст");
    t_check(&t, strcmp(e.g.memorial[e.g.memorial_count - 1u].name, old_name) == 0,
            "имя павшего в мемориале");
    t_check(&t, e.g.memorial[e.g.memorial_count - 1u].skin == old_skin, "скин павшего");
    t_shot(&t, "memorial");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_NEW_RECRUIT, "мемориал -> ST_NEW_RECRUIT");
    t_shot(&t, "successor");
    t_tap(&t, SDLK_DOWN);
    t_tap(&t, SDLK_DOWN);
    t_tap(&t, SDLK_DOWN);
    t_check(&t, e.new_recruit_cursor == 3, "выбор ордена Плакальщики");
    t_tap(&t, SDLK_SPACE);
    t_check(&t, e.g.state == ST_MAIN, "наследник зачислен -> ST_MAIN");
    t_check(&t, e.g.fighter.skin == WAH_SKIN_LAMENTERS, "новый боец — Плакальщик");
    t_check(&t, e.g.fighter.flag_black_rage == 0u, "новый боец не в Роте Смерти");
    t_check(&t, e.g.fighter.missions == 0u && e.g.fighter.xp == 0u, "новый боец чистый");
    t_check(&t, e.g.pending_death == 0u, "флаг гибели сброшен");
    t_check(&t, e.g.memorial_count == (uint8_t)(mem_before + 1), "мемориал сохранён");
    t_shot(&t, "successor_main");

    /* 10. Этап 7: мини-игры, перегрев/заклинивание, боссы, срочная операция. */
    {
        Emu m;
        TestCtx tm;
        int guard2;
        int max_heat;
        int jam_seen = 0;
        int shoot_res;
        int shoot_hits;
        int block_res;
        int boss_turn[2] = { 0, 0 };
        int boss_win[2] = { 0, 0 };
        int boss_id;
        char path2[700];

        tm.e = &m;
        tm.dt = 1000.0 / 30.0;
        tm.fails = 0;
        tm.shots = NULL;
        tm.shot_no = 0;

        /* «Стрельба»: попадание, перегрев, заклинивание, выход из клина. */
        emu_init(&m, 777u, NULL, 1);
        emu_finish_boot(&m);
        m.g.state = ST_MAIN;
        m.g.order_pending = 0;
        m.g.urgent_active = 0;
        m.tick_rate = 0.0;
        emu_minigame_start(&m, EMU_MINI_SHOOT);
        t_check(&t, m.g.state == ST_MINIGAME && m.mini.kind == EMU_MINI_SHOOT,
                "этап 7: «Стрельба» стартует");
        guard2 = 0;
        while (!m.mini.target_active && guard2++ < 120) {
            emu_update(&m, tm.dt);
        }
        t_check(&t, m.mini.target_active, "этап 7: цель появилась");
        if (shots_dir != NULL && shots_dir[0] != '\0') {
            emu_render(&m);
            snprintf(path2, sizeof(path2), "%s/%02d_minigame_shoot.bmp", shots_dir, t.shot_no++);
            emu_save_bmp(&m, path2);
        }
        m.mini.aim_x = m.mini.target_x;
        emu_minigame_fire(&m);
        t_check(&t, m.mini.hits == 1, "этап 7: попадание по цели");
        max_heat = 0;
        guard2 = 0;
        while (m.mini.overheat_left <= 0.0 && m.mini.result == 0 && guard2++ < 200) {
            emu_minigame_fire(&m);
            if (m.mini.heat > max_heat) {
                max_heat = m.mini.heat;
            }
            emu_update(&m, tm.dt);
        }
        t_check(&t, m.mini.overheat_left > 0.0 && max_heat >= 100,
                "этап 7: перегрев при 100");
        if (shots_dir != NULL && shots_dir[0] != '\0') {
            emu_render(&m);
            snprintf(path2, sizeof(path2), "%s/%02d_minigame_overheat.bmp", shots_dir, t.shot_no++);
            emu_save_bmp(&m, path2);
        }
        guard2 = 0;
        while ((m.mini.overheat_left > 0.0 || m.mini.jam_left <= 0.0) &&
               m.mini.result == 0 && guard2++ < 600) {
            if (m.mini.overheat_left <= 0.0 && m.mini.jam_left <= 0.0) {
                emu_minigame_fire(&m);
            }
            emu_update(&m, tm.dt);
        }
        jam_seen = (m.mini.jam_left > 0.0) ? 1 : 0;
        t_check(&t, jam_seen, "этап 7: заклинивание");
        if (shots_dir != NULL && shots_dir[0] != '\0' && jam_seen) {
            emu_render(&m);
            snprintf(path2, sizeof(path2), "%s/%02d_minigame_jam.bmp", shots_dir, t.shot_no++);
            emu_save_bmp(&m, path2);
        }
        if (jam_seen) {
            int jt;
            for (jt = 0; jt < 4; jt++) {
                emu_minigame_fire(&m);
            }
            t_check(&t, m.mini.jam_left <= 0.0, "этап 7: 4 нажатия снимают клин");
        }
        guard2 = 0;
        while (m.mini.result == 0 && guard2++ < 800) {
            emu_update(&m, tm.dt);
        }
        shoot_res = m.mini.result;
        shoot_hits = m.mini.hits;
        t_check(&t, shoot_res == 1 || shoot_res == 2, "этап 7: «Стрельба» завершается");
        t_tap(&tm, SDLK_SPACE);
        t_check(&t, m.g.state == ST_MAIN, "этап 7: выход из «Стрельбы» в ST_MAIN");

        /* «Блок»: 6 раундов, все стойки угаданы → победа. */
        emu_minigame_start(&m, EMU_MINI_BLOCK);
        t_check(&t, m.g.state == ST_MINIGAME && m.mini.kind == EMU_MINI_BLOCK,
                "этап 7: «Блок» стартует");
        guard2 = 0;
        while (m.mini.result == 0 && guard2++ < 400) {
            emu_update(&m, tm.dt);
            if (m.mini.block_shown) {
                m.mini.block_stance = m.mini.block_lane;
                t_tap(&tm, SDLK_SPACE);
            }
        }
        block_res = m.mini.result;
        t_check(&t, block_res == 1 && m.mini.block_peer >= 4, "этап 7: «Блок» — победа");
        if (shots_dir != NULL && shots_dir[0] != '\0') {
            emu_render(&m);
            snprintf(path2, sizeof(path2), "%s/%02d_minigame_block.bmp", shots_dir, t.shot_no++);
            emu_save_bmp(&m, path2);
        }
        t_tap(&tm, SDLK_SPACE);
        t_check(&t, m.g.state == ST_MAIN, "этап 7: выход из «Блока» в ST_MAIN");

        /* Боссы: Магус (0) и Патриарх (1) — бой 5–10 ходов, без зависаний. */
        for (boss_id = 0; boss_id < 2; boss_id++) {
            emu_init(&m, 4242u + (uint64_t)boss_id, NULL, 1);
            emu_finish_boot(&m);
            m.g.state = ST_MAIN;
            m.g.order_pending = 0;
            m.g.urgent_active = 0;
            m.tick_rate = 0.0;
            m.g.selected_equipment = 2;
            m.g.fighter.stats.strength = 60;
            m.g.fighter.stats.endurance = 60;
            emu_boss_start(&m, boss_id);
            t_check(&t, m.g.state == ST_BOSS && m.boss.active, "этап 7: бой с боссом стартует");
            if (shots_dir != NULL && shots_dir[0] != '\0') {
                emu_render(&m);
                snprintf(path2, sizeof(path2), "%s/%02d_boss_%s.bmp", shots_dir, t.shot_no++,
                         boss_id == 0 ? "magus" : "patriarch");
                emu_save_bmp(&m, path2);
            }
            guard2 = 0;
            while (m.boss.active && m.boss.result == 0 && guard2++ < 20) {
                t_tap(&tm, SDLK_SPACE);
            }
            boss_turn[boss_id] = m.boss.turn;
            boss_win[boss_id] = m.boss.result;
            t_check(&t, m.boss.result != 0, "этап 7: бой с боссом завершён");
            t_check(&t, m.boss.turn >= 5 && m.boss.turn <= 10,
                    "этап 7: бой с боссом 5–10 ходов");
            t_check(&t, m.g.state == ST_RESULT || m.g.state == ST_RUBICON ||
                            m.g.state == ST_DEATH,
                    "этап 7: исход боя с боссом");
        }
        t_check(&t, boss_win[0] == 1 && boss_win[1] == 1, "этап 7: оба босса побеждены");

        /* Срочная операция: карточка в ST_MAIN, «ВЫПОЛНИТЬ» даёт реквизицию. */
        emu_init(&m, 909u, NULL, 1);
        emu_finish_boot(&m);
        m.g.state = ST_MAIN;
        m.g.order_pending = 0;
        m.g.urgent_active = 0;
        m.tick_rate = 0.0;
        m.urgent_shown_deadline = 0;
        events_urgent_start(&m.g, 2u, 30u);
        emu_update(&m, tm.dt);
        t_check(&t, m.g.state == ST_CARD && m.card.action == EMU_CARD_ACT_URGENT,
                "этап 7: карточка срочной операции");
        if (shots_dir != NULL && shots_dir[0] != '\0') {
            emu_render(&m);
            snprintf(path2, sizeof(path2), "%s/%02d_urgent.bmp", shots_dir, t.shot_no++);
            emu_save_bmp(&m, path2);
        }
        {
            int32_t req_before = m.g.fighter.requisition;
            t_tap(&tm, SDLK_SPACE);
            t_check(&t, m.g.state == ST_MAIN && m.g.urgent_active == 0u &&
                            m.g.urgent_result == 2u,
                    "этап 7: срочная операция выполнена");
            t_check(&t, m.g.fighter.requisition == req_before + 15,
                    "этап 7: награда за срочную операцию");
        }

        WAH_PRINTF("selftest: stage7 shoot result=%d hits=%d maxheat=%d jam=%d block=%d "
                   "boss0 turn=%d win=%d boss1 turn=%d win=%d urgent=ok\n",
                   shoot_res, shoot_hits, max_heat, jam_seen, block_res, boss_turn[0],
                   boss_win[0], boss_turn[1], boss_win[1]);
        t_check(&t, tm.fails == 0, "этап 7: вложенные проверки без провалов");
    }

    /* 9. Дополнительные экраны (снимки через копию состояния). */
    if (shots_dir != NULL && shots_dir[0] != '\0') {
        Emu tmp;
        tmp = e;
        tmp.g.state = ST_RUBICON;
        tmp.g.fighter.pending_rubicon = 1;
        emu_render(&tmp);
        snprintf(path, sizeof(path), "%s/%02d_extra_rubicon.bmp", shots_dir, t.shot_no++);
        emu_save_bmp(&tmp, path);

        tmp = e;
        tmp.g.state = ST_SLEEP;
        emu_render(&tmp);
        snprintf(path, sizeof(path), "%s/%02d_extra_sleep.bmp", shots_dir, t.shot_no++);
        emu_save_bmp(&tmp, path);

        tmp = e;
        tmp.g.state = ST_MINIGAME;
        emu_render(&tmp);
        snprintf(path, sizeof(path), "%s/%02d_extra_minigame.bmp", shots_dir, t.shot_no++);
        emu_save_bmp(&tmp, path);
    }

    total_fails = t.fails;
    WAH_PRINTF("selftest: sound ping=%d dozor=%d ambush=%d click=%d result=%d death=%d rage=%d low=%d wav_samples=%u\n",
               g_audio.trk.events[WAH_SND_PING], g_audio.trk.events[WAH_SND_DOZOR],
               g_audio.trk.events[WAH_SND_AMBUSH], g_audio.trk.events[WAH_SND_CLICK],
               g_audio.trk.events[WAH_SND_RESULT], g_audio.trk.events[WAH_SND_DEATH],
               g_audio.trk.events[WAH_SND_RAGE], g_audio.trk.events[WAH_SND_LOW],
               (unsigned)g_audio.wav.samples);
    audio_finish();
    WAH_PRINTF("selftest: %s (fails=%d, frames=%lu, screenshots=%d)\n",
           total_fails == 0 ? "PASS" : "FAIL", total_fails, e.frames, t.shot_no);
    SDL_Quit();
    return total_fails == 0 ? 0 : 1;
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
    e.tick_rate = 1.0;
    e.setting_screen_sleep = 0;
    emu_finish_boot(&e); /* -> ST_NEW_RECRUIT */
    e.g.state = ST_MAIN;
    radar_start(&e.g, 0u, 0u, 15u);
    e.boot_done = 1;
    e.last_activity_ms = e.now_ms;
    e.dim_radar = 0;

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

/* ==== Основной цикл и CLI ==== */

static void print_help(const char *argv0)
{
    printf("Вахагочи — SDL2-эмулятор экрана 240x240 x3 (этап 3)\n");
    printf("Запуск: %s [опции]\n", argv0);
    printf("Опции:\n");
    printf("  --seed N          зерно генератора (по умолчанию 20261216)\n");
    printf("  --save PATH       файл сейва (по умолчанию wahagotchi_emu.sav)\n");
    printf("  --reset           начать без сейва (старый сейв удаляется)\n");
    printf("  --speed X         темп тика, игровых минут в секунду (по умолчанию 1.0)\n");
    printf("  --radar-speed X   множитель времени радара (по умолчанию 1.0)\n");
    printf("  --selftest        автотест полного цикла через SDL-события клавиатуры\n");
    printf("  --shots DIR       папка для снимков BMP в самотесте\n");
    printf("  --benchmark SEC   замер FPS (скрытое окно 720x720)\n");
    printf("  --help            эта справка\n");
    printf("Клавиши (три кнопки):\n");
    printf("  VOL- / VOL+  : Up/Left и Down/Right (в меню — вверх/вниз)\n");
    printf("  BOOT         : Space или Enter (короткое — действие, долгое >=700 мс — назад/сон)\n");
    printf("  Esc          : выход из эмулятора\n");
}

int main(int argc, char **argv)
{
    uint64_t seed = 20261216u;
    (void)setvbuf(stdout, NULL, _IONBF, 0);
    const char *save_path = "wahagotchi_emu.sav";
    int fresh = 0;
    int do_selftest = 0;
    int do_bench = 0;
    double bench_sec = 2.0;
    double speed = -1.0;
    double radar_speed = -1.0;
    const char *shots = "";
    int i;
    Emu e;
#if defined(__ANDROID__)
    char and_save[1024];
    char and_shots[1024];
    char and_flag[1024];
#endif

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
        } else if (strcmp(argv[i], "--radar-speed") == 0 && i + 1 < argc) {
            radar_speed = strtod(argv[++i], NULL);
        } else if (strcmp(argv[i], "--selftest") == 0) {
            do_selftest = 1;
        } else if (strcmp(argv[i], "--shots") == 0 && i + 1 < argc) {
            shots = argv[++i];
        } else if (strcmp(argv[i], "--sound-wav") == 0 && i + 1 < argc) {
            g_sound_wav = argv[++i];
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

#if defined(__ANDROID__)
    {
        const char *dir = SDL_AndroidGetInternalStoragePath();
        FILE *fp;
        if (dir == NULL || dir[0] == '\0') {
            dir = ".";
        }
        snprintf(and_save, sizeof(and_save), "%s/wahagotchi_emu.sav", dir);
        save_path = and_save;
        snprintf(and_shots, sizeof(and_shots), "%s/shots", dir);
        shots = and_shots;
        snprintf(and_flag, sizeof(and_flag), "%s/selftest.flag", dir);
        fp = fopen(and_flag, "rb");
        if (fp != NULL) {
            fclose(fp);
            remove(and_flag);
            do_selftest = 1;
        }
        snprintf(and_flag, sizeof(and_flag), "%s/benchmark.flag", dir);
        fp = fopen(and_flag, "rb");
        if (fp != NULL) {
            fclose(fp);
            remove(and_flag);
            do_bench = 1;
            bench_sec = 3.0;
        }
        WAH_AND_LOG("android start: dir=%s selftest=%d benchmark=%d", dir, do_selftest, do_bench);
        if (and_probe_assets() != 0) {
            WAH_AND_LOG("android: ассеты APK не прочитаны");
        }
    }
#endif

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

#if defined(__ANDROID__)
        win = SDL_CreateWindow("Wahagotchi", 0, 0, EMU_W * EMU_SCALE, EMU_H * EMU_SCALE,
                               SDL_WINDOW_FULLSCREEN);
#else
        win = SDL_CreateWindow("Wahagotchi emu 240x240 x3", SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED, EMU_W * EMU_SCALE, EMU_H * EMU_SCALE,
                               SDL_WINDOW_SHOWN);
#endif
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
        audio_init(&e, "", 1);
        if (speed > 0.0) {
            e.tick_rate = speed;
        }
        if (radar_speed > 0.0) {
            e.radar_speed = radar_speed;
        }
#if defined(__ANDROID__)
        g_and_ren = ren;
        g_and_buttons = 1;
        {
            SDL_RendererInfo ri;
            SDL_memset(&ri, 0, sizeof(ri));
            (void)SDL_GetRendererInfo(ren, &ri);
            WAH_AND_LOG("renderer=%s, logical=240x240, save=%s",
                        ri.name != NULL ? ri.name : "?", save_path);
        }
#endif
        last_wall = wall_ms();
        {
            double next_due = last_wall + 1000.0 / (double)EMU_FPS;
#if defined(__ANDROID__)
            double and_fps_t0 = last_wall;
            int and_fps_frames = 0;
#endif
            while (!quit) {
                double frame_start = wall_ms();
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
                audio_poll(&e);
                emu_render(&e);
                present(&e, ren, tex);
#if defined(__ANDROID__)
                and_fps_frames++;
                if (now - and_fps_t0 >= 5000.0) {
                    WAH_AND_LOG("fps: %.2f over %.1f s (%d frames)",
                                (double)and_fps_frames * 1000.0 / (now - and_fps_t0),
                                (now - and_fps_t0) / 1000.0, and_fps_frames);
                    and_fps_frames = 0;
                    and_fps_t0 = now;
                }
#endif
                pace_frame(&next_due, 1000.0 / (double)EMU_FPS);
                (void)frame_start;
            }
        }
        (void)emu_save(&e);
        audio_finish();
        SDL_DestroyTexture(tex);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
    }
    SDL_Quit();
    return 0;
}
