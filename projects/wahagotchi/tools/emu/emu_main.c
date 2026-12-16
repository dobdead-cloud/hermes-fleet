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
        }
    }
}

static void present(Emu *e, SDL_Renderer *ren, SDL_Texture *tex)
{
    SDL_UpdateTexture(tex, NULL, e->fb, EMU_W * (int)sizeof(uint16_t));
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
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
    e.tick_rate = 1.0;      /* 1 игровая минута в секунду */
    e.radar_speed = 60.0;   /* ускорение виртуального времени радара для самотеста */
    e.setting_screen_sleep = 0;

    /* 1. Загрузка. */
    t_check(&t, e.g.state == ST_BOOT, "старт в ST_BOOT");
    t_frames(&t, 12, 1);
    t_shot(&t, "boot");
    t_frames(&t, 30, 1);
    t_check(&t, e.g.state == ST_NEW_RECRUIT, "ST_BOOT -> ST_NEW_RECRUIT без сейва");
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
    printf("selftest: mission seed=%llu dur=%u min next_blip=%u ms\n",
           (unsigned long long)e.g.mission.seed, (unsigned)e.g.mission.duration_min,
           (unsigned)e.g.mission.next_blip_at_ms);

    guard = 0;
    while (e.g.state == ST_RADAR && guard++ < 4000) {
        t_pump(&t);
        emu_update(&e, t.dt);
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
                    emu_render(&e);
                }
            }
        }
    }
    printf("selftest: radar end state=%s spawned=%u dodged=%u missed=%u ambushes=%u caught_taps=%d ambush_screens=%d\n",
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
    printf("selftest: death company missions=%d death_cause=%u state=%s\n", missions_in_dc,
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
    printf("selftest: %s (fails=%d, frames=%lu, screenshots=%d)\n",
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
    printf("benchmark: screen=%dx%d x%d, renderer=%s, seconds=%.2f, frames=%lu, fps=%.2f, "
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

        win = SDL_CreateWindow("Wahagotchi emu 240x240 x3", SDL_WINDOWPOS_CENTERED,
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
            e.tick_rate = speed;
        }
        if (radar_speed > 0.0) {
            e.radar_speed = radar_speed;
        }
        last_wall = wall_ms();
        {
            double next_due = last_wall + 1000.0 / (double)EMU_FPS;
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
                emu_render(&e);
                present(&e, ren, tex);
                pace_frame(&next_due, 1000.0 / (double)EMU_FPS);
                (void)frame_start;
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
