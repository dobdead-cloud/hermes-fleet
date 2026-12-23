#include "emu.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define EMU_MKDIR(p) _mkdir(p)
#else
#define EMU_MKDIR(p) mkdir(p, 0755)
#endif

/* ---------- помощь (бесплатная, §5) ---------- */

int emu_help_ready(const cgo_game *g, int kind)
{
    return cgo_help_ready(g, kind);
}

int emu_help_apply(cgo_game *g, int kind)
{
    return cgo_help_apply(g, kind);
}

/* ---------- звук ---------- */

#ifdef CGO_EMU_SDL
#include <SDL.h>
static SDL_AudioDeviceID g_audio_dev;
static int g_audio_ok;
int emu_audio_open(Emu *e)
{
    SDL_AudioSpec want, have;

    memset(&want, 0, sizeof(want));
    want.freq = 24000;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = NULL;
    g_audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_audio_dev) {
        g_audio_ok = 0;
        return -1;
    }
    g_audio_ok = 1;
    SDL_PauseAudioDevice(g_audio_dev, 0);
    (void)e;
    return 0;
}
void emu_audio_close(Emu *e)
{
    (void)e;
    if (g_audio_ok && g_audio_dev) {
        SDL_CloseAudioDevice(g_audio_dev);
    }
    g_audio_ok = 0;
    g_audio_dev = 0;
}
void emu_sfx(Emu *e, int idx)
{
    if (!e) return;
    if (e->sfx_hook) { e->sfx_hook(e->sfx_ctx, idx); return; }
    if (!e->sound_on || e->muted || !g_audio_ok || idx < 0 || idx >= 14) return;
    if (!e->assets.blob) return;
    if (e->assets.audio_sizes[idx] == 0) return;
    SDL_ClearQueuedAudio(g_audio_dev);
    SDL_QueueAudio(g_audio_dev, e->assets.blob + e->assets.audio_off[idx],
                   e->assets.audio_sizes[idx]);
}
#else
int emu_audio_open(Emu *e) { (void)e; return -1; }
void emu_audio_close(Emu *e) { (void)e; }
void emu_sfx(Emu *e, int idx) { if (e && e->sfx_hook) e->sfx_hook(e->sfx_ctx, idx); }
#endif

void emu_toast(Emu *e, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->toast, sizeof(e->toast), fmt, ap);
    va_end(ap);
    e->toast_ms = 1800u;
}

/* ---------- сейв ---------- */

int emu_save(Emu *e)
{
    uint8_t buf[CGO_SAVE_BLOB_MAX];
    size_t n;
    FILE *f;

    if (!e || !e->save_path[0]) return -1;
    e->g.prog.soundOn = e->sound_on ? 1u : 0u;
    n = cgo_save_serialize(&e->g, buf, sizeof(buf));
    if (n == 0u) return -1;
    f = fopen(e->save_path, "wb");
    if (!f) return -1;
    if (fwrite(buf, 1, n, f) != n) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

int emu_load(Emu *e)
{
    uint8_t buf[CGO_SAVE_BLOB_MAX];
    FILE *f;
    size_t n;

    if (!e || !e->save_path[0]) return -1;
    f = fopen(e->save_path, "rb");
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    if (n == 0u) return -1;
    if (cgo_save_deserialize(&e->g, buf, n) != 0) return -1;
    cgo_load_fixup(&e->g);
    e->sound_on = e->g.prog.soundOn ? 1 : 0;
    return 0;
}

void emu_init(Emu *e, uint64_t seed, const char *save_path, int reset,
              int assets_ok, const char *assets_path, float speed)
{
    memset(e, 0, sizeof(*e));
    e->seed = seed ? seed : 0x5EED1234u;
    e->speed = speed > 0.0f ? speed : 1.0f;
    e->sound_on = 1;
    e->game = -1;
    e->page = EMU_PAGE_LAIR;
    e->cursor = 0;
    if (assets_ok && assets_path && emu_assets_load(&e->assets, assets_path) != 0) {
        fprintf(stderr, "emu: ассеты не загружены (%s)\n", assets_path);
    }
    if (save_path && save_path[0]) {
        snprintf(e->save_path, sizeof(e->save_path), "%s", save_path);
    }
    if (!reset && e->save_path[0] && emu_load(e) == 0) {
        /* загружено */
    } else {
        cgo_init(&e->g, e->seed);
    }
    e->epoch_sec = e->g.prog.lastUpdateEpoch;
    e->epoch_frac_ms = 0u;
    e->screen = cgo_alive(&e->g) ? EMU_SCR_CAROUSEL : EMU_SCR_DEATH;
    if (e->screen == EMU_SCR_DEATH) {
        /* Зал славы */
    }
    if (e->g.emergency && cgo_alive(&e->g)) {
        e->screen = EMU_SCR_CAROUSEL;
    }
    if (e->sound_on != (e->g.prog.soundOn ? 1 : 0)) {
        e->sound_on = e->g.prog.soundOn ? 1 : 0;
    }
}

/* ---------- переходы ---------- */

static void reset_session(Emu *e)
{
    memset(&e->sess, 0, sizeof(e->sess));
    e->sess.loot_item = -1;
}

static void start_emergency(Emu *e)
{
    int rc;

    reset_session(e);
    e->rank_before = cgo_hero_rank(&e->g);
    rc = cgo_session_start(&e->sess, &e->g, CGO_SESSION_EMERGENCY);
    if (rc != CGO_START_OK) {
        emu_toast(e, "НЕТ ЭКСТРЕННОГО");
        return;
    }
    e->game = CGO_SESSION_EMERGENCY;
    e->screen = EMU_SCR_GAME;
    e->game_ms = 0u;
    e->result_new_rank = 0;
    e->result_dead = 0;
    emu_sfx(e, 10);
}

static int start_game(Emu *e, int gi)
{
    int rc;

    reset_session(e);
    e->rank_before = cgo_hero_rank(&e->g);
    rc = cgo_session_start(&e->sess, &e->g, gi);
    if (rc != CGO_START_OK) {
        const char *msg = "НЕДОСТУПНО";
        if (rc == CGO_START_LOCKED) msg = cgi_content_get()->texts[CGI_TXT_STATUS_LOCKED_RANK].text;
        else if (rc == CGO_START_NO_CHAOS) msg = cgi_content_get()->texts[CGI_TXT_STATUS_NO_CHAOS].text;
        else if (rc == CGO_START_FORGE_CLOSED) msg = cgi_content_get()->texts[CGI_TXT_STATUS_FORGE_CLOSED].text;
        else if (rc == CGO_START_DEAD) msg = "ГЕРОЙ МЁРТВ";
        emu_toast(e, "%s", msg);
        return rc;
    }
    e->game = gi;
    e->screen = EMU_SCR_GAME;
    e->game_ms = 0u;
    e->result_new_rank = 0;
    e->result_dead = 0;
    e->offering_ms = 0u;
    emu_sfx(e, 3);
    emu_save(e);
    return 0;
}

static void session_done(Emu *e)
{
    int nr = cgo_hero_rank(&e->g);

    e->result_new_rank = (nr > e->rank_before) ? 1 : 0;
    e->new_rank = nr;
    e->result_dead = (e->sess.died || !cgo_alive(&e->g)) ? 1 : 0;
    e->screen = EMU_SCR_RESULT;
    e->result_ms = 0;
    if (e->sess.won) emu_sfx(e, 6);
    else emu_sfx(e, 0);
    emu_save(e);
}

static void leave_result(Emu *e)
{
    if (e->result_dead) {
        e->screen = EMU_SCR_DEATH;
    } else if (e->result_new_rank) {
        e->screen = EMU_SCR_NEW_RANK;
        e->newrank_ms = 0;
        emu_sfx(e, 9);
    } else {
        e->screen = EMU_SCR_CAROUSEL;
        e->page = EMU_PAGE_LAIR;
        e->list_mode = 0;
        e->hall_mode = 0;
    }
}

static void open_prayer(Emu *e)
{
    e->screen = EMU_SCR_PRAYER;
    e->prayer_ms = 0u;
    e->b_consumed = 1;
    e->btn_held[EMU_BTN_B] = 0;
    e->btn_hold_ms[EMU_BTN_B] = 0u;
    e->long_fired = 1;
    emu_sfx(e, 4);
}

static void do_reset_game(Emu *e)
{
    e->seed = e->seed * 6364136223846793005ULL + 1442695040888963407ULL;
    cgo_init(&e->g, e->seed);
    reset_session(e);
    e->screen = EMU_SCR_CAROUSEL;
    e->page = EMU_PAGE_LAIR;
    e->cursor = 0;
    e->list_mode = 0;
    e->hall_mode = 0;
    e->long_fired = 1;
    e->b_consumed = 1;
    e->btn_held[EMU_BTN_B] = 0;
    e->btn_hold_ms[EMU_BTN_B] = 0u;
    e->epoch_sec = e->g.prog.lastUpdateEpoch;
    e->epoch_frac_ms = 0u;
    e->game = -1;
    e->result_new_rank = 0;
    e->result_dead = 0;
    emu_toast(e, "НОВАЯ ПАРТИЯ");
    emu_sfx(e, 3);
    emu_save(e);
}

static void switch_page(Emu *e, int dir)
{
    e->page = (e->page + dir + EMU_PAGE_COUNT) % EMU_PAGE_COUNT;
    e->cursor = 0;
    e->list_mode = 0;
    e->hall_mode = 0;
    e->long_fired = 0;
}

/* ---------- ввод ---------- */

void emu_press(Emu *e, int btn)
{
    if (!e || btn < 0 || btn > 2 || e->btn_held[btn]) return;
    e->btn_held[btn] = 1;
    e->btn_hold_ms[btn] = 0u;
    e->long_fired = 0;
    e->deferred[btn] = 0;

    if (e->screen == EMU_SCR_SLEEP) {
        e->screen = EMU_SCR_CAROUSEL;
        e->page = EMU_PAGE_LAIR;
        return;
    }
    if (e->screen == EMU_SCR_ASC_SCENE) {
        if (btn == EMU_BTN_B && e->asc_ms > 800u) {
            e->screen = EMU_SCR_CAROUSEL;
            e->page = EMU_PAGE_LAIR;
            e->list_mode = 0;
            emu_save(e);
        }
        return;
    }
    if (e->screen == EMU_SCR_DEATH) {
        if (btn == EMU_BTN_B) {
            cgo_new_hero(&e->g);
            reset_session(e);
            e->game = -1;
            e->screen = EMU_SCR_CAROUSEL;
            e->page = EMU_PAGE_LAIR;
            e->list_mode = 0;
            e->cursor = 0;
            emu_toast(e, "НОВЫЙ ОТСТУПНИК");
            emu_sfx(e, 3);
            emu_save(e);
        }
        return;
    }
    if (e->screen == EMU_SCR_NEW_RANK) {
        if (btn == EMU_BTN_B) {
            e->screen = EMU_SCR_CAROUSEL;
            e->page = EMU_PAGE_LAIR;
            e->list_mode = 0;
        }
        return;
    }
    if (e->screen == EMU_SCR_RESULT) {
        if (btn == EMU_BTN_B) {
            leave_result(e);
        }
        return;
    }
    if (e->screen == EMU_SCR_PRAYER) {
        if (e->g.ritual.active) {
            if (e->g.ritual.stage == 2u) {
                int rc = cgo_ascend_input(&e->g, (uint8_t)btn);
                if (rc == CGO_ASC_INPUT_SUCCESS) {
                    e->screen = EMU_SCR_ASC_SCENE;
                    e->asc_ms = 0u;
                    e->list_mode = 0;
                    emu_sfx(e, 9);
                    emu_save(e);
                } else if (rc == CGO_ASC_INPUT_WRONG || rc == CGO_ASC_INPUT_ROLL_FAIL) {
                    emu_toast(e, "ОБРЯД ПРОВАЛЕН");
                    emu_sfx(e, 0);
                }
            }
            return;
        }
        if (btn == EMU_BTN_B) {
            e->b_consumed = 0;
            e->btn_hold_ms[EMU_BTN_B] = 0u;
        }
        return;
    }
    if (e->screen == EMU_SCR_GAME) {
        if (e->sess.active) {
            (void)cgo_session_input(&e->sess, &e->g, (uint8_t)btn, 1u);
            if (e->sess.finished) {
                session_done(e);
            }
        }
        return;
    }
    if (e->screen != EMU_SCR_CAROUSEL) return;

    /* Логово: A/C и B откладываются до отпускания (долгое B / A+C помощь) */
    if (e->page == EMU_PAGE_LAIR && !e->list_mode) {
        if (btn == EMU_BTN_A || btn == EMU_BTN_C) {
            e->deferred[btn] = 1;
            if (e->btn_held[EMU_BTN_A] && e->btn_held[EMU_BTN_C]) {
                e->help_chord = 1;
                if (emu_help_apply(&e->g, 0) == 0) {
                    emu_toast(e, "ПОДНОШЕНИЕ ДО 20 ХАОСА");
                    emu_sfx(e, 4);
                } else if (emu_help_apply(&e->g, 1) == 0) {
                    emu_toast(e, "ОТДЫХ ДО 25 ЖИЗНИ");
                    emu_sfx(e, 6);
                } else {
                    emu_toast(e, "ПОМОЩЬ НЕДОСТУПНА");
                }
            }
            return;
        }
        if (btn == EMU_BTN_B) {
            e->deferred[btn] = 1;
            return;   /* короткое/долгое B решается в update/release */
        }
    }

    switch (e->page) {
    case EMU_PAGE_LAIR:
        break;
    case EMU_PAGE_GAMES:
        if (btn == EMU_BTN_B) {
            if (!e->list_mode) e->list_mode = 1;
            else start_game(e, e->cursor);
        } else if (e->list_mode) {
            if (btn == EMU_BTN_A) e->cursor = (e->cursor + 5) % 6;
            if (btn == EMU_BTN_C) e->cursor = (e->cursor + 1) % 6;
        } else {
            switch_page(e, btn == EMU_BTN_A ? -1 : 1);
        }
        break;
    case EMU_PAGE_ITEMS:
        if (btn == EMU_BTN_B) {
            if (!e->list_mode) e->list_mode = 1;
            else {
                int rc = cgo_use_item(&e->g, e->cursor);
                if (rc == CGO_USE_OK) {
                    e->offering_ms = 1500u;
                    e->offering_item = e->cursor;
                    emu_sfx(e, 4);
                    emu_save(e);
                } else if (rc == CGO_USE_NO_STOCK) {
                    emu_toast(e, "НЕТ В ЗАПАСЕ");
                    emu_sfx(e, 7);
                } else if (rc == CGO_USE_DISABLED) {
                    emu_toast(e, "УЖЕ ПОЛНО");
                } else if (rc == CGO_USE_UNUSABLE) {
                    emu_toast(e, "ТОЛЬКО ДЛЯ ОБРЯДА");
                } else {
                    emu_toast(e, "НЕЛЬЗЯ");
                }
            }
        } else if (e->list_mode) {
            if (btn == EMU_BTN_A) e->cursor = (e->cursor + 5) % 6;
            if (btn == EMU_BTN_C) e->cursor = (e->cursor + 1) % 6;
        } else {
            switch_page(e, btn == EMU_BTN_A ? -1 : 1);
        }
        break;
    case EMU_PAGE_PATH:
        if (btn == EMU_BTN_B) {
            if (!e->list_mode) e->list_mode = 1;
            else {
                int rc = cgo_path_choose(&e->g, e->cursor + 1);
                if (rc == 0) {
                    emu_toast(e, "ПУТЬ ВЫБРАН");
                    emu_sfx(e, 6);
                    emu_save(e);
                } else if (rc == CGO_PATH_ERR_XP) emu_toast(e, "ДОСТУПНО С РАПТОРА");
                else if (rc == CGO_PATH_ERR_LOCKED) emu_toast(e, "ПУТЬ НЕ ОТКРЫТ");
                else if (rc == CGO_PATH_ERR_SAME) emu_toast(e, "УЖЕ АКТИВЕН");
                else if (rc == CGO_PATH_ERR_COOLDOWN) emu_toast(e, "СМЕНА НЕДОСТУПНА");
                else if (rc == CGO_PATH_ERR_NO_SOUL) emu_toast(e, "НУЖНО 5 ДУШ");
                else emu_toast(e, "НЕЛЬЗЯ");
            }
        } else if (e->list_mode) {
            if (btn == EMU_BTN_A) e->cursor = (e->cursor + 4) % 5;
            if (btn == EMU_BTN_C) e->cursor = (e->cursor + 1) % 5;
        } else {
            switch_page(e, btn == EMU_BTN_A ? -1 : 1);
        }
        break;
    case EMU_PAGE_CHRONICLE:
        if (btn == EMU_BTN_B) {
            e->hall_mode = !e->hall_mode;
        } else if (!e->hall_mode) {
            switch_page(e, btn == EMU_BTN_A ? -1 : 1);
        }
        break;
    case EMU_PAGE_SETTINGS:
        if (btn == EMU_BTN_B) {
            if (!e->list_mode) {
                e->list_mode = 1;
            } else {
                switch (e->cursor) {
                case 0:
                    e->sound_on = !e->sound_on;
                    e->g.prog.soundOn = e->sound_on ? 1u : 0u;
                    emu_toast(e, e->sound_on ? "ЗВУК ВКЛ" : "ЗВУК ВЫКЛ");
                    break;
                case 1:
                    if (e->g.prog.brightness < 100) e->g.prog.brightness = 128;
                    else if (e->g.prog.brightness < 160) e->g.prog.brightness = 200;
                    else e->g.prog.brightness = 64;
                    break;
                case 2:
                    e->g.prog.timeScale = (e->g.prog.timeScale == 60u) ? 1u : 60u;
                    emu_toast(e, e->g.prog.timeScale == 60u ? "ВРЕМЯ 60x" : "ВРЕМЯ 1x");
                    break;
                case 3:
                    e->screen = EMU_SCR_SLEEP;
                    e->asleep = 1;
                    break;
                case 4:
                    /* сброс — удержание B 2 с */
                    break;
                default: break;
                }
            }
        } else if (e->list_mode) {
            if (btn == EMU_BTN_A) e->cursor = (e->cursor + 4) % 5;
            if (btn == EMU_BTN_C) e->cursor = (e->cursor + 1) % 5;
        } else {
            switch_page(e, btn == EMU_BTN_A ? -1 : 1);
        }
        break;
    default: break;
    }
}

void emu_release(Emu *e, int btn)
{
    if (!e || btn < 0 || btn > 2) return;
    if (e->screen == EMU_SCR_CAROUSEL && e->page == EMU_PAGE_LAIR &&
        !e->list_mode && e->deferred[btn]) {
        if (btn == EMU_BTN_A || btn == EMU_BTN_C) {
            if (e->help_chord) {
                if (!e->btn_held[EMU_BTN_A] && !e->btn_held[EMU_BTN_C]) e->help_chord = 0;
            } else if (!(e->btn_held[EMU_BTN_A] && e->btn_held[EMU_BTN_C])) {
                /* одиночное нажатие A/C на Логове — листать после отпускания */
                if (e->btn_held[btn]) {
                    switch_page(e, btn == EMU_BTN_A ? -1 : 1);
                    e->btn_held[btn] = 0;
                    e->btn_hold_ms[btn] = 0u;
                }
            }
        } else if (btn == EMU_BTN_B) {
            if (!e->b_consumed && !e->long_fired) {
                e->page = EMU_PAGE_GAMES;
                e->cursor = 0;
                e->list_mode = 0;
            }
            e->b_consumed = 0;
        }
    } else if (e->screen == EMU_SCR_PRAYER && btn == EMU_BTN_B) {
        if (!e->g.ritual.active && !e->b_consumed) {
            e->screen = EMU_SCR_CAROUSEL;
            e->page = EMU_PAGE_LAIR;
            e->list_mode = 0;
        }
        e->b_consumed = 0;
    }
    e->btn_held[btn] = 0;
    e->btn_hold_ms[btn] = 0u;
    e->deferred[btn] = 0;
    if (e->help_chord && !e->btn_held[EMU_BTN_A] && !e->btn_held[EMU_BTN_C]) {
        e->help_chord = 0;
    }
}

/* ---------- обновление ---------- */

static void sync_death(Emu *e)
{
    if (!cgo_alive(&e->g)) {
        if (e->screen == EMU_SCR_GAME) {
            e->sess.active = 0;
            e->sess.finished = 1;
            e->game = -1;
        }
        if (e->screen != EMU_SCR_DEATH && e->screen != EMU_SCR_RESULT) {
            e->screen = EMU_SCR_DEATH;
            e->list_mode = 0;
            emu_save(e);
        }
    }
}

void emu_update(Emu *e, uint32_t dt_ms)
{
    int i;
    uint32_t dts;

    if (!e) return;
    if (dt_ms > 250u) dt_ms = 250u;
    dts = (uint32_t)(dt_ms * (e->speed > 0.0f ? e->speed : 1.0f) + 0.5f);
    e->anim_ms += dt_ms;
    if (!cgo_alive(&e->g)) {
        sync_death(e);
    }

    if (e->toast_ms > dt_ms) e->toast_ms -= dt_ms;
    else e->toast_ms = 0u;
    if (e->offering_ms > dt_ms) e->offering_ms -= dt_ms;
    else e->offering_ms = 0u;

    /* удержания кнопок */
    for (i = 0; i < 3; i++) {
        if (e->btn_held[i]) {
            if (e->btn_hold_ms[i] < 100000u) e->btn_hold_ms[i] += dt_ms;
        }
    }

    if (e->screen == EMU_SCR_SLEEP) {
        return;
    }

    /* A+C удержание в игре — отмена */
    if (e->screen == EMU_SCR_GAME) {
        if (e->btn_held[EMU_BTN_A] && e->btn_held[EMU_BTN_C]) {
            e->cancel_hold_ms += (int)dt_ms;
            if (e->cancel_hold_ms >= 1000) {
                e->cancel_hold_ms = 0;
                if (e->game == CGO_SESSION_EMERGENCY) {
                    cgo_session_cancel(&e->sess, &e->g);
                    session_done(e);
                } else {
                    cgo_session_cancel(&e->sess, &e->g);
                    e->sess.finished = 1u;
                    e->screen = EMU_SCR_CAROUSEL;
                    e->page = EMU_PAGE_GAMES;
                    e->list_mode = 0;
                    emu_toast(e, "ОТМЕНЕНО");
                    emu_save(e);
                }
            }
        } else {
            e->cancel_hold_ms = 0;
        }
    }

    /* долгое B */
    if (e->screen == EMU_SCR_CAROUSEL && e->btn_held[EMU_BTN_B]) {
        uint32_t hold = e->btn_hold_ms[EMU_BTN_B];
        if (e->page == EMU_PAGE_SETTINGS && e->list_mode && e->cursor == 4) {
            if (hold >= 2000u && !e->reset_fired) {
                e->reset_fired = 1;
                do_reset_game(e);
                return;
            }
        } else if (hold >= 1000u && !e->long_fired) {
            e->long_fired = 1;
            if (e->list_mode) {
                e->list_mode = 0;
            } else if (e->page == EMU_PAGE_LAIR) {
                open_prayer(e);
                return;
            } else if (e->page == EMU_PAGE_CHRONICLE && e->hall_mode) {
                e->hall_mode = 0;
            } else {
                e->page = EMU_PAGE_LAIR;
                e->cursor = 0;
                e->hall_mode = 0;
            }
        }
    } else if (!e->btn_held[EMU_BTN_B]) {
        e->reset_fired = 0;
    }

    /* молитва / обряд Вознесения */
    if (e->screen == EMU_SCR_PRAYER) {
        int was_active = e->g.ritual.active ? 1 : 0;
        e->prayer_ms += dt_ms;
        if (e->g.ritual.active) {
            cgo_ascend_tick(&e->g, dt_ms);
            if (was_active && !e->g.ritual.active && !e->g.hero.ascended) {
                emu_toast(e, "ОБРЯД ПРОВАЛЕН");
                emu_sfx(e, 0);
                emu_save(e);
            }
        } else if (e->btn_held[EMU_BTN_B] && cgo_ascend_ready(&e->g) &&
                   e->btn_hold_ms[EMU_BTN_B] >= 3000u && !e->b_consumed) {
            int rc = cgo_ascend_start(&e->g);
            if (rc == CGO_ASC_START_OK) {
                e->b_consumed = 1;
                emu_sfx(e, 4);
            }
        }
    }

    /* игры */
    if (e->screen == EMU_SCR_GAME) {
        e->game_ms += dt_ms;
        if (e->sess.active) {
            cgo_session_step(&e->sess, &e->g, dt_ms);
            if (e->sess.finished) {
                session_done(e);
            }
        }
    }
    if (e->screen == EMU_SCR_RESULT) {
        e->result_ms += (int)dt_ms;
    }
    if (e->screen == EMU_SCR_NEW_RANK) {
        e->newrank_ms += (int)dt_ms;
        if (e->newrank_ms >= 2500) {
            e->screen = EMU_SCR_CAROUSEL;
            e->page = EMU_PAGE_LAIR;
            e->list_mode = 0;
        }
    }
    if (e->screen == EMU_SCR_ASC_SCENE) {
        e->asc_ms += dt_ms;
    }

    /* игровое время (кроме сна) */
    if (cgo_alive(&e->g)) {
        uint32_t add = dts + e->epoch_frac_ms;
        uint32_t secs = add / 1000u;
        e->epoch_frac_ms = add % 1000u;
        if (secs > 0u) {
            cgo_tick_result tr;
            e->epoch_sec += secs;
            cgo_advance(&e->g, e->epoch_sec, 0, &tr);
            if (tr.died) {
                sync_death(e);
            }
        }
        if (!cgo_alive(&e->g)) {
            sync_death(e);
        } else if (e->g.emergency && e->screen == EMU_SCR_CAROUSEL) {
            start_emergency(e);
        }
    }

    /* автосейв */
    if (e->save_path[0]) {
        e->save_timer_ms += (int)dt_ms;
        if (e->save_timer_ms >= 5000) {
            e->save_timer_ms = 0;
            emu_save(e);
        }
    }
}

/* ---------- скриншоты BMP ---------- */

static void save_bmp(const char *path, const uint16_t *fb)
{
    FILE *f = fopen(path, "wb");
    uint8_t hdr[54];
    int y, x;
    int row = (EMU_W * 3 + 3) & ~3;
    uint32_t filesize = (uint32_t)(54 + row * EMU_H);
    uint8_t line[EMU_W * 3 + 4];

    if (!f) return;
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (uint8_t)(filesize); hdr[3] = (uint8_t)(filesize >> 8);
    hdr[4] = (uint8_t)(filesize >> 16); hdr[5] = (uint8_t)(filesize >> 24);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = EMU_W; hdr[20] = 0;
    hdr[22] = EMU_H; hdr[24] = 0;
    hdr[26] = 1;
    hdr[28] = 24;
    hdr[34] = (uint8_t)(row * EMU_H); hdr[35] = (uint8_t)((row * EMU_H) >> 8);
    hdr[36] = (uint8_t)((row * EMU_H) >> 16); hdr[37] = (uint8_t)((row * EMU_H) >> 24);
    fwrite(hdr, 1, 54, f);
    for (y = EMU_H - 1; y >= 0; y--) {
        memset(line, 0, sizeof(line));
        for (x = 0; x < EMU_W; x++) {
            uint16_t p = fb[y * EMU_W + x];
            uint8_t r = (uint8_t)(((p >> 11) & 31) * 255 / 31);
            uint8_t g = (uint8_t)(((p >> 5) & 63) * 255 / 63);
            uint8_t b = (uint8_t)((p & 31) * 255 / 31);
            line[3 * x] = b; line[3 * x + 1] = g; line[3 * x + 2] = r;
        }
        fwrite(line, 1, (size_t)row, f);
    }
    fclose(f);
}

/* ---------- самотест ---------- */

#define SCHECK(cond) do { \
    e->checks++; \
    if (!(cond)) { e->fails++; printf("SELFTEST FAIL %d: %s\n", __LINE__, #cond); } \
} while (0)

static void sf_tap(Emu *e, int btn)
{
    emu_press(e, btn);
    emu_update(e, 16u);
    emu_release(e, btn);
    emu_update(e, 16u);
}

static void sf_fresh(Emu *e, uint64_t seed)
{
    int i;
    cgo_init(&e->g, seed);
    reset_session(e);
    e->screen = EMU_SCR_CAROUSEL;
    e->page = EMU_PAGE_LAIR;
    e->cursor = 0;
    e->list_mode = 0;
    e->hall_mode = 0;
    e->game = -1;
    e->result_new_rank = 0;
    e->result_dead = 0;
    e->new_rank = 0;
    e->game_ms = 0;
    e->newrank_ms = 0;
    e->asc_ms = 0;
    e->prayer_ms = 0;
    e->offering_ms = 0;
    e->anim_ms = 0;
    e->toast_ms = 0;
    e->toast[0] = 0;
    e->asleep = 0;
    e->help_chord = 0;
    e->deferred[0] = e->deferred[1] = e->deferred[2] = 0;
    e->long_fired = 0;
    e->b_consumed = 0;
    e->reset_fired = 0;
    e->cancel_hold_ms = 0;
    e->epoch_sec = 0;
    e->epoch_frac_ms = 0;
    for (i = 0; i < 3; i++) {
        e->btn_held[i] = 0;
        e->btn_hold_ms[i] = 0;
    }
}

static void sf_shot(Emu *e, const char *dir, const char *name, uint16_t *fb)
{
    char path[300];
    if (!dir || !dir[0]) return;
    emu_render(e, fb);
    snprintf(path, sizeof(path), "%s/%s.bmp", dir, name);
    save_bmp(path, fb);
}

static void sf_duel_perfect(Emu *e)
{
    int r;
    for (r = 0; r < 10 && !e->sess.finished; r++) {
        cgo_duel *d = &e->sess.duel;
        uint8_t b;
        if (d->phase == 0u && d->roundMs < 1400u) cgo_session_step(&e->sess, &e->g, 1400u - d->roundMs);
        if (e->sess.finished) break;
        if (d->phase == 1u) {
            b = d->dir ? (uint8_t)CGO_BTN_C : (uint8_t)CGO_BTN_A;
            cgo_session_input(&e->sess, &e->g, b, 1u);
            cgo_session_step(&e->sess, &e->g, 100u);
            cgo_session_input(&e->sess, &e->g, (uint8_t)CGO_BTN_B, 1u);
        }
        if (!e->sess.finished && !d->done) {
            uint32_t rem = 3000u - d->roundMs;
            if (rem) cgo_session_step(&e->sess, &e->g, rem);
        }
    }
    cgo_session_step(&e->sess, &e->g, 1u);
    session_done(e);
}

static void sf_invasion_perfect(Emu *e)
{
    int k;
    for (k = 0; k < 22 && !e->sess.finished; k++) {
        cgo_invasion *v = &e->sess.invasion;
        uint32_t wt = v->prepMs + (uint32_t)k * v->periodMs + v->landMs + 200u;
        uint8_t btn;
        if (v->elapsedMs < wt) cgo_session_step(&e->sess, &e->g, wt - v->elapsedMs);
        if (e->sess.finished) break;
        if (v->turn != (uint8_t)k || v->outcome[k] != 0) continue;
        btn = v->lane[k] == 0 ? (uint8_t)CGO_BTN_A :
              v->lane[k] == 1 ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
        cgo_session_input(&e->sess, &e->g, btn, 1u);
    }
    if (!e->sess.finished) cgo_session_step(&e->sess, &e->g, 3000u);
    if (!e->sess.finished) cgo_session_step(&e->sess, &e->g, 3000u);
    session_done(e);
}

static void sf_ritual_perfect(Emu *e)
{
    while (!e->sess.finished) {
        cgo_ritual *r = &e->sess.ritual;
        if (r->phase == 0u) {
            uint32_t total = (uint32_t)r->chainLen * r->showMs;
            uint32_t d = total - r->showElapsed;
            if (d > 0u) cgo_session_step(&e->sess, &e->g, d);
            continue;
        }
        while (!e->sess.finished && r->phase == 1u) {
            cgo_session_input(&e->sess, &e->g, r->signs[r->chain][r->pos], 1u);
            if (r->phase == 0u) break;
        }
    }
    session_done(e);
}

static void sf_forge_perfect(Emu *e)
{
    int guard;
    for (guard = 0; guard < 5000 && !e->sess.finished; guard++) {
        cgo_forge *f = &e->sess.forge;
        if (f->running >= 1u && f->pos >= (double)f->zoneStart &&
            f->pos <= (double)(f->zoneStart + f->zoneWidth)) {
            cgo_session_input(&e->sess, &e->g, (uint8_t)CGO_BTN_B, 1u);
            if (e->sess.finished) break;
        }
        cgo_session_step(&e->sess, &e->g, 10u);
    }
    session_done(e);
}

static void sf_arena_perfect(Emu *e)
{
    int r;
    for (r = 0; r < 15 && !e->sess.finished; r++) {
        cgo_arena *a = &e->sess.arena;
        uint8_t btn;
        uint32_t t = a->respFrom + 100u;
        if (t >= a->respTo) t = a->respFrom;
        if (t > a->exchangeMs) cgo_session_step(&e->sess, &e->g, t - a->exchangeMs);
        btn = a->sig == CGO_ARENA_SIG_SWING ? (uint8_t)CGO_BTN_A :
              a->sig == CGO_ARENA_SIG_THRUST ? (uint8_t)CGO_BTN_A :
              (uint8_t)CGO_BTN_C;
        cgo_session_input(&e->sess, &e->g, btn, 1u);
        if (!e->sess.finished && a->exchangeMs < a->exchangeSpanMs) {
            cgo_session_step(&e->sess, &e->g, a->exchangeSpanMs - a->exchangeMs);
        }
    }
    cgo_session_step(&e->sess, &e->g, 1u);
    session_done(e);
}

static void sf_control_perfect(Emu *e)
{
    int i;
    cgo_session_input(&e->sess, &e->g, (uint8_t)CGO_BTN_B, 1u);
    for (i = 0; i < 260 && !e->sess.finished; i++) {
        cgo_session_step(&e->sess, &e->g, 100u);
    }
    session_done(e);
}

int emu_selftest(Emu *e, const char *shots_dir)
{
    uint16_t *fb = (uint16_t *)malloc(sizeof(uint16_t) * EMU_W * EMU_H);
    char path[300];
    int i, rank;
    uint32_t before;

    if (!fb) return 1;
    e->save_path[0] = 0;
    e->muted = 1;
    if (shots_dir && shots_dir[0]) EMU_MKDIR(shots_dir);

    /* 0. Ассеты: путь через память (mmap на железе) даёт то же, что файл */
    {
        EmuAssets mem;
        SCHECK(emu_assets_load_mem(&mem, e->assets.blob, e->assets.len) == 0);
        SCHECK(mem.len == e->assets.len && mem.gfx_off == e->assets.gfx_off);
        SCHECK(mem.gfx_sz == e->assets.gfx_sz && mem.owned == 0);
        emu_assets_free(&mem);
        SCHECK(mem.blob == NULL);
    }

    /* 1. Логово и все 6 страниц */
    sf_fresh(e, 4242u);
    emu_render(e, fb);
    {
        int nonzero = 0;
        for (i = 0; i < EMU_W * EMU_H; i += 97) if (fb[i] != 0) nonzero++;
        SCHECK(nonzero > 10);
    }
    sf_shot(e, shots_dir, "01_lair", fb);
    sf_tap(e, EMU_BTN_C);                 /* 2/6 ИСПЫТАНИЯ */
    SCHECK(e->page == EMU_PAGE_GAMES);
    sf_shot(e, shots_dir, "02_games", fb);
    sf_tap(e, EMU_BTN_C);                 /* 3/6 ПОДНОШЕНИЯ */
    SCHECK(e->page == EMU_PAGE_ITEMS);
    sf_shot(e, shots_dir, "03_items", fb);
    sf_tap(e, EMU_BTN_C);                 /* 4/6 ПУТЬ */
    SCHECK(e->page == EMU_PAGE_PATH);
    sf_shot(e, shots_dir, "04_path", fb);
    sf_tap(e, EMU_BTN_C);                 /* 5/6 ХРОНИКА */
    SCHECK(e->page == EMU_PAGE_CHRONICLE);
    sf_shot(e, shots_dir, "05_chronicle", fb);
    sf_tap(e, EMU_BTN_C);                 /* 6/6 КОГИТАТОР */
    SCHECK(e->page == EMU_PAGE_SETTINGS);
    sf_shot(e, shots_dir, "06_cogitator", fb);
    sf_tap(e, EMU_BTN_C);                 /* назад в Логово */
    SCHECK(e->page == EMU_PAGE_LAIR);
    sf_tap(e, EMU_BTN_A);                 /* с Логова назад (циклически) */
    SCHECK(e->page == EMU_PAGE_SETTINGS);

    /* 2. Подношение ресурса */
    sf_fresh(e, 4242u);
    sf_tap(e, EMU_BTN_C); sf_tap(e, EMU_BTN_C);   /* ПОДНОШЕНИЯ */
    sf_tap(e, EMU_BTN_B); SCHECK(e->list_mode == 1);
    before = e->g.hero.stock[CGI_ITEM_ENERGY];
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->g.hero.stock[CGI_ITEM_ENERGY] == before - 1);
    SCHECK(e->g.hero.chaos == 65);
    SCHECK(e->offering_ms > 0);

    /* 3. Путь (Кровь) через UI */
    sf_fresh(e, 4242u);
    e->g.hero.xp = 500;
    e->g.hero.winsByGame[CGI_GAME_DUEL] = 5;
    e->g.hero.winsByGame[CGI_GAME_ARENA] = 5;
    sf_tap(e, EMU_BTN_C); sf_tap(e, EMU_BTN_C); sf_tap(e, EMU_BTN_C);
    SCHECK(e->page == EMU_PAGE_PATH);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->list_mode == 1);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->g.hero.path == CGI_PATH_BLOOD);

    /* 4. Когитатор */
    sf_fresh(e, 4242u);
    for (i = 0; i < 5; i++) sf_tap(e, EMU_BTN_C);
    SCHECK(e->page == EMU_PAGE_SETTINGS);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->list_mode == 1);
    sf_tap(e, EMU_BTN_B);                  /* звук */
    SCHECK(e->sound_on == 0);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->sound_on == 1);
    sf_tap(e, EMU_BTN_C); sf_tap(e, EMU_BTN_C);   /* ВРЕМЯ */
    SCHECK(e->cursor == 2);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->g.prog.timeScale == 60);
    sf_tap(e, EMU_BTN_C);                  /* СОН */
    SCHECK(e->cursor == 3);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_SLEEP);
    sf_tap(e, EMU_BTN_A);
    SCHECK(e->screen == EMU_SCR_CAROUSEL);

    /* 5. Игра через UI: Дуэль идеальная */
    sf_fresh(e, 4242u);
    sf_tap(e, EMU_BTN_B);                  /* с Логова в ИСПЫТАНИЯ */
    SCHECK(e->page == EMU_PAGE_GAMES);
    sf_tap(e, EMU_BTN_B);                  /* курсор */
    sf_tap(e, EMU_BTN_B);                  /* старт Дуэли */
    SCHECK(e->screen == EMU_SCR_GAME && e->game == CGI_GAME_DUEL);
    SCHECK(e->g.hero.chaos == 53);
    sf_shot(e, shots_dir, "07_game_duel", fb);
    sf_duel_perfect(e);
    SCHECK(e->screen == EMU_SCR_RESULT);
    SCHECK(e->sess.won == 1 && e->sess.perfect == 1);
    sf_shot(e, shots_dir, "08_result_duel", fb);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_CAROUSEL && e->page == EMU_PAGE_LAIR);

    /* 5b. Новый ранг (переход XP 180 → 210) */
    sf_fresh(e, 4242u);
    e->g.hero.xp = 180;
    SCHECK(start_game(e, CGI_GAME_DUEL) == 0);
    sf_duel_perfect(e);
    SCHECK(e->screen == EMU_SCR_RESULT);
    SCHECK(e->result_new_rank == 1 && e->new_rank == CGI_RANK_LEGIONARY);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_NEW_RANK);
    sf_shot(e, shots_dir, "17_new_rank", fb);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_CAROUSEL && e->page == EMU_PAGE_LAIR);
    SCHECK(cgo_hero_rank(&e->g) == CGI_RANK_LEGIONARY);

    /* 5c. Сброс партии удержанием B 2 с в Когитаторе */
    sf_fresh(e, 4242u);
    for (i = 0; i < 5; i++) sf_tap(e, EMU_BTN_C);
    sf_tap(e, EMU_BTN_B);
    for (i = 0; i < 4; i++) sf_tap(e, EMU_BTN_C);
    SCHECK(e->page == EMU_PAGE_SETTINGS && e->list_mode && e->cursor == 4);
    emu_press(e, EMU_BTN_B);
    for (i = 0; i < 23; i++) emu_update(e, 100u);
    SCHECK(e->page == EMU_PAGE_LAIR && e->screen == EMU_SCR_CAROUSEL && !e->list_mode && cgo_alive(&e->g));
    emu_release(e, EMU_BTN_B);

    /* 6. Остальные игры ядра + результат */
    sf_fresh(e, 4242u);
    SCHECK(start_game(e, CGI_GAME_INVASION) == CGO_START_LOCKED);
    sf_fresh(e, 4242u);
    e->g.hero.xp = 200;                   /* Легионер */
    e->g.hero.xp = 200;
    SCHECK(start_game(e, CGI_GAME_INVASION) == 0);
    sf_invasion_perfect(e);
    SCHECK(e->sess.won && e->sess.perfect);
    SCHECK(e->result_new_rank == 0);      /* 200+40=240: ранг 1→1 */
    sf_shot(e, shots_dir, "09_result_invasion", fb);
    sf_tap(e, EMU_BTN_B);

    sf_fresh(e, 4242u);
    SCHECK(start_game(e, CGI_GAME_RITUAL) == 0);
    sf_ritual_perfect(e);
    SCHECK(e->sess.won);
    sf_tap(e, EMU_BTN_B);

    sf_fresh(e, 4242u);
    SCHECK(start_game(e, CGI_GAME_FORGE) == 0);
    sf_forge_perfect(e);
    SCHECK(e->sess.won);
    SCHECK(e->g.hero.shield == 95);
    sf_tap(e, EMU_BTN_B);

    sf_fresh(e, 4242u);
    e->g.hero.xp = 500;
    SCHECK(start_game(e, CGI_GAME_ARENA) == 0);
    sf_arena_perfect(e);
    SCHECK(e->sess.won && e->sess.perfect);
    SCHECK(e->g.hero.bosses == 1);
    sf_shot(e, shots_dir, "10_result_arena", fb);
    sf_tap(e, EMU_BTN_B);

    sf_fresh(e, 4242u);
    SCHECK(start_game(e, CGI_GAME_CONTROL) == 0);
    sf_control_perfect(e);
    SCHECK(e->sess.won && e->g.hero.will == 75);
    sf_tap(e, EMU_BTN_B);

    /* 7. Экстренное Подавление (Хаос 100) */
    sf_fresh(e, 4242u);
    e->g.hero.chaos = 100;
    e->g.emergency = 1;
    emu_update(e, 16u);
    SCHECK(e->screen == EMU_SCR_GAME && e->game == CGO_SESSION_EMERGENCY);
    sf_shot(e, shots_dir, "11_emergency", fb);
    sf_control_perfect(e);
    SCHECK(e->screen == EMU_SCR_RESULT && e->sess.won);
    SCHECK(e->g.hero.chaos == 75 && e->g.hero.will == 75);
    sf_tap(e, EMU_BTN_B);

    /* 8. Молитва и Вознесение */
    sf_fresh(e, 4242u);
    SCHECK(cgo_ascend_ready(&e->g) == 0);
    emu_press(e, EMU_BTN_B);
    for (i = 0; i < 100; i++) emu_update(e, 50u);
    SCHECK(e->screen == EMU_SCR_PRAYER);
    for (i = 0; i < 70; i++) emu_update(e, 50u);   /* 3.5с удержание, но не готов */
    SCHECK(e->g.ritual.active == 0);
    emu_release(e, EMU_BTN_B);
    emu_update(e, 16u);
    SCHECK(e->screen == EMU_SCR_PRAYER);   /* вход долгим B остаётся в Молитве */
    sf_tap(e, EMU_BTN_B);                  /* короткое B — назад */
    SCHECK(e->screen == EMU_SCR_CAROUSEL);

    sf_fresh(e, 4242u);
    e->g.hero.xp = 3000;
    e->g.hero.time = 41u * 86400u + 8u * 3600u;
    e->g.hero.bosses = 30;
    e->g.hero.favor = 90;
    e->g.hero.glory = 60;
    e->g.hero.chaos = 97;
    e->g.hero.will = 85;
    e->g.hero.corruption = 10;
    e->g.hero.essence = 100;
    e->g.hero.stock[CGI_ITEM_RELIC] = 3;
    SCHECK(cgo_ascend_ready(&e->g) == 1);
    emu_press(e, EMU_BTN_B);
    for (i = 0; i < 65; i++) emu_update(e, 50u);
    SCHECK(e->screen == EMU_SCR_PRAYER);
    sf_shot(e, shots_dir, "12_prayer_ready", fb);
    emu_release(e, EMU_BTN_B); emu_update(e, 16u);
    SCHECK(e->screen == EMU_SCR_PRAYER);  /* b_consumed защитил */
    emu_press(e, EMU_BTN_B);
    for (i = 0; i < 64; i++) emu_update(e, 50u);   /* 3.2с */
    SCHECK(e->g.ritual.active == 1);
    emu_release(e, EMU_BTN_B); emu_update(e, 16u);
    sf_shot(e, shots_dir, "13_asc_ritual_show", fb);
    for (i = 0; i < 35; i++) emu_update(e, 100u); /* показ 3.5с > 5*600 */
    SCHECK(e->g.ritual.stage == 2u);
    e->g.hero.ascendRoll = 0;              /* гарантируем успех (5%) */
    for (i = 0; i < e->g.ritual.signCount; i++) {
        int b = e->g.ritual.signs[i];
        emu_press(e, b); emu_update(e, 16u); emu_release(e, b); emu_update(e, 16u);
    }
    SCHECK(e->g.hero.ascended == 1);
    SCHECK(e->screen == EMU_SCR_ASC_SCENE);
    for (i = 0; i < 40; i++) emu_update(e, 100u);
    sf_shot(e, shots_dir, "14_asc_scene", fb);
    emu_press(e, EMU_BTN_B); emu_update(e, 16u); emu_release(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_CAROUSEL);
    SCHECK(cgo_hero_rank(&e->g) == CGI_RANK_ASCENDED);
    emu_render(e, fb);
    sf_shot(e, shots_dir, "15_ascended_lair", fb);

    /* 9. Гибель и Зал славы */
    sf_fresh(e, 4242u);
    e->g.hero.hp = 1; e->g.hero.shield = 0;
    cgo_damage(&e->g, 10, CGO_CAUSE_DAMAGE);
    emu_update(e, 16u);
    SCHECK(e->screen == EMU_SCR_DEATH);
    SCHECK(e->g.prog.deadCount == 1);
    sf_shot(e, shots_dir, "16_hall_of_glory", fb);
    sf_tap(e, EMU_BTN_B);
    SCHECK(e->screen == EMU_SCR_CAROUSEL && cgo_alive(&e->g) && e->g.hero.xp == 0);

    /* 10. Помощь (§5) */
    sf_fresh(e, 4242u);
    e->g.hero.chaos = 10;
    e->g.hero.stock[CGI_ITEM_ENERGY] = 0;
    e->g.hero.stock[CGI_ITEM_SOUL] = 0;
    e->g.hero.stock[CGI_ITEM_ESSENCE] = 0;
    SCHECK(emu_help_ready(&e->g, 0) == 1);
    SCHECK(emu_help_apply(&e->g, 0) == 0);
    SCHECK(e->g.hero.chaos == 20);
    SCHECK(emu_help_ready(&e->g, 0) == 0);
    e->g.hero.hp = 10;
    e->g.hero.stock[CGI_ITEM_HEART] = 0;
    SCHECK(emu_help_ready(&e->g, 1) == 1);
    SCHECK(emu_help_apply(&e->g, 1) == 0);
    SCHECK(e->g.hero.hp == 25);
    SCHECK(emu_help_ready(&e->g, 1) == 0);

    /* 11. Время/оффлайн/масштаб (ядро) */
    {
        cgo_game t;
        cgo_tick_result tr;
        uint32_t t0;
        cgo_init(&t, 4242u);
        t0 = t.hero.time;
        cgo_advance(&t, 3600u, 0, &tr);
        SCHECK(t.hero.time == t0 + 3600u);
        SCHECK(tr.hours == 1u);
        SCHECK(t.hero.chaos == 53u);
        SCHECK(t.hero.rage == 7u);
        cgo_init(&t, 4242u);
        cgo_advance(&t, 100000u, 1, &tr);
        SCHECK(tr.hours <= 24u);
        SCHECK(tr.hours >= 20u);
        {
            cgo_game ts;
            cgo_init(&ts, 4242u);
            ts.prog.timeScale = 60u;
            cgo_advance(&ts, 1000u, 0, &tr);
            SCHECK(ts.hero.time == CGO_START_TIME_SEC + 60000u);
        }
        /* сейв/загрузка */
        {
            uint8_t buf[CGO_SAVE_BLOB_MAX];
            size_t n;
            cgo_game copy;
            cgo_hero h;
            cgo_init(&t, 4242u);
            t.hero.xp = 12345;
            t.hero.stock[CGI_ITEM_RELIC] = 3;
            t.hero.path = CGI_PATH_BLOOD;
            n = cgo_save_serialize(&t, buf, sizeof(buf));
            SCHECK(n > 12u);
            memset(&copy, 0, sizeof(copy));
            SCHECK(cgo_save_deserialize(&copy, buf, n) == 0);
            h = copy.hero;
            SCHECK(h.xp == 12345u && h.stock[CGI_ITEM_RELIC] == 3 && h.path == CGI_PATH_BLOOD);
            buf[10] ^= 0xFFu;
            SCHECK(cgo_save_deserialize(&copy, buf, n) != 0);
        }
    }
    (void)path; (void)rank;
    printf("selftest: %d checks, %d fails\n", e->checks, e->fails);
    if (e->fails == 0) printf("selftest PASS\n");
    emu_save(e);
    free(fb);
    return e->fails ? 1 : 0;
}

int emu_benchmark(Emu *e, int seconds, uint16_t *fb)
{
    uint32_t frames = 0;
    int i;
    double t0, t1;

#ifdef CGO_EMU_SDL
    t0 = (double)SDL_GetPerformanceCounter();
    (void)seconds;
    for (i = 0; i < 900; i++) {
        e->anim_ms += 33u;
        emu_render(e, fb);
        frames++;
    }
    t1 = (double)SDL_GetPerformanceCounter();
    {
        double freq = (double)SDL_GetPerformanceFrequency();
        double sec = (t1 - t0) / freq;
        double per = sec * 1000.0 / (double)frames;
        printf("benchmark (software render, lair): %u frames, %.2f ms/frame, max %.1f FPS\n",
               frames, per, per > 0 ? 1000.0 / per : 0.0);
        return per <= 33.3 ? 0 : 1;
    }
#else
    t0 = 0; t1 = 0; (void)seconds; (void)i; (void)fb; (void)frames;
    printf("benchmark недоступен без SDL\n");
    return 1;
#endif
}
